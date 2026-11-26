// Explicit opt-in, in-memory USB protocol emulator. No physical HID or OS input APIs.
import {SIZE,encode,decode,crc,clone,inputAvailable,outputAvailable,ledEnabled,B_NORMAL,B_PARTNER} from './codec.mjs';
import {makeTemplate} from './setup-tools.mjs';
import {validateUSBName} from './transport.mjs';
export const simulatorRequested=search=>new URLSearchParams(search).get('sim')==='1';
const u16=(b,o)=>new DataView(b.buffer,b.byteOffset,b.byteLength).getUint16(o,true);
const put=(b,o,v)=>new DataView(b.buffer,b.byteOffset,b.byteLength).setUint16(o,v,true);
const clip=(n,l,h)=>Math.min(h,Math.max(l,n));
const ascii=s=>new TextEncoder().encode(s);
const getName=b=>new TextDecoder().decode(b).split('\0')[0];
function position(p,raw){const v=clip(raw,p.minimum,p.maximum);let pos;if(p.mode===3){pos=Math.round((v-p.minimum)*1023/(p.maximum-p.minimum));if(p.reverse)pos=1023-pos;}else{const d=v-p.center;pos=Math.abs(d)<=p.deadzone?0:Math.round(Math.sign(d)*1023*(Math.abs(d)-p.deadzone)/( (d<0?p.center-p.minimum:p.maximum-p.center)-p.deadzone));if(p.reverse)pos=-pos;}return clip(pos,-1023,1023);}
export class VirtualMega{
 constructor({identity,name,settings}){this.identity=identity;this.name=name;this.settings=clone(settings);this.generation=1;this.vendorId=0xfafa;this.collections=[{usagePage:0xff00,usage:1,featureReports:[{reportId:0}]}];this.opened=false;this.present=true;this.pressed=new Set();this.edges=new Set();this.adc=Array(16).fill(512);this.nudgeRaw=[0,0];this.samples=0;this.maintenance=false;this.pulses=new Map();this.applyUSB();}
 applyUSB(){this.enumeratedName=this.productName=this.name;this.mask=this.settings.device_mask;this.enumeratedId=this.settings.ledwizId;this.productId=ledEnabled(this.settings)?0xf0+this.enumeratedId-1:0x147;this.armed=false;this.pulses.clear();}
 async open(){if(!this.present)throw Error('Virtual controller disconnected');this.opened=true;}
 async close(){this.opened=false;}
 setPressed(i,on){if(i<0||i>=68)return;if(on&&!this.pressed.has(i))this.edges.add(i);if(on)this.pressed.add(i);else this.pressed.delete(i);}
 setADC(i,value){if(i>=0&&i<16)this.adc[i]=clip(Math.round(value),0,1023);}
 active(i){const p=this.settings.pins[i];return inputAvailable(this.settings,i)&&p.mode===1&&(this.pressed.has(i)!==!!p.reverse||p.axis===5&&this.pressed.has(i));}
 // Demonstration of steady logical mappings only; not a timing/encoder/gesture emulator.
 actions(){const s=this.settings,shift=s.shift<68&&this.active(s.shift);return s.pins.flatMap((p,i)=>i!==s.shift&&i!==s.night.input&&p.mode===1&&p.axis!==B_PARTNER&&this.active(i)&&p.device&&s.device_mask&(p.device===1?16:1)?[shift?p.shifted:p.normal]:[]);}
 filtered(){const n=this.settings.nudge;let [x,y]=this.nudgeRaw.map((v,i)=>v-[n.offset_x,n.offset_y][i]);if(n.orientation&1)[x,y]=[y,x];return [x,y].map((v,i)=>Math.round((Math.abs(v)<=n.deadzone?0:v)*n.gain/100*(n.orientation&(2<<i)?-1:1)));}
 joystick(){const s=this.settings,b=new Uint8Array(24),axes=Array(6).fill(0);b[0]=3;let hats=0;b[20]=8;for(let i=20;i<36;i++){const p=s.pins[i];if(p.mode>=2&&inputAvailable(s,i))axes[p.axis]=position(p,this.adc[i-20]);}if(s.tilt_mode){const [x,y]=this.filtered();axes[s.tilt_x_axis]=clip(Math.round(x*1023/2000),-1023,1023);axes[s.tilt_y_axis]=clip(Math.round(y*1023/2000),-1023,1023);}for(const a of this.actions()){if(a.type===4&&a.value>=1&&a.value<=80)b[10+((a.value-1)>>3)]|=1<<((a.value-1)&7);if(a.type===5)hats|=1<<a.value;if(a.type===6)axes[a.value>>1]=a.value&1?1023:-1023;}b[20]=[8,0,2,1,4,8,3,2,6,7,8,0,5,6,4,8][hats];for(let a=0;a<6;a++)for(let bit=0;bit<11;bit++)if(axes[a]&(1<<bit)){const i=a*11+bit;b[1+(i>>3)]|=1<<(i&7);}return b;}
 outputs(){if(this.maintenance)return 0;const s=this.settings,night=s.night.input<68&&this.active(s.night.input);let mask=0;for(const [ch,end] of this.pulses){if(end<=Date.now())this.pulses.delete(ch);else if(outputAvailable(s,ch)&&!(night&&s.outputs[ch].noisy))mask|=1<<ch;}for(const a of this.actions())if(a.type===8&&outputAvailable(s,a.value-1)&&!(night&&s.outputs[a.value-1].noisy))mask|=1<<(a.value-1);return mask>>>0;}
 async sendFeatureReport(report,q){if(!this.opened||!this.present)throw Error('Virtual controller disconnected');if(report!==0||q.length!==12||q[0]!==0xc9)throw Error('Invalid virtual report');const c=q[2],o=u16(q,3),r=new Uint8Array(12);r.set([0xc9,q[1],c,0]);const d=r.subarray(4),s=this.settings;const fail=()=>{r[3]=2;};const commit=(next)=>{this.previous=clone(this.settings);this.settings=next;this.generation=(this.generation+1)&65535;this.pulses.clear();this.armed=false;};
 try{switch(c){
 case 1:d[0]=8;put(d,1,SIZE);put(d,5,this.generation);d[7]=8;break;
 case 2:if(o>=SIZE)fail();else d.set(encode(s).subarray(o,o+8));break;
 case 3:if(o<1||o>16){fail();break;}this.staged=new Uint8Array(SIZE);this.draftId=o;this.offset=0;this.pulses.clear();this.armed=false;break;
 case 4:if(!this.staged||o!==this.offset||o>=SIZE){fail();break;}this.staged.set(q.subarray(5,5+Math.min(7,SIZE-o)),o);this.offset+=Math.min(7,SIZE-o);break;
 case 5:if(!this.staged||this.offset!==SIZE||crc(this.staged)!==o){fail();break;}{const next=decode(this.staged);next.ledwizId=this.draftId;commit(next);this.staged=null;}break;
 case 6:if(o>2){fail();break;}for(let i=o*32;i<Math.min(68,o*32+32);i++){const bit=i-o*32;if(this.active(i))d[bit>>3]|=1<<(bit&7);if(this.edges.has(i)&&inputAvailable(s,i)&&s.pins[i].mode===1)d[4+(bit>>3)]|=1<<(bit&7);this.edges.delete(i);}break;
 case 7:if(o>=16){fail();break;}{const p=s.pins[o+20];if(p.mode>=2){put(d,0,this.adc[o]);put(d,2,position(p,this.adc[o]));}}break;
 case 8:new DataView(d.buffer,d.byteOffset,d.byteLength).setUint32(0,this.outputs(),true);break;
 case 9:{const armed=this.armed;this.armed=false;if(!armed||this.maintenance||!outputAvailable(s,o-1)||q[5]<1||q[5]>49||u16(q,6)<50||u16(q,6)>1000){fail();break;}this.pulses.set(o-1,Date.now()+u16(q,6));break;}
 case 10:this.armed=false;this.pulses.clear();break;
 case 11:d.set([s.ledwizId,this.enumeratedId]);break;
 case 13:d.set([this.mask,s.device_mask,8,1,1,3]);put(d,6,this.generation);break;
 case 16:d.set(ascii(this.identity.slice(o,o+8)));break;
 case 18:this.identifiedUntil=Date.now()+2000;break;
 case 20:if(o===1)d.set([55,1,0,0,3,1,4,s.ledwizId]);else if(o===0)d.set([55,1,0,0,0,3|(this.maintenance?4:16),8,s.ledwizId]);break;
 case 21:if(o>1||o&&this.maintenance){fail();break;}this.armed=!!o;if(!o)this.pulses.clear();break;
 case 22:if(o>1){fail();break;}this.maintenance=!!o;this.pulses.clear();this.armed=false;d[0]=o;break;
 case 23:if(!this.previous){fail();break;}commit(clone(this.previous));break;
 case 24:{const name=new Uint8Array(24);name.set(ascii(o>=24?this.enumeratedName:this.name));d.set(name.subarray(o%24,o%24+8));break;}
 case 25:if(o===0)this.nameDraft=new Uint8Array(21);if(!this.nameDraft||o>14){fail();break;}this.nameDraft.set(q.subarray(5),o);break;
 case 26:if(!this.nameDraft||crc(this.nameDraft)!==o){fail();break;}this.name=validateUSBName(getName(this.nameDraft));break;
 case 27:if(o>2||!(s.device_mask&1)){fail();break;}d.set(this.joystick().subarray(o*8,o*8+8));break;
 case 28:if(o===1){const sensor=s.nudge.sensor||1;d.set([s.tilt_mode?2:0,s.tilt_mode?sensor:0,s.tilt_mode?({4:0x18,5:0x53}[sensor]??0x1c):0,0]);put(d,4,++this.samples&65535);d[6]=this.calibration?2:0;d[7]=s.tilt_mode?1:0;}else if(o===0){[...this.nudgeRaw,...this.filtered()].forEach((v,i)=>put(d,i*2,v));}else if(o===2&&this.calibration){d[0]=2;d[1]=32;this.calibration.forEach((v,i)=>put(d,2+i*2,v));}break;
 case 29:if(!s.tilt_mode){fail();break;}this.calibration=[...this.nudgeRaw];break;
 default:fail();
 }}catch{fail();}this.reply=r;}
 async receiveFeatureReport(){if(!this.opened||!this.present)throw Error('Virtual controller disconnected');return new DataView(this.reply.buffer);}
}
export class VirtualHID extends EventTarget{
 constructor(devices){super();this.devices=devices;}
 async getDevices(){return this.devices.filter(d=>d.present);}
 async requestDevice(){return this.getDevices();}
 emit(type,device){const e=new Event(type);Object.defineProperty(e,'device',{value:device});this.dispatchEvent(e);}
 powerCycle(d){if(!this.devices.includes(d))throw Error('Not a virtual controller');d.present=false;d.opened=false;this.emit('disconnect',d);d.applyUSB();d.pressed.clear();d.edges.clear();d.present=true;this.emit('connect',d);}
}
export function createSimulator(){const a=makeTemplate('pinball',1),b=makeTemplate('arcade2',2);a.settings.device_mask|=16;b.settings.device_mask|=48;const devices=[new VirtualMega({identity:'D0000000000000000001',name:'Demo Pinball',settings:a.settings}),new VirtualMega({identity:'D0000000000000000002',name:'Demo Arcade',settings:b.settings})];const mem=new Map();const storage={getItem:k=>mem.get(k)??null,setItem:(k,v)=>mem.set(k,String(v))};for(const [i,t] of [a,b].entries())storage.setItem(`lwc11:${devices[i].identity}`,JSON.stringify({name:devices[i].name,joysticks:[i?'Arcade':'Pinball'],inputs:t.inputs,outputs:t.outputs}));return {hid:new VirtualHID(devices),storage};}
