import {SIZE,PROTOCOL,encode,decode,crc,ledTest} from './codec.mjs';
const MAGIC=0xc9,FRAME=12;
const isMonitor=cmd=>cmd===6||cmd===7||cmd===8||cmd===27||cmd===28;
class ReplyTimeout extends Error{}
class FirmwareRejected extends Error{constructor(cmd,status){super(`Firmware rejected command ${cmd}: status ${status}`);this.status=status;}}
const wait=ms=>new Promise(r=>setTimeout(r,ms));
const view=b=>new DataView(b.buffer,b.byteOffset,b.byteLength);
const equal=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i]);
export class HIDTransport{
 constructor(device,{hid,onDisconnect=()=>{},monitorTimeout=750,commandTimeout=2000}={}){this.monitorTimeout=monitorTimeout;this.commandTimeout=commandTimeout;this.monitorStats={retries:0,failures:0,lastIssue:""};this.readStats={retries:0,failures:0,lastIssue:""};this.writeStats={restarts:0,failures:0,lastIssue:""};this.device=device;this.hid=hid;this.closed=false;this.seq=0;this.tail=Promise.resolve();this.disconnect=e=>{if(e.device===device){this.closed=true;this.hid?.removeEventListener('disconnect',this.disconnect);onDisconnect(Error('Controller disconnected'));}};hid?.addEventListener('disconnect',this.disconnect);}
 request(cmd,offset=0,payload=[]){const work=this.tail.then(()=>this.perform(cmd,offset,payload));this.tail=work.catch(()=>{});return work;}
 async perform(cmd,offset,payload){
  // C_READ is side-effect-free; retry the same offset with a fresh sequence.
  // Never automatically replay configuration writes, commits or output commands.
  if(cmd===2){
   for(let attempt=0;;attempt++){
    try{return await this.exchange(cmd,offset,payload,this.commandTimeout);}
    catch(e){
     this.readStats.lastIssue=`Configuration read at byte ${offset}: ${e.message}`;
     if(this.closed||attempt>=2||!(e instanceof ReplyTimeout||e instanceof FirmwareRejected&&e.status===4)){this.readStats.failures++;throw e;}
     this.readStats.retries++;await wait(30*(attempt+1));
    }
   }
  }
  if(!isMonitor(cmd))return this.exchange(cmd,offset,payload,this.commandTimeout);
  try{return await this.exchange(cmd,offset,payload,this.monitorTimeout);}
  catch(e){
   this.monitorStats.lastIssue=`Command ${cmd}, bank/channel ${offset}: ${e.message}`;
   if(this.closed||!(e instanceof ReplyTimeout||e instanceof FirmwareRejected&&e.status===4)){this.monitorStats.failures++;throw e;}
   // Only monitoring commands are retried. C_INPUTS consumes recent-edge flags,
   // so a lost response can lose a transient press, never fabricate a live state.
   this.monitorStats.retries++;await wait(30);
   try{return await this.exchange(cmd,offset,payload,this.monitorTimeout);}
   catch(second){this.monitorStats.failures++;this.monitorStats.lastIssue=`Command ${cmd}, bank/channel ${offset}: ${second.message}`;throw second;}
  }
 }
 async exchange(cmd,offset,payload,timeout=this.commandTimeout){if(this.closed)throw Error('Controller disconnected');if(payload.length>7)throw Error('Payload too long');if(!this.device.opened)await this.device.open();const q=new Uint8Array(FRAME),seq=this.seq=(this.seq+1)&255;q.set([MAGIC,seq,cmd,offset&255,offset>>8]);q.set(payload,5);await this.device.sendFeatureReport(0,q);const deadline=performance.now()+timeout;while(performance.now()<deadline){if(this.closed)throw Error('Controller disconnected');const d=await this.device.receiveFeatureReport(0);let b=new Uint8Array(d.buffer,d.byteOffset,d.byteLength);if(b.length===13&&b[0]===0)b=b.subarray(1);if(b.length===12&&b[0]===MAGIC&&b[1]===seq&&b[2]===cmd&&b[3]!==255){if(b[3])throw new FirmwareRejected(cmd,b[3]);return b.slice(4);}await wait(5);}throw new ReplyTimeout(isMonitor(cmd)?`Command ${cmd} timed out (bank/channel ${offset})`:cmd===2?`Command 2 timed out reading configuration at byte ${offset}; reconnect and reload active settings before retrying`:cmd===4?`Command 4 timed out staging configuration at byte ${offset}; reload active settings before retrying`:`Command ${cmd} timed out; reload active settings before retrying`);}
 async close(stop=true){if(this.closed)return;try{if(stop)await this.request(10);else await this.tail;}catch{}finally{this.closed=true;this.hid?.removeEventListener('disconnect',this.disconnect);if(this.device.opened)await this.device.close();}}
}
export const DEFAULT_USB_NAME='lwclone_web';
export function validateUSBName(name){if(typeof name!=='string'||!/^[\x20-\x7e]{1,21}$/.test(name)||!name.trim())throw Error('Board name must be 1–21 printable ASCII characters');return name;}
export class ConfigClient{
 constructor(transport){this.transport=transport;}
 req(...a){return this.transport.request(...a);}
 async identity(){const r=await this.usbState();if(r[3]!==1)throw Error('Update the ATmega16U2 to V2.6.0 before using the multi-board configurator');if(!r[4])return {id:null,kind:0};let id='';for(const offset of [0,8,16])id+=String.fromCharCode(...await this.req(16,offset));id=id.slice(0,20);if(!(r[4]===1&&/^[0-9A-F]{20}$/.test(id)&&!/^0+$|^F+$/.test(id))&&!(r[4]===2&&/^FALL[0-9A-F]{16}$/.test(id)))throw Error('Invalid board identity response');return {id,kind:r[4]};}
 async provision(){const r=await this.usbState();if(r[3]!==1||r[4]!==0)throw Error('Fallback provisioning unavailable');await this.req(17,0,crypto.getRandomValues(new Uint8Array(7)));}
 async identify(){await this.req(18);}
 async info(){const r=await this.req(1);if(r[0]!==PROTOCOL||view(r).getUint16(1,true)!==SIZE)throw Error('Firmware protocol mismatch; both MCUs must use compatible LWCLONEU2_WEB firmware');return {busy:!!r[3],failed:!!r[4],generation:view(r).getUint16(5,true),storage:r[7]};}
 async ready(requireSuccess=false){const end=performance.now()+12000;for(;;){const state=await this.info();if(!state.busy){if(requireSuccess&&state.failed)throw Error('Firmware EEPROM verification failed');return state;}if(performance.now()>end)throw Error('EEPROM commit timeout');await wait(80);}}
 async readBytes(){const start=await this.ready();const b=new Uint8Array(SIZE);for(let p=0;p<SIZE;p+=8)b.set((await this.req(2,p)).subarray(0,Math.min(8,SIZE-p)),p);const end=await this.info();if(end.busy||end.generation!==start.generation)throw Error('Configuration changed during read; reload and retry');return b;}
 async waitPeer(generation=null){const end=performance.now()+2200;for(;;){const r=await this.usbState();if((r[5]&1)&&(generation===null||view(r).getUint16(6,true)===generation))return r;if(performance.now()>end)throw Error('MCU handshake or generation sync failed. Check both V2.6.0 firmware images, then power cycle and reload. Outputs are inhibited on a mismatch.');await wait(80);}}
 async load(){await this.waitPeer();const state=await this.ready();const s=decode(await this.readBytes());await this.waitPeer(state.generation);s.ledwizId=(await this.ledId()).saved;return s;}
 async stage(b,id,generation){
  const stats=this.transport.writeStats??(this.transport.writeStats={restarts:0,failures:0,lastIssue:''});
  for(let attempt=0;attempt<2;attempt++){
   await this.req(3,id); // BEGIN resets the firmware staging cursor, even after a lost WRITE ACK.
   let offset=0;
   try{
    for(;offset<b.length;offset+=7){await this.req(4,offset,b.slice(offset,offset+7));}
    return;
   }catch(e){
    stats.lastIssue=`Staging byte ${offset}: ${e.message}`;
    if(this.transport.closed||attempt!==0||!(e instanceof ReplyTimeout||e instanceof FirmwareRejected&&e.status===4)){
     stats.failures++;throw Error(`${stats.lastIssue}. No EEPROM commit was sent; reload active settings before retrying`,{cause:e});
    }
    // Never replay a WRITE in place: the Mega may already have advanced its cursor.
    // Restart only the uncommitted staging transaction, after checking the peer and generation.
    try{await wait(100);const current=await this.ready();if(current.generation!==generation)throw Error('Active configuration generation changed');await this.waitPeer(generation);}
    catch(check){stats.failures++;throw Error(`${stats.lastIssue}. Recovery stopped: ${check.message}. No EEPROM commit was sent; reload active settings before retrying`,{cause:check});}
    stats.restarts++;
   }
  }
 }
 async save(s){const b=encode(s);await this.waitPeer();const start=await this.ready();await this.stage(b,s.ledwizId,start.generation);await this.req(5,crc(b));const state=await this.ready(true);if(!equal(b,await this.readBytes()))throw Error('EEPROM read-back mismatch');const usb=await this.waitPeer(state.generation);if(usb[1]!==s.device_mask||(await this.ledId()).saved!==s.ledwizId)throw Error('USB cache read-back mismatch; reload and check both MCU states before power cycling');}
 async usbName(enumerated=false){const b=new Uint8Array(24);for(const o of [0,8,16])b.set(await this.req(24,o+(enumerated?24:0)),o);const i=b.indexOf(0);const name=new TextDecoder().decode(b.slice(0,i<0?21:i));validateUSBName(name);return name;}
 async saveUSBName(name){validateUSBName(name);if(await this.usbName()===name)return;const b=new Uint8Array(21);b.set(new TextEncoder().encode(name));for(const o of [0,7,14])await this.req(25,o,b.slice(o,o+7));await this.req(26,crc(b));if(await this.usbName()!==name)throw Error('USB name read-back mismatch');}
 async joystick(){const b=new Uint8Array(24);for(const o of [0,1,2])b.set(await this.req(27,o),o*8);const axes=Array.from({length:6},(_,a)=>{let v=0;for(let i=0;i<11;i++){const bit=a*11+i;if(b[1+(bit>>3)]&(1<<(bit&7)))v|=1<<i;}return v&1024?v-2048:v;});return {axes,buttons:Array.from({length:80},(_,i)=>!!(b[10+(i>>3)]&(1<<(i&7)))),hat:b[20]};}
 async nudge(){const m=await this.req(28,1),b=await this.req(28,0),v=view(b);return {status:m[0],sensor:m[1],address:m[2],errors:m[3],samples:view(m).getUint16(4,true),calibration:m[6],seen:!!m[7],raw:[v.getInt16(0,true),v.getInt16(2,true)],filtered:[v.getInt16(4,true),v.getInt16(6,true)]};}
 async calibrateNudge(){await this.req(29);const end=performance.now()+4000;while(performance.now()<end){const b=await this.req(28,2);if(b[0]===2)return {offset_x:view(b).getInt16(2,true),offset_y:view(b).getInt16(4,true)};if(b[0]!==1)throw Error(b[0]===3?'Cabinet moved during calibration; keep it still and retry':'Sensor calibration failed');await wait(100);}throw Error('Calibration timed out; check sensor diagnostics');}
 async diagnostics(){const usb=await this.req(20,1),state=await this.usbState();let mega=null,info=null,input=null;if(state[5]&1){mega=await this.req(20,0);info=await this.info();input=await this.req(20,2);}return {input:input?{drops:input[0],queued:input[1]}:null,usb:{release:usb[0],reset:usb[1],errors:usb[2],drops:usb[3],peerFlags:usb[4]},mega:mega?{release:mega[0],reset:mega[1],errors:mega[2],drops:mega[3],linkLosses:mega[4],flags:mega[5],storage:mega[6],id:mega[7]}:null,info,enumeratedMask:state[0],savedMask:state[1],matched:!!(state[5]&2)};}
 async maintenance(on){const r=await this.req(22,on?1:0);if(r[0]!==Number(on))throw Error('Maintenance state read-back mismatch');}
 async rollback(){await this.waitPeer();await this.req(23);const state=await this.ready(true);await this.waitPeer(state.generation);return this.load();}
 async inputs(){const a=await this.req(6,0),b=await this.req(6,1),c=await this.req(6,2);return [view(a).getUint32(0,true),view(b).getUint32(0,true),c[0],view(a).getUint32(4,true),view(b).getUint32(4,true),c[4]];}
 async live(channel){const b=await this.req(7,channel);return {raw:view(b).getUint16(0,true),position:view(b).getInt16(2,true)};}
 async outputStatus(){return view(await this.req(8)).getUint32(0,true);}
 async led(ch,level,duration){if(ch===255){await this.req(10);return;}ledTest(ch,level,duration);await this.req(21,1);await this.req(9,ch,[level,duration&255,duration>>8]);await wait(15);}
 async ledId(){const r=await this.req(11);return {saved:r[0],enumerated:r[1]};}
 async setLedId(id){if(!Number.isInteger(id)||id<1||id>16)throw Error('ID must be 1–16');const s=await this.load();s.ledwizId=id;await this.save(s);}
 async usbState(){const r=await this.req(13);if(r[2]!==PROTOCOL)throw Error("USB MCU protocol mismatch; flash both V2.6.0 MCUs");return r;}
}
