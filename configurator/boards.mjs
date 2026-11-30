import {HIDTransport,ConfigClient} from './transport.mjs';
import {Session} from './session.mjs';
import {clone,validate,exportBackup,importBackup,ledEnabled,outputAvailable} from './codec.mjs';
export const compatible=d=>d.vendorId===0xfafa&&d.collections?.some(c=>c.usagePage===0xff00&&c.usage===1&&c.featureReports?.some(r=>r.reportId===0));
export const safeName=s=>String(s??'').trim().slice(0,64);
export function outputMetadata(x={}){return {outputs:Array.from({length:32},(_,i)=>safeName(x.outputs?.[i])),inputs:Array.from({length:68},(_,i)=>safeName(x.inputs?.[i]))};}
export function metadata(storage,id){try{const x=JSON.parse(storage?.getItem(`lwc11:${id}`)||'{}');return {name:safeName(x.name),...outputMetadata(x)};}catch{return {name:'',...outputMetadata()};}}
export function storeMetadata(storage,b){try{storage?.setItem(`lwc11:${b.identity}`,JSON.stringify(b.meta));}catch{throw Error('Browser storage unavailable; names will not survive reload.');}}
// Input and output names are browser metadata, staged with the board's other edits.
export function rememberMetadata(b){b.savedMeta=clone(b.meta);}
export function discardMetadata(b){if(b.savedMeta)b.meta=clone(b.savedMeta);b.meta.name=b.session.name;}
export function stageOutputLabel(b,index,name){if(!Number.isInteger(index)||index<0||index>=32)throw Error('Invalid output channel');b.meta.outputs[index]=safeName(name);b.session.dirty=true;}
export function stageInputLabel(b,index,name){if(!Number.isInteger(index)||index<0||index>=68)throw Error('Invalid input pin');b.meta.inputs[index]=safeName(name);b.session.dirty=true;}
export async function saveBoard(b,storage){
 try{await b.session.save();if(!storage?.setItem||!storage?.getItem)throw Error('Browser storage unavailable; metadata cannot be saved.');storeMetadata(storage,b);if(JSON.stringify(JSON.parse(storage.getItem(`lwc11:${b.identity}`)))!==JSON.stringify(b.meta))throw Error('Browser metadata read-back failed.');rememberMetadata(b);}
 catch(e){b.session.dirty=true;throw e;}
}
export const boardLabel=b=>b.session?.name||b.meta.name||`Mega ${b.identity.slice(-8)}`;
export function duplicateIds(boards){const groups=new Map();for(const b of boards){if((!b.connected&&!b.reboot)||!b.session?.loaded)continue;const ids=new Set();if(b.usbMask&32)ids.add(b.session.ledwizId.enumerated);if(ledEnabled(b.session.active))ids.add(b.session.ledwizId.saved);for(const id of ids){if(!groups.has(id))groups.set(id,[]);groups.get(id).push(b);}}return [...groups].filter(([,bs])=>bs.length>1).map(([id])=>id);}
// Reserve both the enumerated and saved ID of other visible/rebooting boards.
export function draftLedIdConflict(settings,owner,boards){return !!settings&&ledEnabled(settings)&&boards.some(b=>b!==owner&&(b.connected||b.reboot)&&((b.usbMask&32&&b.session.ledwizId.enumerated===settings.ledwizId)||(ledEnabled(b.session.active)&&b.session.ledwizId.saved===settings.ledwizId)));}
// Compare saved and currently enumerated USB settings, not browser labels.
export const usbChangesPending=(session,mask)=>!!session?.loaded&&(mask!==session.active?.device_mask||((mask|session.active?.device_mask)&32)!==0&&session.ledwizId?.saved!==session.ledwizId?.enumerated||session.activeName!==session.enumeratedName);
export const sameConfig=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
// Labels are portable; hardware identity and USB name are not copied by default.
export function importedLabels(source,existing){const out={};for(const key of ['inputs','outputs'])if(Array.isArray(source?.[key]))out[key]=outputMetadata(source)[key];return {...existing,...out};}
export function hasLabelChanges(b){return !!b&&JSON.stringify(outputMetadata(b.meta))!==JSON.stringify(outputMetadata(b.savedMeta));}
// A duplicate LED-Wiz ID prevents hardware changes, not a read-only label save.
export function blocksSaveForId(settings,b,boards){return draftLedIdConflict(settings,b,boards)&&!(hasLabelChanges(b)&&!b.session.needsWrite);}
export function importForBoard(text,b,{changeId=false}={}){const s=importBackup(text);if(!changeId)s.ledwizId=b.session.ledwizId.saved;return validate(s);}
export function boardBackup(b){return JSON.parse(exportBackup(b.session.settings,{identity:b.identity,name:b.session.name??b.meta.name,...outputMetadata(b.meta)}));}
export function backupFilename(b){return `LWCLONEU2_WEB-${(boardLabel(b).replace(/[^a-zA-Z0-9_-]+/g,'-')||'Mega')}-${ledEnabled(b.session.settings)?`LW${b.session.settings.ledwizId}`:'input-only'}-${b.identity.slice(-8)}.json`;}
export function cabinetBackup(boards){const eligible=boards.filter(b=>b.connected&&b.session.loaded&&!b.collision&&!b.conflict);if(!eligible.length||eligible.length!==boards.length)throw Error('Reconnect all remembered boards and resolve identity conflicts before cabinet backup.');return JSON.stringify({format:'LWCLONEU2_WEB-cabinet',schema:1,boards:eligible.map(boardBackup)},null,2);}
export function planCabinetRestore(text,boards){const x=JSON.parse(text);if(x.format!=='LWCLONEU2_WEB-cabinet'||x.schema!==1||!Array.isArray(x.boards)||!x.boards.length)throw Error('Invalid cabinet backup');const seen=new Set();return x.boards.map(entry=>{const id=entry.board?.identity;if(!id||seen.has(id))throw Error('Missing or duplicate backup identity');seen.add(id);const found=boards.filter(b=>b.identity===id&&b.connected&&b.session.loaded&&!b.collision&&!b.conflict);if(found.length!==1)throw Error(`Connect the unique original board ${id} before restoring.`);const b=found[0];return {b,settings:importForBoard(JSON.stringify(entry),b),meta:{name:safeName(entry.board.name),...outputMetadata(entry.board)}};});}
export class BoardManager{
 constructor(hid,{storage,onChange=()=>{}}={}){this.hid=hid;this.storage=storage;this.onChange=onChange;this.boards=[];this.serial=0;this.retired=new WeakSet();}
 get waiting(){return this.boards.some(b=>b.reconnecting&&!b.collision);}
 // A verified USB change retires the old handle until physical removal/reappearance.
 async awaitReboot(b){if(!b?.connected)return;const t=b.transport;b.reboot={device:b.device,removed:false,missing:false};b.reconnecting=true;this.retired.add(b.device);try{await t.close(false);}catch{/* Physical removal may race closing the handle. */}finally{b.connected=false;this.onChange(b);}}
 noteDisconnect(device){for(const b of this.boards){if(b.reboot?.device===device){b.reboot.removed=true;}if(b.device===device&&b.connected){b.connected=false;b.reconnecting=true;this.onChange(b);}}}
 noteConnect(device){for(const b of this.boards)if(b.reboot?.device===device){b.reboot.removed=true;this.retired.delete(device);}}
 // Only use a complete getDevices() snapshot, never a chooser's partial list.
 async observe(devices){for(const b of this.boards){if(b.reboot&&!devices.includes(b.reboot.device)){b.reboot.removed=true;b.reboot.missing=true;}if(b.reboot?.missing&&devices.includes(b.reboot.device))this.retired.delete(b.reboot.device);if(b.connected&&!devices.includes(b.device)){b.connected=false;b.reconnecting=true;await b.transport.close(false).catch(()=>{});this.onChange(b);}}}
 async add(device,{automatic=false,reselect=false}={}){const retired=this.retired.has(device);const candidate=retired&&reselect?this.boards.find(b=>b.reboot?.device===device&&!b.connected):null;if(!compatible(device)||retired&&!candidate||automatic&&this.boards.some(b=>b.device===device&&b.manual))return null;const existing=this.boards.find(b=>b.connected&&b.device===device);if(existing)return existing;
  let b=null;const t=new HIDTransport(device,{hid:this.hid,onDisconnect:()=>{if(b&&b.transport===t&&b.connected){b.connected=false;b.reconnecting=!b.manual;this.onChange(b);}}});const c=new ConfigClient(t);
  try{const identity=await c.identity();if(!identity.id){const e=Error('Board has no usable factory identity. Provision a fallback identity with only this board connected.');e.provision=async()=>{await c.provision();await t.close(false);};e.close=()=>t.close(false);throw e;}
   if(automatic&&this.boards.some(x=>x.identity===identity.id&&x.manual&&!x.connected)){await t.close(false);return null;}
   const pending=this.boards.find(x=>x.identity===identity.id&&x.reboot&&!x.connected);
   // Reject an obsolete handle, not a different physical board with the same PID.
   if(pending&&pending.reboot.device===device&&!pending.reboot.removed&&!candidate){await t.close(false);return null;}
   const s=new Session(c);await s.load();const usb=await c.usbState();if(t.closed)throw Error('Controller disconnected during discovery');
   // A user-selected handle may be the same object if both events were missed.
   // Reuse it only after verifying that the expected USB identity is now active.
   if(candidate){const expected=candidate.session;if(identity.id!==candidate.identity||usb[0]!==expected.active.device_mask||((usb[0]&32)&&s.ledwizId.enumerated!==expected.ledwizId.saved)||s.enumeratedName!==expected.activeName){await t.close(false);throw Error('USB changes are not yet active. Disconnect USB and all other power, then reconnect and re-authorise.');}this.retired.delete(device);}

   const matches=this.boards.filter(x=>x.identity===identity.id);const old=matches.length===1&&!matches[0].connected&&!matches[0].collision?matches[0]:null;
   b=old??{key:String(++this.serial),identity:identity.id,meta:metadata(this.storage,identity.id)};
   if(old?.session.dirty){const draft=old.session.settings;const conflict=old.conflict||!sameConfig(old.session.active,s.active)||old.session.activeName!==s.activeName;s.name=old.session.name;s.settings=clone(draft);s.dirty=true;b.conflict=conflict;}
   else {b.conflict=false;rememberMetadata(b);if(s.migrationPending&&s.name==='lwclone_web'&&b.meta.name&&b.meta.name!==s.name){s.name=b.meta.name;s.dirty=true;}else b.meta.name=s.name;}
   Object.assign(b,{device,transport:t,session:s,usbMask:usb[0],connected:true,kind:identity.kind,reconnecting:false,reboot:null,manual:false});
   if(!old)this.boards.push(b);
   if(matches.some(x=>x!==b)){for(const x of [...matches,b])x.collision=true;}
   this.onChange(b);return b;
  }catch(e){if(!e.provision)await t.close(false).catch(()=>{});throw e;}
 }
 async discover(devices){const errors=[];for(const d of devices){try{await this.add(d);}catch(e){errors.push(e);}}return errors;}
 async disconnect(b){if(!b?.connected)return;b.manual=true;b.reconnecting=false;await b.transport.close(false);b.connected=false;this.onChange(b);}
}
