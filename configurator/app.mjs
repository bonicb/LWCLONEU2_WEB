import {INPUTS, AXES, validate, exportBackup, importBackup, ledTest, deviceChoices, ledEnabled, outputAvailable, inputAvailable, analogCapable, normalizeAllocation} from './codec.mjs';
import {ACTIONS, actionId, parseAction} from './actions.mjs';
import {HIDTransport, ConfigClient} from './transport.mjs';
import {Session, selectDevice} from './session.mjs';
// Fixed LED_MAPPING_TABLE order: LED-Wiz 1..32 maps to Mega D22..D53.
export const OUTPUT_PINS = Array.from({length:32},(_,i)=>({channel:i+1,megaPin:`D${i+22}`}));
const roles = ['Disabled','Digital','Centered axis','Plunger axis'];
const actionLabel = a => ACTIONS.find(x=>x.type===a.type && x.value===a.value)?.label ?? (a.type===3?'Custom media command ID':'Select action');
const isGamepad = a => a.type>=4 && a.type<=6;
const isKeyboard = a => a.type<=3 || a.type===7;
export const tiltControlsEnabled = tiltMode => Number(tiltMode) === 1;

export function rowClickIsSelection(e){return !e.target?.closest?.('select');}
export function roleOptionsForPin(i){return roles.map((label,value)=>({value,label})).filter(x=>analogCapable(i)||x.value<2);}
export function actionOptions(p,layer,ledwizDevices=0){
 const current=p[layer];
 if(p.mode>=2)return [{type:0,value:0,label:'No action',group:'None'}];
 const allowed=p.device===1?ACTIONS.filter(isKeyboard):p.device>=2?ACTIONS.filter(a=>a.type===0||isGamepad(a)):ACTIONS.filter(a=>a.type===0);
 const outputs=ACTIONS.filter(a=>a.type===8&&a.value<=32*ledwizDevices);
 if(!allowed.some(a=>a.type===current.type&&a.value===current.value)&&current.type!==0)
   return [...allowed,...outputs,{...current,label:actionLabel(current),group:'Current assignment'}];
 return [...allowed,...outputs];
  }

const noAction=()=>({type:0,value:0});
export function clearIncompatible(p){
 if(p.mode===0){p.device=0;p.normal=noAction();p.shifted=noAction();}
 else if(p.device===0){p.mode=0;p.normal=noAction();p.shifted=noAction();}
 else if(p.mode>=2){p.normal=noAction();p.shifted=noAction();}
 else if(p.device===1){for(const k of ['normal','shifted'])if(isGamepad(p[k]))p[k]=noAction();}else if(p.device>=2){for(const k of ['normal','shifted'])if(p[k].type!==0&&p[k].type!==8&&!isGamepad(p[k]))p[k]=noAction();}
 return p;
}
export function applyRoleChange(p,mode){
 p.mode=Number(mode);
 if(p.mode===1&&p.device===0)p.device=1;
 if(p.mode>=2&&p.device<2)p.device=2;
 return clearIncompatible(p);
}
export function applyDeviceChange(p,device){p.device=Number(device);return clearIncompatible(p);}

export function inputPinStates(values){
 if(!Array.isArray(values)||values.length!==6)throw Error('Six INPUT_STATE banks required');
 return INPUTS.map((name,i)=>({name,current:!!(values[Math.floor(i/32)]&(1<<(i%32))),latched:!!(values[3+Math.floor(i/32)]&(1<<(i%32)))}));
}
export const activeAnalogInputs=active=>INPUTS.map((_,i)=>analogCapable(i)&&active?.pins[i]?.mode>=2?i:null).filter(i=>i!==null);
export function isDedicatedSource(settings,index){/* dedicated source rows */return Number(index)!==255&&(Number(index)===Number(settings?.shift)||Number(index)===Number(settings?.night?.input));}
export function reserveDedicatedSource(settings,kind,value){
 const key=kind==='night'?'night':'shift';
 const index=Number(value); if(index!==255&&!inputAvailable(settings,index))return settings; if(index!==255&&((key==='night'&&index===Number(settings.shift))||(key==='shift'&&index===Number(settings.night?.input))||(settings.tilt_mode&&[18,19].includes(index))))return settings; settings[key]=key==='night'?{...settings.night,input:index,enabled:index===255?0:1}:index;
 if(index!==255){applyRoleChange(settings.pins[index],1);settings.pins[index].normal=noAction();settings.pins[index].shifted=noAction();}
 return settings;
}
export function mount({document:doc,navigator:nav,secure=true,schedule=setTimeout,cancel=clearTimeout,confirm=globalThis.confirm?.bind(globalThis)||(()=>true),fixture=null}={}) {
 const $=id=>doc.getElementById(id); let transport, session, busy=false, disposed=false, selected=0, calSelected=20, pollTimer=null, stopQueued=false, armed=false, outputMask=null, generation=0, monitoring=false, monitorWork=null, activeTab="inputs";
 const tell=(m,error=false)=>{ $('status').textContent=m; $('status').dataset.error=String(error); };
 const options=(sel,items)=>sel.replaceChildren(...items.map(x=>{const o=doc.createElement('option');o.value=String(x.value);o.textContent=x.label;o.disabled=!!x.disabled;return o;}));
 const roleOptions=i=>roleOptionsForPin(i);
 function mixedDevice(p){const actions=[p.normal,p.shifted];return actions.some(a=>a.type<4)&&actions.some(a=>a.type>=4&&a.type<=6);}
 function deviceOptions(p,i){ return deviceChoices(p,i,session?.settings?.device_mask??0x1f); }

 function resetTransient(){armed=false;if($('led-arm-output'))$('led-arm-output').checked=false;}
 function paintOutputState(){
  doc.querySelectorAll('#output-policy-table tr').forEach((tr,i)=>{
   const on=outputMask!==null&&!!(outputMask&(1<<i)),known=outputMask!==null;
   const text=tr.querySelector('.output-status'),button=tr.querySelector('.output-test-button');
   text.textContent=known?(on?'ON':'off'):'Unknown';button.classList.toggle('on',on);
   button.setAttribute('aria-pressed',String(on));button.title=known?`${OUTPUT_PINS[i].megaPin}: ${on?'ON':'off'} (firmware)`:'Status unknown';
  });
 }
 function invalidateLive(){
  outputMask=null;paintOutputState();
  doc.querySelectorAll('[data-input-block]').forEach(cell=>{cell.classList.remove('current','active','latched');cell.querySelector('.input-current').textContent='Unknown';cell.querySelector('.input-latched').textContent='';});
  if($('analog-value'))$('analog-value').textContent='ADC: unknown';
 }
 function invalidateMonitoring(){generation++;cancel(pollTimer);invalidateLive();}
 function setupInputBlocks(){
  const grid=$('input-status-grid');grid.replaceChildren();
  INPUTS.forEach((name,i)=>{const cell=doc.createElement('div');cell.className='input-block';cell.dataset.inputBlock=i;
   const label=doc.createElement('b');label.textContent=name;cell.append(label);
   for(const cls of ['input-current','input-latched']){const span=doc.createElement('span');span.className=cls;cell.append(span);}grid.append(cell);});
 }
 function setActionSelect(sel,p,layer){ const items=actionOptions(p,layer,1).filter(a=>a.type!==8||outputAvailable(session.settings,a.value-1)).map(a=>({value:actionId(a),label:`${a.group} · ${a.label}`}));if(p.mode===1&&p.device===1)items.push({value:'custom',label:'Custom media command ID…'});options(sel,items); const a=p[layer]; sel.value=ACTIONS.some(x=>x.type===a.type&&x.value===a.value)?actionId(a):a.type===3?'custom':actionId({type:0,value:0}); sel.disabled=p.mode!==1; }
 function updateTiltControls(){const enabled=tiltControlsEnabled($('tilt_mode').value);for(const id of ['tilt_joystick','tilt_x_axis','tilt_y_axis'])$(id).disabled=!enabled;}


 function paintLedPreview(){const level=Math.min(49,Math.max(1,Number($('output-level-meter').value)||1));$('output-level-value').textContent=`${level} / 49`;$('output-level-meter').style.setProperty('--level-fill',`${level/49*100}%`);}
 function setupOutputPolicy(){const body=$('output-policy-table');if(!body)return;OUTPUT_PINS.forEach(({channel,megaPin},i)=>{const tr=doc.createElement('tr');tr.innerHTML=`<td>LED-Wiz ${channel} / Mega ${megaPin}</td>`;const checkbox=(key,label)=>{const x=doc.createElement('input');x.type='checkbox';x.id=`output-${i}-${key}`;x.setAttribute('aria-label',`LED-Wiz ${channel} ${label}`);x.dataset.output=i;x.dataset.key=key;const td=doc.createElement('td');td.append(x);return td;};tr.append(checkbox('pwm','Enable PWM'));const polarity=doc.createElement('select');polarity.id=`output-${i}-positive`;polarity.setAttribute('aria-label',`LED-Wiz ${channel} polarity`);polarity.dataset.output=i;polarity.dataset.key='positive';polarity.append(...[['1','Positive active-high'],['0','Negative active-low']].map(([value,label])=>{const o=doc.createElement('option');o.value=value;o.textContent=label;return o;}));const polarityCell=doc.createElement('td');polarityCell.append(polarity);tr.append(polarityCell);tr.append(checkbox('noisy','Noisy'));const timeout=doc.createElement('input');timeout.type='number';timeout.min=0;timeout.max=255;timeout.id=`output-${i}-timeout`;timeout.setAttribute('aria-label',`LED-Wiz ${channel} timeout seconds, 0 unlimited`);timeout.dataset.output=i;timeout.dataset.key='timeout';const timeoutCell=doc.createElement('td');timeoutCell.append(timeout);tr.append(timeoutCell);const test=doc.createElement('td'),state=doc.createElement('span'),button=doc.createElement('button');state.className='output-status';state.textContent='Unknown';test.append(state);button.type='button';button.className='output-test-button';button.textContent='Test';button.setAttribute('aria-label',`Test LED-Wiz ${channel} using active saved policy`);button.addEventListener('click',()=>toggleOutput(channel));test.append(button);tr.append(test);body.append(tr);});}
 function paintOutputPolicy(){if(!session?.loaded)return;const s=session.settings;doc.querySelectorAll('#output-policy-table tr').forEach((tr,i)=>tr.hidden=!outputAvailable(s,i));doc.querySelectorAll('[data-output]').forEach(x=>{const o=s.outputs[Number(x.dataset.output)];if(x.dataset.key==='timeout')x.value=o.timeout;else if(x.dataset.key==='positive')x.value=String(o.positive);else x.checked=!!o[x.dataset.key];});if($('night-input'))$('night-input').value=String(s.night.input);if($('night-toggle'))$('night-toggle').checked=!!s.night.toggle;}
 function setupNight(){doc.querySelectorAll('[data-output]').forEach(x=>x.addEventListener('change',()=>{if(!session?.loaded)return;const o=session.settings.outputs[Number(x.dataset.output)],key=x.dataset.key;o[key]=key==='timeout'?Math.max(0,Math.min(255,Number(x.value)||0)):key==='positive'?Number(x.value):Number(x.checked);changed();paintOutputPolicy();}));}
 function syncInputModes(){
  doc.querySelectorAll('[data-input-block]').forEach(cell=>{
   const i=Number(cell.dataset.inputBlock), analog=!!session?.loaded&&analogCapable(i)&&session.settings.pins[i]?.mode>=2;
   cell.hidden=!!session?.loaded&&!inputAvailable(session.settings,i);if(cell.classList.contains('analog')===analog)return;
   cell.classList.toggle('analog',analog);cell.classList.remove('active','current','latched');
   cell.querySelector('.input-current').textContent='Unknown';cell.querySelector('.input-latched').textContent='';
  });
 }
 function paintInputGrid(values){syncInputModes();inputPinStates(values).forEach((state,i)=>{const cell=doc.querySelector(`[data-input-block="${i}"]`);if(cell.hidden||cell.classList.contains('analog'))return;if(!inputAvailable(session.active,i)){cell.querySelector('.input-current').textContent='Save to apply';cell.querySelector('.input-latched').textContent='';cell.classList.remove('active','current','latched');return;}cell.classList.toggle('active',state.current);cell.classList.toggle('current',state.current);cell.classList.toggle('latched',state.latched);cell.querySelector('.input-current').textContent=state.current?'ON':'off';cell.querySelector('.input-latched').textContent=state.latched?'Recent':'';});}
 function paintAnalogValue(i,raw){const cell=doc.querySelector(`[data-input-block="${i}"]`);if(cell?.classList.contains('analog'))cell.querySelector('.input-current').textContent=String(raw);}
 function toggleOutput(channel){
  if(!armed||session?.dirty||!session?.loaded||!outputAvailable(session.active,channel-1)){tell('Arm the test with clean, saved settings first.',true);return;}
  run(async()=>{const level=Number($('output-level-meter').value),duration=Number($('led-duration').value);ledTest(channel,level,duration);
   await session.client.led(channel,level,duration);outputMask=await session.outputStatusRead();paintOutputState();
   $('led-queue-status').textContent=`Channel ${channel}: ${duration} ms pulse requested.`;
  });
 }
 function setupTabs(){const buttons=[...doc.querySelectorAll('[data-tab-button]')],panels=[...doc.querySelectorAll('[data-tab]')];const select=tab=>{activeTab=tab;invalidateMonitoring();buttons.forEach(b=>b.setAttribute('aria-selected',String(b.dataset.tabButton===tab)));panels.forEach(p=>p.hidden=p.dataset.tab!==tab);if(session?.loaded&&!busy)startPolling();};buttons.forEach(b=>b.addEventListener('click',()=>select(b.dataset.tabButton)));select('inputs');}
 function setup(){const dirs=$('gpio-directions');for(let ch=0;ch<32;ch++){const label=doc.createElement('label'),sel=doc.createElement('select');label.textContent=`D${ch+22} / LW ${ch+1}`;sel.dataset.direction=ch;options(sel,[{value:0,label:'Output'},{value:1,label:'Input'}]);sel.addEventListener('change',()=>{const s=session.settings;const previous=s.outputs[ch].input;if(!confirm('Change GPIO direction? Conflicting input and output assignments will be cleared when this change is saved. Disconnect attached output hardware first.')){sel.value=String(previous);return;}s.outputs[ch].input=Number(sel.value);normalizeAllocation(s);changed();paint();});label.append(sel);dirs.append(label);} $('pin-table').replaceChildren();$('output-policy-table').replaceChildren();options($('shift'),[{value:255,label:'Disabled'},...INPUTS.map((label,value)=>({value,label}))]); options($('tilt_joystick'),[1,2,3,4].map(value=>({value,label:`Joystick ${value}`}))); options($('tilt_x_axis'),AXES.map((label,value)=>({value,label}))); options($('tilt_y_axis'),AXES.map((label,value)=>({value,label}))); updateTiltControls();setupInputBlocks();setupOutputPolicy();setupNight();setupTabs();paintLedPreview();
  const body=$('pin-table'); INPUTS.forEach((name,i)=>{const tr=doc.createElement('tr');tr.dataset.index=i;for(let n=0;n<5;n++)tr.append(doc.createElement('td'));tr.children[0].textContent=name;body.append(tr);});
  for(const id of ['shift','night-input','tilt_mode','tilt_joystick','tilt_x_axis','tilt_y_axis'])$(id).addEventListener('change',()=>{if(id==='night-input'){reserveDedicatedSource(session.settings,'night',$(id).value);}else if(id==='shift'){reserveDedicatedSource(session.settings,'shift',$(id).value);}else session.settings[id]=Number($(id).value);if(id==='tilt_mode'&&session.settings.tilt_mode){for(const i of [18,19])applyRoleChange(session.settings.pins[i],0);if([18,19].includes(Number(session.settings.night.input))){session.settings.night.input=255;session.settings.night.enabled=0;}if([18,19].includes(Number(session.settings.shift)))session.settings.shift=255;}if(id==='tilt_mode')updateTiltControls();changed();paint();});
  doc.querySelectorAll('.device-mask').forEach(x=>x.addEventListener('change',()=>{const bit=Number(x.dataset.bit);if(bit===5&&!confirm('Change LED-Wiz mode? Conflicting assignments will be cleared. Disconnect attached output hardware before changing pin direction.')){x.checked=!x.checked;return;}session.settings.device_mask=x.checked?session.settings.device_mask|(1<<bit):session.settings.device_mask&~(1<<bit);if(bit===5)normalizeAllocation(session.settings);changed();paint();}));
  for(const k of ['minimum','center','maximum','deadzone'])$(k).addEventListener('input',()=>{session.settings.pins[calSelected][k]=Number($(k).value);changed();}); $('reverse').addEventListener('change',()=>{session.settings.pins[calSelected].reverse=Number($('reverse').checked);changed();});
  $('cal-pin').addEventListener('change',()=>{calSelected=Number($('cal-pin').value);paintCalibration();}); $('reset-calibration').addEventListener('click',()=>resetCalibration());
  for(const field of ['minimum','center','maximum'])$(`capture-${field}`).addEventListener('click',()=>run(async()=>{if(!session.active?.pins[calSelected]||session.active.pins[calSelected].mode<2)throw Error('Assign the selected analog pin before capture');const live=await session.client.live(calSelected-20);session.settings.pins[calSelected][field]=live.raw; if($('analog-value'))$('analog-value').textContent=`ADC: ${live.raw} · position ${live.position}`;changed();paintCalibration();tell(`Captured ${field} from ${INPUTS[calSelected]}; review and save.`);}));
  $('output-level-meter').addEventListener('input',paintLedPreview);$('led-arm-output').addEventListener('change',()=>{armed=$('led-arm-output').checked;render();$('led-queue-status').textContent=armed?'Armed; no output sent.':'Disarmed.';});
  $('night-toggle').addEventListener('change',()=>{if(session?.loaded){session.settings.night.toggle=Number($('night-toggle').checked);changed();}});
  options($('night-input'),[{value:255,label:'Disabled'},...INPUTS.map((label,value)=>({value,label}))]); options($('ledwiz-id'),Array.from({length:16},(_,i)=>({value:i+1,label:String(i+1)}))); $('ledwiz-id-save').addEventListener('click',()=>run(async()=>{if(!session?.client.setLedId)throw Error('LED-Wiz ID operation is not supported by this firmware client');const id=Number($('ledwiz-id').value);if(!confirm(`Save LED-Wiz ID ${id}? A USB power cycle is required.`))return;await session.client.setLedId(id);const read=await session.client.ledId();const enumerated=typeof read==='object'?read.enumerated:read;session.ledwizId={saved:id,enumerated};session.settings.ledwizId=id;if(session.active)session.active.ledwizId=id;$('ledwiz-id').value=String(id);if($('ledwiz-id-status'))$('ledwiz-id-status').textContent=`Saved ${id}; USB currently enumerates as ${enumerated??'unknown'}. Power cycle required.`;tell(`LED-Wiz ID ${id} saved. USB currently enumerates as ${enumerated??'unknown'}; power cycle USB to apply.`);}));
  $('led-stop').addEventListener('click',()=>{if(busy){stopQueued=true;$('led-queue-status').textContent='Stop All queued behind the active action.';return;}run(async()=>sendStop());}); $('disable-all').addEventListener('click',()=>{if(!confirm('Disable all input assignments in the current configuration? This does not save until you click Save & Verify.'))return;session.settings.pins.forEach(p=>applyRoleChange(p,0));session.settings.shift=255;session.settings.tilt_mode=0;session.settings.night.input=255;session.settings.night.enabled=0;changed();paint();tell('All inputs disabled. Select Save & Verify to apply changes.');});
  $('connect').addEventListener('click',()=>run(async()=>{if(!secure||!nav?.hid)throw Error('WebHID unavailable. Use desktop Chrome/Chromium on localhost or HTTPS.');const d=await selectDevice(nav.hid);transport=new HIDTransport(d,{hid:nav.hid,onDisconnect:e=>{resetTransient();session?.invalidate();invalidateMonitoring();tell(`${e.message}. Reconnect explicitly.`,true);render();}});session=new Session(new ConfigClient(transport));$('device-name').textContent='LWCLONEU2_WEB';await session.load();paint();startPolling();tell('Controller settings loaded.');}));
  $('disconnect').addEventListener('click',()=>run(async()=>{invalidateMonitoring();resetTransient();await transport.close();session.invalidate();})); $('load').addEventListener('click',()=>run(async()=>{if(session.dirty&&!confirm('Discard unsaved changes and reload active settings?'))return;resetTransient();await session.load();paint();})); $('defaults').addEventListener('click',()=>run(async()=>{if(session.dirty&&!confirm('Discard unsaved changes and load factory defaults?'))return;resetTransient();await session.defaults();paint();tell('Factory defaults loaded. Select Save & Verify to apply them.');}));
  $('save').addEventListener('click',()=>run(async()=>{if(session.active&&session.settings.outputs.some((_,i)=>outputAvailable(session.settings,i)!==outputAvailable(session.active,i))&&!confirm('Apply new GPIO directions? Disconnect cabinet output power and wiring from any reassigned pins before continuing.'))return;resetTransient();try{await session.save();paint();const usb=await session.client.usbState();const expected=session.settings.device_mask; if(usb[0]!==expected)tell(`Configuration saved and verified. Unplug USB and remove other Arduino power, then reconnect to apply USB device changes.`);else tell('Configuration saved and verified.');}finally{await drainStop();}}));
  $('export').addEventListener('click',()=>{const a=doc.createElement('a');a.href=URL.createObjectURL(new Blob([exportBackup(session.settings)],{type:'application/json'}));a.download='LWCLONEU2_WEB-config.json';a.click();}); $('import').addEventListener('click',()=>$('backup').click()); $('backup').addEventListener('change',()=>run(async()=>{const f=$('backup').files?.[0];if(!f)return;if(session.dirty&&!confirm('Discard unsaved changes and load this configuration?')){ $('backup').value='';return;}const imported=importBackup(await f.text());session.settings=imported;session.dirty=true;resetTransient();paint();tell('Configuration loaded. Select Save & Verify to apply it to the controller.');}));
 }
 function resetCalibration(){if(!session?.loaded)return;const q=session.settings.pins[calSelected];if(!q)return;Object.assign(q,{minimum:0,center:512,maximum:1023,deadzone:0,reverse:0});changed();paintCalibration();tell(`Calibration for ${INPUTS[calSelected]} reset. Save & Verify to apply changes.`);}
 function sourceChoices(exclude){const blocked=session?.settings?.tilt_mode?[18,19]:[];return [{value:255,label:'Disabled'},...INPUTS.map((label,value)=>({value,label,disabled:value===exclude||blocked.includes(value)||!!session?.loaded&&!inputAvailable(session.settings,value)}))];}
 function paintCalibration(){if(!session?.loaded)return;const p=session.settings.pins[calSelected];const analog=!!p&&p.mode>=2;if(!p)return;for(const k of ['minimum','center','maximum','deadzone'])$(k).value=p[k];$('reverse').checked=!!p.reverse;$('reset-calibration').disabled=!analog;$('calibration').textContent=analog?`Save & Verify to apply calibration changes for ${INPUTS[calSelected]}.`:'No analog channel selected.';}
 function paint(){if(!session?.loaded)return;const s=session.settings;
  const led=ledEnabled(s),count=INPUTS.filter((_,i)=>inputAvailable(s,i)).length,outCount=s.outputs.filter((_,i)=>outputAvailable(s,i)).length;
  $('gpio-summary').textContent=`${count} available inputs · ${outCount} available outputs`;
  $('gpio-allocation').hidden=!led;$('ledwiz-id-group').hidden=!led;$('night-controls').hidden=!led;$('night-source-group').hidden=!led;
  const outTab=doc.querySelector('[data-tab-button="output"]');outTab.hidden=!led;if(!led&&activeTab==='output')doc.querySelector('[data-tab-button="inputs"]').click();
  doc.querySelectorAll('[data-direction]').forEach(x=>x.value=String(s.outputs[Number(x.dataset.direction)].input));
  options($('shift'),sourceChoices(s.night.input));options($('night-input'),sourceChoices(s.shift));$('shift').value=String(s.shift);$('tilt_mode').value=String(s.tilt_mode);$('tilt_joystick').value=String(s.tilt_joystick);$('tilt_x_axis').value=String(s.tilt_x_axis);$('tilt_y_axis').value=String(s.tilt_y_axis);$('night-input').value=String(s.night.input);$('night-toggle').checked=!!s.night.toggle;const idState=session.ledwizId??s.ledwizId??1;const saved=typeof idState==='object'?(idState.saved??idState.current??1):idState;const enumerated=typeof idState==='object'?idState.enumerated:undefined;$('ledwiz-id').value=String(saved);if($('ledwiz-id-status'))$('ledwiz-id-status').textContent=enumerated&&enumerated!==saved?`Saved ${saved}; USB currently enumerates as ${enumerated}. Power cycle required.`:`Saved ${saved}.`;updateTiltControls();
  doc.querySelectorAll('.device-mask').forEach(x=>x.checked=!!(s.device_mask&(1<<Number(x.dataset.bit))));
  doc.querySelectorAll('#pin-table tr').forEach((tr,i)=>{const q=s.pins[i];tr.hidden=!inputAvailable(s,i);if(!q||tr.hidden)return;const type=tr.children[1],dev=tr.children[2],normal=tr.children[3],shifted=tr.children[4];for(const cell of [type,dev,normal,shifted])cell.replaceChildren();
   const isDedicated=isDedicatedSource(s,i);
   const mode=doc.createElement('select');roleOptions(i).forEach(({label,value})=>{const o=doc.createElement('option');o.value=value;o.textContent=label;mode.append(o);});mode.value=String(q.mode);mode.disabled=isDedicated||(s.tilt_mode&&[18,19].includes(i));mode.setAttribute('aria-label',`${INPUTS[i]} type`);mode.addEventListener('change',()=>{applyRoleChange(q,mode.value);if(q.mode>=2)q.axis=q.axis===255?0:q.axis;changed();paint();});type.append(mode);
   const ds=doc.createElement('select');deviceOptions(q,i).forEach(x=>{const o=doc.createElement('option');o.value=x.value;o.textContent=x.label;o.disabled=x.disabled;ds.append(o);});ds.value=String(q.device);ds.disabled=isDedicated||(s.tilt_mode&&[18,19].includes(i));ds.setAttribute('aria-label',`${INPUTS[i]} device`);ds.addEventListener('change',()=>{applyDeviceChange(q,ds.value);delete q.mixedDevice;changed();paint();});dev.append(ds);
   const addAction=(cell,layer)=>{if(q.mode>=2){if(layer==='shifted'){const same=doc.createElement('span');same.textContent='Same axis';same.className='same-axis';cell.append(same);return;}const ax=doc.createElement('select');AXES.forEach((label,v)=>{const o=doc.createElement('option');o.value=v;o.textContent=`Axis ${label}`;ax.append(o);});ax.value=String(q.axis);ax.setAttribute('aria-label',`${INPUTS[i]} axis`);ax.disabled=isDedicated||(s.tilt_mode&&[18,19].includes(i));ax.addEventListener('change',()=>{q.axis=Number(ax.value);changed();});cell.append(ax);return;}const sel=doc.createElement('select');setActionSelect(sel,q,layer);sel.disabled=sel.disabled||isDedicated||s.tilt_mode&&[18,19].includes(i);sel.setAttribute('aria-label',`${INPUTS[i]} ${layer} keybind`);sel.addEventListener('change',()=>{q[layer]=sel.value==='custom'?{type:3,value:1}:parseAction(sel.value);changed();paint();});cell.append(sel);if(q[layer].type===3){const custom=doc.createElement('input');custom.type='number';custom.value=q[layer].value;custom.min=1;custom.setAttribute('aria-label',`${INPUTS[i]} ${layer} custom media command ID`);custom.addEventListener('input',()=>{q[layer]={type:3,value:Math.max(1,Number(custom.value)||1)};changed();});cell.append(custom);}};
   addAction(normal,'normal');addAction(shifted,'shifted');tr.classList.toggle('selected',i===selected);tr.onclick=e=>{if(!rowClickIsSelection(e))return;selected=i;paint();};});
  const analog=s.pins.map((q,i)=>q.mode>=2?{value:i,label:`${INPUTS[i]} · ${q.mode===2?'Centered':'Plunger'} · Axis ${AXES[q.axis]}`}:null).filter(Boolean);options($('cal-pin'),analog);if(analog.some(x=>x.value===calSelected))$('cal-pin').value=String(calSelected);else if(analog[0]){calSelected=analog[0].value;$('cal-pin').value=String(calSelected);}paintCalibration();paintOutputPolicy();$('calibration').textContent=analog.length?'Capture uses the selected saved analog input.':'No analog pins assigned.';}
 function changed(){resetTransient();session.dirty=true;render();}
 function render(){
  const loaded=!!session?.loaded,connected=!!transport&&!transport.closed;
  $('editor').disabled=!loaded||busy;syncInputModes();
  for(const id of ['load','defaults','export','import','disable-all'])$(id).disabled=!loaded||busy;
  $('save').disabled=!loaded||busy||!session.canSave;
  doc.querySelectorAll('[data-output]').forEach(x=>x.disabled=!loaded||busy);
  doc.querySelectorAll('.output-test-button').forEach((b,i)=>b.disabled=!loaded||!connected||busy||!armed||session.dirty||!outputAvailable(session.active,i));
  $('led-arm-output').disabled=!loaded||!connected||busy||!!session?.dirty||!session?.active?.outputs.some((_,i)=>outputAvailable(session.active,i));$('ledwiz-id-save').disabled=!loaded||!connected||busy||!!session?.dirty;
  $('led-stop').disabled=!connected;$('disconnect').disabled=!connected||busy;
  $('connect').disabled=busy||!secure||!nav?.hid||connected;
  $('connection').textContent=connected?'Connected':'Disconnected';
  $('dirty').textContent=!loaded?'Nothing loaded':session.dirty?'Unsaved changes':'Configuration loaded';
  if(loaded){try{validate(session.settings);$('validation').textContent='Configuration valid';}catch(e){$('validation').textContent=e.message;}}else $('validation').textContent='Connect a controller to edit settings.';
  paintOutputState();
 }
 async function run(fn){
  if(busy||disposed)return;busy=true;cancel(pollTimer);render();
  try{if(monitorWork)await monitorWork;await fn();}
  catch(e){tell(e.message,true);if(transport?.closed){session?.invalidate();invalidateMonitoring();resetTransient();}}
  finally{busy=false;await drainStop();render();if(session?.loaded&&!doc.hidden)startPolling();}
 }
 async function sendStop(){
  stopQueued=false;resetTransient();
  try{await session.client.led(255,0,0);outputMask=await session.outputStatusRead();paintOutputState();$('led-queue-status').textContent='Stop All acknowledged; firmware status refreshed.';tell('Stop All sent.');}
  catch(e){outputMask=null;paintOutputState();throw e;}
 }
 async function drainStop(){if(!stopQueued)return;stopQueued=false;if(!transport||transport.closed){tell('Stop All not sent: disconnected; output status unknown.',true);return;}try{await sendStop();}catch(e){tell(`Stop All failed: ${e.message}`,true);}}
 async function pollInputs(){
  if(!session?.loaded||busy||doc.hidden||!transport||transport.closed)return;
  const token=generation,owner=session,tab=activeTab,valid=()=>!disposed&&!doc.hidden&&token===generation&&session===owner&&owner.loaded&&!transport.closed;
  if(tab==='output'){
   const mask=await owner.outputStatusRead();if(valid()){outputMask=mask;paintOutputState();}return;
  }
  if(tab==='inputs'){
   const banks=await owner.client.inputs();if(!valid())return;paintInputGrid(banks);
  }
  if(tab==='inputs'||tab==='calibration')for(const i of activeAnalogInputs(owner.settings)){
   if(busy||!valid())return;
   const live=await owner.client.live(i-20);if(!valid())return;
   if(owner.settings.pins[i]?.mode<2)continue;paintAnalogValue(i,live.raw);
   if(i===selected)if($('analog-value'))$('analog-value').textContent=`ADC: ${live.raw} · position ${live.position}`;
   if(i===calSelected)$('calibration').textContent=`${INPUTS[i]} active ADC ${live.raw} · position ${live.position}`;
  }
 }

 function startPolling(){
  cancel(pollTimer);if(disposed||doc.hidden||!session?.loaded||!transport||transport.closed)return;
  const tick=async()=>{
   if(disposed||doc.hidden||busy||monitoring||!session?.loaded||!transport||transport.closed)return;
   monitoring=true;
   monitorWork=(async()=>{try{await pollInputs();}catch(e){invalidateLive();tell(`Live status unavailable: ${e.message}`,true);}})();
   await monitorWork;monitorWork=null;monitoring=false;render();
   if(!disposed&&!doc.hidden&&!busy&&session?.loaded&&!transport.closed)pollTimer=schedule(tick,500);
  };pollTimer=schedule(tick,100);
 }

 const visibilityChanged=()=>{invalidateMonitoring();resetTransient();if(!doc.hidden&&session?.loaded&&!busy)startPolling();};doc.addEventListener('visibilitychange',visibilityChanged);
 setup();if(fixture){session=fixture;transport=fixture.transport??fixture.client?.transport??transport;session.loaded=true;session.dirty=!!session.dirty;if(!('canSave' in session))Object.defineProperty(session,'canSave',{value:true,writable:true,configurable:true});session.active=session.active??session.settings;paint();}if(!secure||!nav?.hid){$('support').textContent='WebHID unavailable; use Chromium on localhost or HTTPS.';tell('WebHID is unavailable in this browser.',true);}render();return {get session(){return session;},dispose(){disposed=true;doc.removeEventListener('visibilitychange',visibilityChanged);invalidateMonitoring();resetTransient();transport?.close();}};
}
if(typeof window!=='undefined')window.__rewriteMount=mount;
if(typeof document!=='undefined'&&!(typeof location!=='undefined'&&location.search.includes('rewrite-test'))){const auto=mount({document,navigator,secure:globalThis.isSecureContext});if(typeof window!=='undefined')window.__rewriteAuto=auto;}
