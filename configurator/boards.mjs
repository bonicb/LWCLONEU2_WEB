import {HIDTransport,ConfigClient} from './transport.mjs';
import {Session} from './session.mjs';
import {clone,validate,exportBackup,importBackup,ledEnabled} from './codec.mjs';
export const compatible=d=>d.vendorId===0xfafa&&d.collections?.some(c=>c.usagePage===0xff00&&c.usage===1&&c.featureReports?.some(r=>r.reportId===0));
export const safeName=s=>String(s??'').trim().slice(0,64);
export function metadata(storage,id){try{const x=JSON.parse(storage?.getItem(`lwc11:${id}`)||'{}');return {name:safeName(x.name),joysticks:Array.from({length:1},(_,i)=>safeName(x.joysticks?.[i]))};}catch{return {name:'',joysticks:['']};}}
export function storeMetadata(storage,b){try{storage?.setItem(`lwc11:${b.identity}`,JSON.stringify(b.meta));}catch{throw Error('Browser storage unavailable; names will not survive reload.');}}
export const boardLabel=b=>b.session?.name||b.meta.name||`Mega ${b.identity.slice(-8)}`;
export const joystickLabel=(b,i)=>b?.meta.joysticks[i]?`Joystick · ${b.meta.joysticks[i]}`:`Joystick`;
export function duplicateIds(boards){const groups=new Map();for(const b of boards){if(!b.connected||!b.session?.loaded)continue;const ids=new Set();if(b.usbMask&32)ids.add(b.session.ledwizId.enumerated);if(ledEnabled(b.session.active))ids.add(b.session.ledwizId.saved);for(const id of ids){if(!groups.has(id))groups.set(id,[]);groups.get(id).push(b);}}return [...groups].filter(([,bs])=>bs.length>1).map(([id])=>id);}
export const sameConfig=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
export function importForBoard(text,b,{changeId=false}={}){const s=importBackup(text);if(!changeId)s.ledwizId=b.session.ledwizId.saved;return validate(s);}
export function boardBackup(b){return JSON.parse(exportBackup(b.session.settings,{identity:b.identity,name:b.session.name??b.meta.name,joysticks:b.meta.joysticks}));}
export function backupFilename(b){return `LWCLONEU2_WEB-${(boardLabel(b).replace(/[^a-zA-Z0-9_-]+/g,'-')||'Mega')}-${ledEnabled(b.session.settings)?`LW${b.session.settings.ledwizId}`:'input-only'}-${b.identity.slice(-8)}.json`;}
export function cabinetBackup(boards){const eligible=boards.filter(b=>b.connected&&b.session.loaded&&!b.collision&&!b.conflict);if(!eligible.length||eligible.length!==boards.length)throw Error('Reconnect all remembered boards and resolve identity conflicts before cabinet backup.');return JSON.stringify({format:'LWCLONEU2_WEB-cabinet',schema:1,boards:eligible.map(boardBackup)},null,2);}
export function planCabinetRestore(text,boards){const x=JSON.parse(text);if(x.format!=='LWCLONEU2_WEB-cabinet'||x.schema!==1||!Array.isArray(x.boards)||!x.boards.length)throw Error('Invalid cabinet backup');const seen=new Set();return x.boards.map(entry=>{const id=entry.board?.identity;if(!id||seen.has(id))throw Error('Missing or duplicate backup identity');seen.add(id);const found=boards.filter(b=>b.identity===id&&b.connected&&b.session.loaded&&!b.collision&&!b.conflict);if(found.length!==1)throw Error(`Connect the unique original board ${id} before restoring.`);const b=found[0];return {b,settings:importForBoard(JSON.stringify(entry),b),meta:{name:safeName(entry.board.name),joysticks:Array.from({length:1},(_,i)=>safeName(entry.board.joysticks?.[i]))}};});}
export class BoardManager{
 constructor(hid,{storage,onChange=()=>{}}={}){this.hid=hid;this.storage=storage;this.onChange=onChange;this.boards=[];this.serial=0;}
 async add(device){if(!compatible(device))return null;const existing=this.boards.find(b=>b.connected&&b.device===device);if(existing)return existing;
  let b=null;const t=new HIDTransport(device,{hid:this.hid,onDisconnect:()=>{if(b&&b.transport===t){b.connected=false;this.onChange(b);}}});const c=new ConfigClient(t);
  try{const identity=await c.identity();if(!identity.id){const e=Error('Board has no usable factory identity. Provision a fallback identity with only this board connected.');e.provision=async()=>{await c.provision();await t.close(false);};e.close=()=>t.close(false);throw e;}
   const s=new Session(c);await s.load();const usb=await c.usbState();if(t.closed)throw Error('Controller disconnected during discovery');
   const matches=this.boards.filter(x=>x.identity===identity.id);const old=matches.length===1&&!matches[0].connected&&!matches[0].collision?matches[0]:null;
   b=old??{key:String(++this.serial),identity:identity.id,meta:metadata(this.storage,identity.id)};
   if(old?.session.dirty){const draft=old.session.settings;const conflict=old.conflict||!sameConfig(old.session.active,s.active)||old.session.activeName!==s.activeName;s.name=old.session.name;s.settings=clone(draft);s.dirty=true;b.conflict=conflict;}
   else {b.conflict=false;b.savedLabels=[...b.meta.joysticks];if(s.migrationPending&&s.name==='lwclone_web'&&b.meta.name&&b.meta.name!==s.name){s.name=b.meta.name;s.dirty=true;}else b.meta.name=s.name;}
   Object.assign(b,{device,transport:t,session:s,usbMask:usb[0],connected:true,kind:identity.kind});
   if(!old)this.boards.push(b);
   if(matches.some(x=>x!==b)){for(const x of [...matches,b])x.collision=true;}
   this.onChange(b);return b;
  }catch(e){if(!e.provision)await t.close(false).catch(()=>{});throw e;}
 }
 async discover(devices){const errors=[];for(const d of devices){try{await this.add(d);}catch(e){errors.push(e);}}return errors;}
 async disconnect(b){if(!b?.connected)return;await b.transport.close(false);b.connected=false;this.onChange(b);}
}
