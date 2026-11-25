import {SIZE,encode,decode,crc,ledTest} from './codec.mjs';
const MAGIC=0xc9,FRAME=12;
const wait=ms=>new Promise(r=>setTimeout(r,ms));
const view=b=>new DataView(b.buffer,b.byteOffset,b.byteLength);
const equal=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i]);
export class HIDTransport{
 constructor(device,{hid,onDisconnect=()=>{}}={}){this.device=device;this.hid=hid;this.closed=false;this.seq=0;this.tail=Promise.resolve();this.disconnect=e=>{if(e.device===device){this.closed=true;onDisconnect(Error('Controller disconnected'));}};hid?.addEventListener('disconnect',this.disconnect);}
 request(cmd,offset=0,payload=[]){const work=this.tail.then(()=>this.exchange(cmd,offset,payload));this.tail=work.catch(()=>{});return work;}
 async exchange(cmd,offset,payload){if(this.closed)throw Error('Controller disconnected');if(payload.length>7)throw Error('Payload too long');if(!this.device.opened)await this.device.open();const q=new Uint8Array(FRAME),seq=this.seq=(this.seq+1)&255;q.set([MAGIC,seq,cmd,offset&255,offset>>8]);q.set(payload,5);await this.device.sendFeatureReport(0,q);const deadline=performance.now()+2000;while(performance.now()<deadline){if(this.closed)throw Error('Controller disconnected');const d=await this.device.receiveFeatureReport(0);let b=new Uint8Array(d.buffer,d.byteOffset,d.byteLength);if(b.length===13&&b[0]===0)b=b.subarray(1);if(b.length===12&&b[0]===MAGIC&&b[1]===seq&&b[2]===cmd&&b[3]!==255){if(b[3])throw Error(`Firmware rejected command ${cmd}: status ${b[3]}`);return b.slice(4);}await wait(5);}throw Error(`Command ${cmd} timed out; reload active settings before retrying`);}
 async close(){if(this.closed)return;try{await this.request(10);}catch{}finally{this.closed=true;this.hid?.removeEventListener('disconnect',this.disconnect);if(this.device.opened)await this.device.close();}}
}
export class ConfigClient{
 constructor(transport){this.transport=transport;}
 req(...a){return this.transport.request(...a);}
 async info(){const r=await this.req(1);if(r[0]!==2||view(r).getUint16(1,true)!==SIZE)throw Error('Firmware protocol mismatch; both MCUs must use compatible LWCLONEU2_WEB firmware');return {busy:!!r[3],failed:!!r[4]};}
 async ready(requireSuccess=false){const end=performance.now()+12000;for(;;){const state=await this.info();if(!state.busy){if(requireSuccess&&state.failed)throw Error('Firmware EEPROM verification failed');return;}if(performance.now()>end)throw Error('EEPROM commit timeout');await wait(80);}}
 async readBytes(){await this.ready();const b=new Uint8Array(SIZE);for(let p=0;p<SIZE;p+=8)b.set((await this.req(2,p)).subarray(0,Math.min(8,SIZE-p)),p);return b;}
 async load(){await this.usbState();const s=decode(await this.readBytes());s.ledwizId=(await this.ledId()).saved;return s;}
 async save(s){const b=encode(s);await this.usbState();await this.ready();await this.req(3);for(let p=0;p<b.length;p+=7)await this.req(4,p,b.slice(p,p+7));await this.req(5,crc(b));await this.ready(true);if(!equal(b,await this.readBytes()))throw Error('EEPROM read-back mismatch');const m=await this.req(14,s.device_mask);if(m[0]!==s.device_mask)throw Error('USB descriptor mask did not save');const usb=await this.usbState();if(usb[1]!==s.device_mask)throw Error('USB mask read-back mismatch');if((await this.ledId()).saved!==s.ledwizId)await this.setLedId(s.ledwizId);}
 async inputs(){const a=await this.req(6,0),b=await this.req(6,1),c=await this.req(6,2);return [view(a).getUint32(0,true),view(b).getUint32(0,true),c[0],view(a).getUint32(4,true),view(b).getUint32(4,true),c[4]];}
 async live(channel){const b=await this.req(7,channel);return {raw:view(b).getUint16(0,true),position:view(b).getInt8(2)};}
 async outputStatus(){return view(await this.req(8)).getUint32(0,true);}
 async led(ch,level,duration){if(ch===255){await this.req(10);return;}ledTest(ch,level,duration);await this.req(9,ch,[level,duration&255,duration>>8]);await wait(15);}
 async ledId(){const r=await this.req(11);return {saved:r[0],enumerated:r[1]};}
 async setLedId(id){if(!Number.isInteger(id)||id<1||id>16)throw Error('ID must be 1–16');const r=await this.req(12,id);if(r[0]!==id||(await this.ledId()).saved!==id)throw Error('LED-Wiz ID read-back failed');}
 async usbState(){const r=await this.req(13);if(r[2]!==2)throw Error("USB MCU protocol mismatch; update the ATmega16U2 firmware");return r;}
}
