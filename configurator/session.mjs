import {defaults,clone,validate,encode} from './codec.mjs';
import {validateUSBName,DEFAULT_USB_NAME} from './transport.mjs';
export async function selectDevice(hid){const found=await hid.requestDevice({filters:[{vendorId:0xfafa,usagePage:0xff00,usage:1}]});const d=found.find(x=>x.collections.some(c=>c.usagePage===0xff00&&c.featureReports?.some(r=>r.reportId===0)));if(!d)throw Error('Select a compatible LWCLONEU2_WEB controller');return d;}
export class Session{
 constructor(client){this.client=client;this.loaded=false;this.dirty=false;}
 get needsWrite(){if(!this.loaded)return true;try{return this.migrationPending||this.name!==this.activeName||this.settings.ledwizId!==this.active.ledwizId||(()=>{const a=encode(this.active);return encode(this.settings).some((v,i)=>v!==a[i]);})();}catch{return true;}}
 get canSave(){if(!this.loaded)return false;try{validate(this.settings);validateUSBName(this.name??DEFAULT_USB_NAME);return true;}catch{return false;}}
 invalidate(){this.loaded=false;this.dirty=false;this.active=null;}
 async load(){this.loaded=false;const s=await this.client.load();this.ledwizId=await this.client.ledId();this.settings=clone(s);this.active=clone(s);const usb=await this.client.usbState();this.migrationPending=(await this.client.info()).storage!==9;this.activeName=this.name=await this.client.usbName();this.enumeratedName=await this.client.usbName(true);this.dirty=usb[1]!==s.device_mask||this.migrationPending;this.loaded=true;}
 async defaults(){this.settings=defaults();this.settings.device_mask&=~32;this.settings.ledwizId=this.ledwizId.saved;this.dirty=true;}
 // Valid clean drafts are eligible for read-only verification. Compare actual bytes rather than trusting dirty.
 async save(){if(!this.loaded)throw Error('Load active settings before saving');validate(this.settings);validateUSBName(this.name);try{const b=encode(this.settings),a=encode(this.active);if(this.migrationPending||this.settings.ledwizId!==this.active.ledwizId||b.some((v,i)=>v!==a[i])){await this.client.save(this.settings);this.active=clone(this.settings);this.ledwizId=await this.client.ledId();this.migrationPending=false;}else{const actual=await this.client.load(),read=encode(actual);if(actual.ledwizId!==this.settings.ledwizId||b.some((v,i)=>v!==read[i])||(await this.client.usbState())[1]!==this.settings.device_mask)throw Error('Active settings differ from the loaded configuration; reload active before retrying.');}if(this.name!==this.activeName){await this.client.saveUSBName(this.name);this.activeName=this.name;}else if(await this.client.usbName()!==this.name)throw Error('Saved USB name differs; reload active before retrying.');this.dirty=false;}catch(e){this.dirty=true;throw e;}}
 async outputStatusRead(){return this.client.outputStatus();}
}
