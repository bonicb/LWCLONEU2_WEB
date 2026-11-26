import {INPUTS, AXES, validate, exportBackup, importBackup, ledTest, deviceChoices, ledEnabled, outputAvailable, inputAvailable, analogCapable, normalizeAllocation} from './codec.mjs';
import {ACTIONS, actionId, parseAction} from './actions.mjs';
import {HIDTransport, ConfigClient, validateUSBName, DEFAULT_USB_NAME} from './transport.mjs';
import {Session} from './session.mjs';
import {BoardManager,boardLabel,joystickLabel,duplicateIds,storeMetadata,safeName,importForBoard,boardBackup,backupFilename,cabinetBackup,planCabinetRestore} from './boards.mjs';
// Fixed LED_MAPPING_TABLE order: LED-Wiz 1..32 maps to Mega D22..D53.
export const OUTPUT_PINS = Array.from({length:32},(_,i)=>({channel:i+1,megaPin:`D${i+22}`}));
const roles = ['Disabled','Digital','Centered axis','Plunger axis'];
const actionLabel = a => ACTIONS.find(x=>x.type===a.type && x.value===a.value)?.label ?? (a.type===3?'Custom media command ID':'Select action');
const isGamepad = a => a.type>=4 && a.type<=6;
const isKeyboard = a => a.type<=3 || a.type===7;
export const tiltControlsEnabled = tiltMode => Number(tiltMode) === 1;

export function rowClickIsSelection(e){return !e.target?.closest?.('select,input,button,label');}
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
export function mount({document:doc,navigator:nav,secure=true,schedule=setTimeout,cancel=clearTimeout,confirm=globalThis.confirm?.bind(globalThis)||(()=>true),fixture=null,storage=globalThis.localStorage}={}) {
 const $=id=>doc.getElementById(id); let transport, session, busy=false, disposed=false, selected=0, calSelected=20, pollTimer=null, stopQueued=null, armed=false, outputMask=null, generation=0, monitoring=false, monitorWork=null, activeTab="inputs", activeBoard=null, pendingDiscovery=false, testOwner=null;
 let nudgeHistory=[];
 const nudgeFields=["sensor","rate","gain","deadzone","smoothing","offset_x","offset_y"];
 const nudgeFlags=["swap","invert-x","invert-y"];
 const manager=new BoardManager(nav?.hid,{storage,onChange:b=>{if(activeBoard?.collision){resetTransient();invalidateMonitoring();}if(b===activeBoard&&!b.connected){if(testOwner===b)testOwner=null;resetTransient();invalidateMonitoring();tell('Controller disconnected. Unsaved edits retained; waiting for the same board.',true);}render();}});
 const tell=(m,error=false)=>{ $('status').textContent=m; $('status').dataset.error=String(error); };
 const options=(sel,items)=>sel.replaceChildren(...items.map(x=>{const o=doc.createElement('option');o.value=String(x.value);o.textContent=x.label;o.disabled=!!x.disabled;return o;}));
 const roleOptions=i=>roleOptionsForPin(i);
 function mixedDevice(p){const actions=[p.normal,p.shifted];return actions.some(a=>a.type<4)&&actions.some(a=>a.type>=4&&a.type<=6);}
 function deviceOptions(p,i){ return deviceChoices(p,i,session?.settings?.device_mask??0x1f).map(x=>x.value>=2?{...x,label:joystickLabel(activeBoard,x.value-2)}:x); }

 function paintBoards(){
  const sel=$('board-select');if(!sel)return;
  options(sel,[{value:'',label:'Select controller'},...manager.boards.map(b=>({value:b.key,label:`${boardLabel(b)} · ${b.identity} · ${b.connected?(b.usbMask&32?`LW ${b.session.ledwizId.enumerated}`:'input-only'):'disconnected'} · ${[0].filter(i=>b.usbMask&(1<<i)).map(i=>`J${i+1}`).join('/')||'no joysticks'}${b.session.dirty?' · unsaved':''}${b.collision?' · identity conflict':''}`}))]);sel.value=activeBoard?.key??'';
  const ids=duplicateIds(manager.boards);$('board-warning').textContent=[ids.length?`Duplicate LED-Wiz ID(s): ${ids.join(', ')}. Assign different IDs before DOF use.`:'',manager.boards.some(b=>b.collision)?'Duplicate hardware identity: affected boards are blocked. Disconnect and investigate before restarting the configurator.':'',activeBoard?.conflict?'Saved settings changed while disconnected. Reload active to discard the retained draft before saving.':'',activeBoard?.session.migrationPending?'Configuration is not yet stored in V1.4 format. Review migrated settings before saving.':'',activeBoard?.connected&&(activeBoard.usbMask!==activeBoard.session.active?.device_mask||activeBoard.session.ledwizId?.saved!==activeBoard.session.ledwizId?.enumerated||activeBoard.session.activeName!==activeBoard.session.enumeratedName)?'USB changes pending: fully power cycle this controller. Output permission depends on the ID/mask handshake, not the product name.':''].filter(Boolean).join(' ');
  $('device-name').textContent=activeBoard?`${boardLabel(activeBoard)} — ${activeBoard.identity}`:'No controller selected.';
 }
 function editNames(){if(!activeBoard)return;$('board-name').value=activeBoard.session.name??DEFAULT_USB_NAME;for(let i=0;i<1;i++)$(`joystick-name-${i}`).value=activeBoard.meta.joysticks[i];}
 function download(text,name){const url=URL.createObjectURL(new Blob([text],{type:'application/json'}));const a=doc.createElement('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}
 async function stopTestOwner(){const b=testOwner;testOwner=null;resetTransient();if(b?.connected&&!b.transport.closed){try{await b.session.client.led(255,0,0);}catch(e){testOwner=b;throw e;}}}
 async function choose(b){if(!b||b===activeBoard&&transport===b.transport){paintBoards();return;}if(activeBoard?.session.dirty&&!confirm(`Keep unsaved changes for ${boardLabel(activeBoard)} and switch boards?`)){paintBoards();return;}
  await stopTestOwner();invalidateMonitoring();if(activeBoard)activeBoard.ui={selected,calSelected,activeTab};activeBoard=b;$('diagnostic-result').textContent='Read diagnostics for the selected board.';transport=b.transport;session=b.session;selected=b.ui?.selected??0;calSelected=b.ui?.calSelected??20;const nextTab=b.ui?.activeTab??'inputs';doc.querySelector(`[data-tab-button="${nextTab}"]`).click();editNames();paint();render();tell(b.connected?`${boardLabel(b)} selected${b.session.dirty?' (unsaved changes retained)':''}.`:'Board disconnected; edits retained.');
 }
 async function discover(devices){for(const d of devices){try{await manager.add(d);}catch(e){if(e.provision){try{if(manager.boards.some(b=>b.connected)||!confirm('No valid factory serial. With only this Mega connected, create a permanent EEPROM fallback identity?')){await e.close();tell(e.message,true);}else{await e.provision();tell('Fallback identity saved. Fully power cycle the Mega and authorise it again.');}}catch(err){await e.close().catch(()=>{});tell(err.message,true);}}else tell(`${e.message} (Linux: check the supplied udev rules and reconnect.)`,true);}}
  if(activeBoard&&transport!==activeBoard.transport){$('diagnostic-result').textContent='Read diagnostics for the reconnected board.';transport=activeBoard.transport;session=activeBoard.session;resetTransient();invalidateMonitoring();editNames();paint();tell('Reconnected to the same board; unsaved edits retained if present.');}else if(!activeBoard){const b=manager.boards.find(x=>x.connected&&!x.collision);if(b)await choose(b);}render();
 }
 function queueDiscovery(){if(disposed||!secure||!nav?.hid?.getDevices)return;if(busy){pendingDiscovery=true;return;}run(async()=>discover(await nav.hid.getDevices()));}
 const connectedEvent=()=>queueDiscovery();
 const unload=e=>{if(manager.boards.some(b=>b.session.dirty)){e.preventDefault();e.returnValue='';}};
 function resetTransient(){armed=false;if($('led-arm-output'))$('led-arm-output').checked=false;}
 function paintOutputState(){
  doc.querySelectorAll('#output-policy-table tr').forEach((tr,i)=>{
   const on=outputMask!==null&&!!(outputMask&(1<<i)),known=outputMask!==null;
   const text=tr.querySelector('.output-status'),button=tr.querySelector('.output-test-button');
   text.textContent=known?(on?'ON':'off'):'Unknown';button.classList.toggle('on',on);
   button.setAttribute('aria-pressed',String(on));button.title=known?`${OUTPUT_PINS[i].megaPin}: ${on?'ON':'off'} (firmware)`:'Status unknown';
  });
 }
 function paintJoystick(state){doc.querySelectorAll('[data-joystick-button]').forEach((cell,i)=>{cell.classList.toggle('current',!!state?.buttons[i]);cell.classList.toggle('active',!!state?.buttons[i]);cell.querySelector('span').textContent=state?(state.buttons[i]?'ON':'off'):'Unknown';});$('joystick-axes').textContent=state?`${AXES.map((a,i)=>`${a}: ${state.axes[i]}`).join(' · ')} · Hat: ${state.hat===8?'neutral':state.hat}`:'Unknown';}
 function paintNudge(state){
  if(!state){nudgeHistory=[];$("nudge-status").textContent="Unknown";$("nudge-values").textContent="Unknown";}
  else {const names=["Auto","MMA8451","MMA8452","MMA8453","LIS3DH","ADXL345"],statuses=["Disabled","Searching","Detected","No matching sensor","Multiple matching sensors; select a type or disconnect extras","Bus error; retrying"];$("nudge-status").textContent=`${statuses[state.status]??"Unknown"}${state.sensor?` · ${names[state.sensor]} at 0x${state.address.toString(16)}`:""} · Errors: ${state.errors} · Sample counter: ${state.samples}`;
   if(state.status===2&&state.seen){$("nudge-values").textContent=`Raw X/Y: ${state.raw.join(" / ")} mg · Filtered X/Y: ${state.filtered.join(" / ")} mg`;nudgeHistory.push([...state.raw,...state.filtered]);if(nudgeHistory.length>100)nudgeHistory.shift();}else {nudgeHistory=[];$("nudge-values").textContent="No fresh sensor readings";}}
  for(let k=0;k<4;k++)$(`nudge-line-${k}`).setAttribute("points",nudgeHistory.map((v,i)=>`${40+i*550/99},${85-Math.max(-2000,Math.min(2000,v[k]))*75/2000}`).join(" "));
 }
 function invalidateLive(){paintJoystick(null);paintNudge(null);
  outputMask=null;paintOutputState();
  doc.querySelectorAll('[data-input-block]').forEach(cell=>{cell.classList.remove('current','active','latched');cell.querySelector('.input-current').textContent='Unknown';cell.querySelector('.input-latched').textContent='';});
  if($('analog-value'))$('analog-value').textContent='ADC: unknown';
  if($('calibration'))$('calibration').textContent='Active ADC unknown';
 }
 function invalidateMonitoring(){generation++;cancel(pollTimer);invalidateLive();$('monitor-status').hidden=true;}
 function setupInputBlocks(){
  const joy=$('joystick-buttons');for(let i=0;i<80;i++){const cell=doc.createElement('div');cell.className='input-block';cell.dataset.joystickButton=i;const b=doc.createElement('b');b.textContent=String(i+1);const span=doc.createElement('span');span.textContent='Unknown';cell.append(b,span);joy.append(cell);}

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
  if(!armed||activeBoard?.collision||activeBoard?.conflict||session?.dirty||!session?.loaded||!outputAvailable(session.active,channel-1)){tell('Arm the test with clean, saved settings first.',true);return;}
  run(async()=>{const level=Number($('output-level-meter').value),duration=Number($('led-duration').value);ledTest(channel,level,duration);
   testOwner=activeBoard;await session.client.led(channel,level,duration);outputMask=await session.outputStatusRead();paintOutputState();
   $('led-queue-status').textContent=`Channel ${channel}: ${duration} ms pulse requested.`;
  });
 }
 function setupTabs(){const buttons=[...doc.querySelectorAll('[data-tab-button]')],panels=[...doc.querySelectorAll('[data-tab]')];const select=tab=>{activeTab=tab;invalidateMonitoring();buttons.forEach(b=>b.setAttribute('aria-selected',String(b.dataset.tabButton===tab)));panels.forEach(p=>p.hidden=p.dataset.tab!==tab||(p.id==='joystick-monitor'&&!(session?.settings?.device_mask&1)));if(session?.loaded&&!busy)startPolling();};buttons.forEach(b=>b.addEventListener('click',()=>select(b.dataset.tabButton)));select('inputs');}
 function setup(){const dirs=$('gpio-directions');for(let ch=0;ch<32;ch++){const label=doc.createElement('label'),sel=doc.createElement('select');label.textContent=`D${ch+22} / LW ${ch+1}`;sel.dataset.direction=ch;options(sel,[{value:0,label:'Output'},{value:1,label:'Input'}]);sel.addEventListener('change',()=>{const s=session.settings;const previous=s.outputs[ch].input;if(!confirm('Change GPIO direction? Conflicting input and output assignments will be cleared when this change is saved. Disconnect attached output hardware first.')){sel.value=String(previous);return;}s.outputs[ch].input=Number(sel.value);normalizeAllocation(s);changed();paint();});label.append(sel);dirs.append(label);} $('pin-table').replaceChildren();$('output-policy-table').replaceChildren();options($('shift'),[{value:255,label:'Disabled'},...INPUTS.map((label,value)=>({value,label}))]); options($('tilt_joystick'),[1].map(value=>({value,label:`Joystick ${value}`}))); options($('tilt_x_axis'),AXES.map((label,value)=>({value,label}))); options($('tilt_y_axis'),AXES.map((label,value)=>({value,label}))); updateTiltControls();setupInputBlocks();setupOutputPolicy();setupNight();setupTabs();paintLedPreview();
  const body=$('pin-table'); INPUTS.forEach((name,i)=>{const tr=doc.createElement('tr');tr.dataset.index=i;for(let n=0;n<5;n++)tr.append(doc.createElement('td'));tr.children[0].textContent=name;body.append(tr);});
  for(const id of ['shift','night-input','tilt_mode','tilt_joystick','tilt_x_axis','tilt_y_axis'])$(id).addEventListener('change',()=>{if(id==='night-input'){reserveDedicatedSource(session.settings,'night',$(id).value);}else if(id==='shift'){reserveDedicatedSource(session.settings,'shift',$(id).value);}else session.settings[id]=Number($(id).value);if(id==='tilt_mode'&&session.settings.tilt_mode){for(const i of [18,19])applyRoleChange(session.settings.pins[i],0);if([18,19].includes(Number(session.settings.night.input))){session.settings.night.input=255;session.settings.night.enabled=0;}if([18,19].includes(Number(session.settings.shift)))session.settings.shift=255;}if(id==='tilt_mode')updateTiltControls();changed();paint();});
  doc.querySelectorAll('.device-mask').forEach(x=>x.addEventListener('change',()=>{const bit=Number(x.dataset.bit);if(bit===5&&!confirm('Change LED-Wiz mode? Conflicting assignments will be cleared. Disconnect attached output hardware before changing pin direction.')){x.checked=!x.checked;return;}session.settings.device_mask=x.checked?session.settings.device_mask|(1<<bit):session.settings.device_mask&~(1<<bit);if(bit===5)normalizeAllocation(session.settings);changed();paint();}));
  for(const k of nudgeFields)$(`nudge-${k}`).addEventListener('input',()=>{session.settings.nudge[k]=Number($(`nudge-${k}`).value);changed();});
  nudgeFlags.forEach((k,i)=>$(`nudge-${k}`).addEventListener('change',()=>{const n=session.settings.nudge;n.orientation=$(`nudge-${k}`).checked?n.orientation|(1<<i):n.orientation&~(1<<i);changed();}));
  $('nudge-drift').addEventListener('change',()=>{session.settings.nudge.drift=Number($('nudge-drift').checked);changed();});
  $('nudge-clear-zero').addEventListener('click',()=>{session.settings.nudge.offset_x=session.settings.nudge.offset_y=0;changed();paint();});
  $('nudge-calibrate').addEventListener('click',()=>run(async()=>{if(!session.active.tilt_mode||!session.settings.tilt_mode||session.settings.nudge.sensor!==session.active.nudge.sensor||session.settings.nudge.rate!==session.active.nudge.rate)throw Error('Save the sensor selection and rate before calibration');await stopTestOwner();tell('Keep the cabinet still while collecting fresh samples.');const offsets=await session.client.calibrateNudge();Object.assign(session.settings.nudge,offsets);changed();paint();tell('Zero offsets captured. Select Save & Verify to apply.');}));
  for(const k of ['minimum','center','maximum','deadzone','smoothing'])$(k).addEventListener('input',()=>{session.settings.pins[calSelected][k]=Number($(k).value);changed();}); $('reverse').addEventListener('change',()=>{session.settings.pins[calSelected].reverse=Number($('reverse').checked);changed();});
  $('cal-pin').addEventListener('change',()=>{calSelected=Number($('cal-pin').value);paintCalibration();}); $('reset-calibration').addEventListener('click',()=>resetCalibration());
  for(const field of ['minimum','center','maximum'])$(`capture-${field}`).addEventListener('click',()=>run(async()=>{if(!session.active?.pins[calSelected]||session.active.pins[calSelected].mode<2)throw Error('Assign the selected analog pin before capture');const live=await session.client.live(calSelected-20);session.settings.pins[calSelected][field]=live.raw; if($('analog-value'))$('analog-value').textContent=`ADC: ${live.raw} · position ${live.position}`;changed();paintCalibration();tell(`Captured ${field} from ${INPUTS[calSelected]}; review and save.`);}));
  $('output-level-meter').addEventListener('input',paintLedPreview);$('led-arm-output').addEventListener('change',()=>{armed=$('led-arm-output').checked;render();$('led-queue-status').textContent=armed?'Armed; no output sent.':'Disarmed.';if(!armed&&testOwner)run(stopTestOwner);});
  $('night-toggle').addEventListener('change',()=>{if(session?.loaded){session.settings.night.toggle=Number($('night-toggle').checked);changed();}});
  options($('night-input'),[{value:255,label:'Disabled'},...INPUTS.map((label,value)=>({value,label}))]); options($('ledwiz-id'),Array.from({length:16},(_,i)=>({value:i+1,label:String(i+1)}))); $('ledwiz-id-save').addEventListener('click',()=>run(async()=>{if(!session?.client.setLedId)throw Error('LED-Wiz ID operation is not supported by this firmware client');const id=Number($('ledwiz-id').value);if(activeBoard?.collision||activeBoard?.conflict)throw Error('Resolve identity conflict first');if(manager.boards.some(b=>b!==activeBoard&&b.connected&&((b.usbMask&32&&b.session.ledwizId.enumerated===id)||(ledEnabled(b.session.active)&&b.session.ledwizId.saved===id))))throw Error(`LED-Wiz ID ${id} is already in use by another visible board`);if(session.dirty){session.settings.ledwizId=id;changed();paint();tell('LED-Wiz ID staged; Save & Verify to apply.');return;}if(!confirm(`Save LED-Wiz ID ${id}? A USB power cycle is required.`))return;await stopTestOwner();await session.client.setLedId(id);const read=await session.client.ledId();const enumerated=typeof read==='object'?read.enumerated:read;session.ledwizId={saved:id,enumerated};session.settings.ledwizId=id;if(session.active)session.active.ledwizId=id;$('ledwiz-id').value=String(id);if($('ledwiz-id-status'))$('ledwiz-id-status').textContent=`Saved ${id}; USB currently enumerates as ${enumerated??'unknown'}. Power cycle required.`;tell(`LED-Wiz ID ${id} saved. USB currently enumerates as ${enumerated??'unknown'}; power cycle USB to apply.`);}));
  $('led-stop').addEventListener('click',()=>{if(busy){stopQueued={session,transport};$('led-queue-status').textContent='Stop All queued behind the active action.';return;}run(async()=>sendStop());}); $('disable-all').addEventListener('click',()=>{if(!confirm('Disable all input assignments in the current configuration? This does not save until you click Save & Verify.'))return;session.settings.pins.forEach(p=>applyRoleChange(p,0));session.settings.shift=255;session.settings.tilt_mode=0;session.settings.night.input=255;session.settings.night.enabled=0;changed();paint();tell('All inputs disabled. Select Save & Verify to apply changes.');});
  $('connect').addEventListener('click',()=>{if(busy)return;/* requestDevice must retain user activation */const request=nav.hid.requestDevice({filters:[{vendorId:0xfafa,usagePage:0xff00,usage:1}]});request.catch(()=>{});run(async()=>{await discover(await request);});});
  $('refresh-boards').addEventListener('click',queueDiscovery);
  async function readDiagnostics(){const d=await session.client.diagnostics();const reset=n=>['POR','EXT','BOR','WDT','JTAG'].filter((_,i)=>n&(1<<i)).join(' / ')||'unknown';$('diagnostic-result').textContent=[`USB MCU ${d.usb.release===31?'V1.3.1':`V1.${d.usb.release}`} | Reset: ${reset(d.usb.reset)} | UART errors/drops: ${d.usb.errors}/${d.usb.drops}`,d.mega?`Mega MCU ${d.mega.release===31?'V1.3.1':`V1.${d.mega.release}`} | Reset: ${reset(d.mega.reset)} | UART errors/drops: ${d.mega.errors}/${d.mega.drops} | Link losses: ${d.mega.linkLosses}`:'Mega handshake unavailable',d.info?`Generation ${d.info.generation} | Storage schema ${d.info.storage} | ${d.info.busy?'writing':d.info.failed?'last write failed':'idle'}`:'',d.input?`HID event queue drops: ${d.input.drops} | Pending transitions: ${d.input.queued}`:'',`Browser monitor retries/failures: ${transport.monitorStats?.retries??0}/${transport.monitorStats?.failures??0}`,transport.monitorStats?.lastIssue?`Last monitor issue: ${transport.monitorStats.lastIssue}`:'',`USB mask: ${d.enumeratedMask} / saved ${d.savedMask} | ${d.matched?'Descriptors matched':'Descriptors pending or link unavailable'}`,d.mega?`Maintenance: ${d.mega.flags&4?'ON':'OFF'} | Outputs: ${d.mega.flags&16?'permitted':'inhibited'}`:''].filter(Boolean).join('\n');}
  $('diagnostics').addEventListener('click',()=>run(readDiagnostics));
  for(const [id,on] of [['maintenance-on',true],['maintenance-off',false]])$(id).addEventListener('click',()=>run(async()=>{if(!on&&!confirm('Resume output commands on this board? Ensure it is safe to energise connected loads.'))return;await stopTestOwner();await session.client.maintenance(on);await readDiagnostics();tell(on?'Maintenance enabled. Outputs stopped.':'Maintenance disabled. Fresh output commands may activate loads.');}));
  $('rollback').addEventListener('click',()=>run(async()=>{if(!confirm('Restore the previous verified EEPROM configuration, including LED-Wiz ID and GPIO directions? Disconnect cabinet loads first. Unsaved changes will be discarded.'))return;await stopTestOwner();await session.client.rollback();await session.load();if(activeBoard){activeBoard.conflict=false;activeBoard.meta.name=session.name;activeBoard.meta.joysticks=activeBoard.savedLabels??activeBoard.meta.joysticks;editNames();}paint();await readDiagnostics();tell('Previous configuration restored. Fully power cycle if USB settings changed.');}));
  $('board-select').addEventListener('change',()=>{const key=$('board-select').value;run(async()=>choose(manager.boards.find(b=>b.key===key)));});
  $('disconnect').addEventListener('click',()=>run(async()=>{if(session.dirty&&!confirm('Disconnect? Unsaved changes will be retained until the page closes.'))return;await stopTestOwner();invalidateMonitoring();resetTransient();await manager.disconnect(activeBoard);tell('Controller disconnected.');}));
  $('identify-board').addEventListener('click',()=>run(async()=>{if(!activeBoard?.connected||activeBoard.collision)throw Error('Select a unique connected board');await session.client.identify();tell('USB RX indicator flashing for two seconds.');}));
  for(const id of ['board-name',...Array.from({length:1},(_,i)=>`joystick-name-${i}`)])$(id).addEventListener('input',()=>{if(!activeBoard||activeBoard.collision||busy)return;session.name=$('board-name').value.trim()||DEFAULT_USB_NAME;activeBoard.meta.name=session.name;activeBoard.meta.joysticks=[safeName($('joystick-name-0').value)];changed();});
  $('cabinet-export').addEventListener('click',()=>run(async()=>download(cabinetBackup(manager.boards),'LWCLONEU2_WEB-cabinet.json')));
  $('cabinet-import').addEventListener('click',()=>$('cabinet-file').click());
  $('cabinet-file').addEventListener('change',()=>run(async()=>{const f=$('cabinet-file').files?.[0];$('cabinet-file').value='';if(!f)return;const plan=planCabinetRestore(await f.text(),manager.boards);if(!confirm(`Stage configuration drafts for ${plan.map(x=>boardLabel(x.b)).join(', ')}? Current unsaved edits and names for these boards will be replaced. Legacy Joystick 2–4 mappings are disabled. LED-Wiz IDs stay unchanged. No hardware writes until each board is saved.`))return;await stopTestOwner();for(const {b,settings,meta} of plan){b.session.settings=settings;b.session.dirty=true;b.meta=meta;b.session.name=meta.name||DEFAULT_USB_NAME;}editNames();paint();tell('Cabinet configurations staged. Select each board and Save & Verify separately.');}));
  $('load').addEventListener('click',()=>run(async()=>{if(session.dirty&&!confirm('Discard unsaved changes and reload active settings?'))return;resetTransient();await session.load();if(activeBoard){activeBoard.conflict=false;activeBoard.meta.name=session.name;activeBoard.meta.joysticks=activeBoard.savedLabels??activeBoard.meta.joysticks;editNames();}paint();})); $('defaults').addEventListener('click',()=>run(async()=>{if(session.dirty&&!confirm('Discard unsaved changes and load factory defaults?'))return;resetTransient();await session.defaults();paint();tell('Factory defaults loaded. Select Save & Verify to apply them.');}));
  $('save').addEventListener('click',()=>run(async()=>{if(activeBoard?.collision||activeBoard?.conflict||!activeBoard?.connected&& !fixture)throw Error('Resolve board identity or connection before saving');if(session.active&&session.settings.outputs.some((_,i)=>outputAvailable(session.settings,i)!==outputAvailable(session.active,i))&&!confirm('Apply new GPIO directions? Disconnect cabinet output power and wiring from any reassigned pins before continuing.'))return;if(ledEnabled(session.settings)&&manager.boards.some(b=>b!==activeBoard&&b.connected&&((b.usbMask&32&&b.session.ledwizId.enumerated===session.settings.ledwizId)||(ledEnabled(b.session.active)&&b.session.ledwizId.saved===session.settings.ledwizId))))throw Error('LED-Wiz ID already used by another visible board. Select a different ID first.');await stopTestOwner();resetTransient();try{await session.save();if(activeBoard){try{storeMetadata(storage,activeBoard);activeBoard.savedLabels=[...activeBoard.meta.joysticks];}catch(e){session.dirty=true;throw e;}}paint();editNames();const usb=await session.client.usbState();const expected=session.settings.device_mask; if(usb[0]!==expected||session.ledwizId.enumerated!==session.ledwizId.saved||session.activeName!==session.enumeratedName)tell(`Configuration saved and verified. Unplug USB and remove other Arduino power, then reconnect to apply USB device changes.`);else tell('Configuration saved and verified.');}finally{await drainStop();}}));
  $('export').addEventListener('click',()=>{download(activeBoard?JSON.stringify(boardBackup(activeBoard),null,2):exportBackup(session.settings),activeBoard?backupFilename(activeBoard):'LWCLONEU2_WEB-config.json');}); $('import').addEventListener('click',()=>$('backup').click()); $('backup').addEventListener('change',()=>run(async()=>{const f=$('backup').files?.[0];if(!f)return;if(session.dirty&&!confirm('Discard unsaved changes and load this configuration?')){ $('backup').value='';return;}const text=await f.text();$('backup').value='';const source=JSON.parse(text);if(source.board?.identity&&activeBoard&&source.board.identity!==activeBoard.identity&&!confirm(`This backup belongs to ${source.board.identity}, not ${activeBoard.identity}. Load its settings into the selected board?`))return;const changeId=!!activeBoard&&Number(source.settings?.ledwizId)!==session.ledwizId.saved&&confirm(`Also change this board’s LED-Wiz ID to ${source.settings?.ledwizId}? Cancel keeps the destination ID.`);const imported=activeBoard?importForBoard(text,activeBoard,{changeId}):importBackup(text);await stopTestOwner();if(source.schema<4&&!confirm('Older multi-joystick backup: Joystick 2–4 assignments and nudge assigned to those joysticks will be disabled. Continue?'))return;session.settings=imported;if(activeBoard&&source.board?.identity===activeBoard.identity&&source.board.name&&confirm('Restore the saved board name and joystick label as well?')){session.name=String(source.board.name);activeBoard.meta.name=session.name;activeBoard.meta.joysticks=[safeName(source.board.joysticks?.[0])];editNames();}session.dirty=true;resetTransient();paint();tell('Configuration loaded. Select Save & Verify to apply it to the controller.');}));
 }
 function resetCalibration(){if(!session?.loaded)return;const q=session.settings.pins[calSelected];if(!q)return;Object.assign(q,{minimum:0,center:512,maximum:1023,deadzone:0,reverse:0,smoothing:0});changed();paintCalibration();tell(`Calibration for ${INPUTS[calSelected]} reset. Save & Verify to apply changes.`);}
 function sourceChoices(exclude){const blocked=session?.settings?.tilt_mode?[18,19]:[];return [{value:255,label:'Disabled'},...INPUTS.map((label,value)=>({value,label,disabled:value===exclude||blocked.includes(value)||!!session?.loaded&&!inputAvailable(session.settings,value)}))];}
 function paintCalibration(){if(!session?.loaded)return;const p=session.settings.pins[calSelected];const analog=!!p&&p.mode>=2;if(!p)return;for(const k of ['minimum','center','maximum','deadzone','smoothing'])$(k).value=p[k];$('reverse').checked=!!p.reverse;$('reset-calibration').disabled=!analog;$('calibration').textContent=analog?`Save & Verify to apply calibration changes for ${INPUTS[calSelected]}.`:'No analog channel selected.';}
 function paint(){if(!session?.loaded)return;const s=session.settings;for(const k of nudgeFields)$(`nudge-${k}`).value=s.nudge[k];nudgeFlags.forEach((k,i)=>$(`nudge-${k}`).checked=!!(s.nudge.orientation&(1<<i)));$('nudge-drift').checked=!!s.nudge.drift;$('joystick-monitor').hidden=!(s.device_mask&1)||activeTab!=='joystick';const joyTab=doc.querySelector('[data-tab-button="joystick"]');joyTab.hidden=!(s.device_mask&1);if(joyTab.hidden&&activeTab==='joystick')doc.querySelector('[data-tab-button="inputs"]').click();
  const led=ledEnabled(s),count=INPUTS.filter((_,i)=>inputAvailable(s,i)).length,outCount=s.outputs.filter((_,i)=>outputAvailable(s,i)).length;
  $('gpio-summary').textContent=`${count} available inputs · ${outCount} available outputs`;
  $('gpio-allocation').hidden=!led;$('ledwiz-id-group').hidden=!led;$('night-controls').hidden=!led;$('night-source-group').hidden=!led;
  const outTab=doc.querySelector('[data-tab-button="output"]');outTab.hidden=!led;if(!led&&activeTab==='output')doc.querySelector('[data-tab-button="inputs"]').click();
  doc.querySelectorAll('[data-direction]').forEach(x=>x.value=String(s.outputs[Number(x.dataset.direction)].input));
  options($('tilt_joystick'),[1].map(value=>({value,label:joystickLabel(activeBoard,value-1)})));options($('shift'),sourceChoices(s.night.input));options($('night-input'),sourceChoices(s.shift));$('shift').value=String(s.shift);$('tilt_mode').value=String(s.tilt_mode);$('tilt_joystick').value=String(s.tilt_joystick);$('tilt_x_axis').value=String(s.tilt_x_axis);$('tilt_y_axis').value=String(s.tilt_y_axis);$('night-input').value=String(s.night.input);$('night-toggle').checked=!!s.night.toggle;const idState=session.ledwizId??s.ledwizId??1;const saved=typeof idState==='object'?(idState.saved??idState.current??1):idState;const enumerated=typeof idState==='object'?idState.enumerated:undefined;$('ledwiz-id').value=String(s.ledwizId??saved);if($('ledwiz-id-status'))$('ledwiz-id-status').textContent=enumerated&&enumerated!==saved?`Saved ${saved}; USB currently enumerates as ${enumerated}. Power cycle required.`:`Saved ${saved}.`;updateTiltControls();
  doc.querySelectorAll('.device-mask').forEach(x=>x.checked=!!(s.device_mask&(1<<Number(x.dataset.bit))));
  doc.querySelectorAll('#pin-table tr').forEach((tr,i)=>{const q=s.pins[i];tr.hidden=!inputAvailable(s,i);if(!q||tr.hidden)return;const type=tr.children[1],dev=tr.children[2],normal=tr.children[3],shifted=tr.children[4];for(const cell of [type,dev,normal,shifted])cell.replaceChildren();
   const isDedicated=isDedicatedSource(s,i);
   const mode=doc.createElement('select');roleOptions(i).forEach(({label,value})=>{const o=doc.createElement('option');o.value=value;o.textContent=label;mode.append(o);});mode.value=String(q.mode);mode.disabled=isDedicated||(s.tilt_mode&&[18,19].includes(i));mode.setAttribute('aria-label',`${INPUTS[i]} type`);mode.addEventListener('change',()=>{applyRoleChange(q,mode.value);if(q.mode>=2)q.axis=q.axis===255?0:q.axis;changed();paint();});type.append(mode);if(q.mode===1){const timing=doc.createElement('div');timing.className='debounce-controls';for(const [k,label] of [['pressMs','Press'],['releaseMs','Release']]){const l=doc.createElement('label');l.textContent=label+' ms';const v=doc.createElement('input');v.type='number';v.min=1;v.max=16;v.value=q[k];v.setAttribute('aria-label',`${INPUTS[i]} ${label} debounce`);v.addEventListener('change',()=>{q[k]=Number(v.value);changed();});l.append(v);timing.append(l);}type.append(timing);}
   const ds=doc.createElement('select');deviceOptions(q,i).forEach(x=>{const o=doc.createElement('option');o.value=x.value;o.textContent=x.label;o.disabled=x.disabled;ds.append(o);});ds.value=String(q.device);ds.disabled=isDedicated||(s.tilt_mode&&[18,19].includes(i));ds.setAttribute('aria-label',`${INPUTS[i]} device`);ds.addEventListener('change',()=>{applyDeviceChange(q,ds.value);delete q.mixedDevice;changed();paint();});dev.append(ds);
   const addAction=(cell,layer)=>{if(q.mode>=2){if(layer==='shifted'){const same=doc.createElement('span');same.textContent='Same axis';same.className='same-axis';cell.append(same);return;}const ax=doc.createElement('select');AXES.forEach((label,v)=>{const o=doc.createElement('option');o.value=v;o.textContent=`Axis ${label}`;ax.append(o);});ax.value=String(q.axis);ax.setAttribute('aria-label',`${INPUTS[i]} axis`);ax.disabled=isDedicated||(s.tilt_mode&&[18,19].includes(i));ax.addEventListener('change',()=>{q.axis=Number(ax.value);changed();});cell.append(ax);return;}const sel=doc.createElement('select');setActionSelect(sel,q,layer);sel.disabled=sel.disabled||isDedicated||s.tilt_mode&&[18,19].includes(i);sel.setAttribute('aria-label',`${INPUTS[i]} ${layer} keybind`);sel.addEventListener('change',()=>{q[layer]=sel.value==='custom'?{type:3,value:1}:parseAction(sel.value);changed();paint();});cell.append(sel);if(q[layer].type===3){const custom=doc.createElement('input');custom.type='number';custom.value=q[layer].value;custom.min=1;custom.setAttribute('aria-label',`${INPUTS[i]} ${layer} custom media command ID`);custom.addEventListener('input',()=>{q[layer]={type:3,value:Math.max(1,Number(custom.value)||1)};changed();});cell.append(custom);}};
   addAction(normal,'normal');addAction(shifted,'shifted');tr.classList.toggle('selected',i===selected);tr.onclick=e=>{if(!rowClickIsSelection(e))return;selected=i;paint();};});
  const analog=s.pins.map((q,i)=>q.mode>=2?{value:i,label:`${INPUTS[i]} · ${q.mode===2?'Centered':'Plunger'} · Axis ${AXES[q.axis]}`}:null).filter(Boolean);options($('cal-pin'),analog);if(analog.some(x=>x.value===calSelected))$('cal-pin').value=String(calSelected);else if(analog[0]){calSelected=analog[0].value;$('cal-pin').value=String(calSelected);}paintCalibration();paintOutputPolicy();$('calibration').textContent=analog.length?'Capture uses the selected saved analog input.':'No analog pins assigned.';}
 function changed(){resetTransient();session.dirty=true;render();}
 function render(){
  const loaded=!!session?.loaded,connected=!!transport&&!transport.closed&&(!activeBoard||activeBoard.connected),blocked=!!activeBoard?.collision||!!activeBoard?.conflict;
  paintBoards();$('board-select').disabled=busy;$('refresh-boards').disabled=busy||!secure||!nav?.hid?.getDevices;$('identify-board').disabled=busy||!connected||blocked;for(const id of ['board-name',...Array.from({length:1},(_,i)=>`joystick-name-${i}`)])$(id).disabled=busy||!activeBoard||!!activeBoard.collision;$('cabinet-export').disabled=busy||!manager.boards.some(b=>b.connected);$('cabinet-import').disabled=$('cabinet-export').disabled;
  $('editor').disabled=!loaded||busy||!connected||blocked;syncInputModes();
  for(const id of ['load','defaults','export','import','disable-all'])$(id).disabled=!loaded||busy;
  $('save').disabled=!loaded||busy||!connected||blocked||!session.canSave;$('load').disabled=!loaded||busy||!connected||!!activeBoard?.collision;$('defaults').disabled=!loaded||busy||!connected||blocked;$('import').disabled=!loaded||busy||!connected||blocked;$('disable-all').disabled=!loaded||busy||!connected||blocked;
  doc.querySelectorAll('[data-output]').forEach(x=>x.disabled=!loaded||busy||!connected||blocked);
  doc.querySelectorAll('.output-test-button').forEach((b,i)=>b.disabled=!loaded||!connected||busy||blocked||!armed||session.dirty||!outputAvailable(session.active,i));
  $('led-arm-output').disabled=!loaded||!connected||busy||blocked||!!session?.dirty||!session?.active?.outputs.some((_,i)=>outputAvailable(session.active,i));$('ledwiz-id-save').disabled=!loaded||!connected||busy||blocked;$('ledwiz-id-save').textContent=session?.dirty?'Set draft LED-Wiz ID':'Save LED-Wiz ID';
  for(const id of ['maintenance-on','maintenance-off','diagnostics','rollback'])$(id).disabled=!loaded||!connected||busy||!!activeBoard?.collision; $('rollback').disabled||=blocked; $('maintenance-off').disabled||=blocked; $('led-stop').disabled=!connected||!!activeBoard?.collision;$('disconnect').disabled=!connected||busy;
  $('connect').disabled=busy||!secure||!nav?.hid?.requestDevice;
  $('connection').textContent=connected?'Connected':'Disconnected';
  $('dirty').textContent=!loaded?'Nothing loaded':session.dirty?'Unsaved changes':'Configuration loaded';
  if(loaded){try{validate(session.settings);validateUSBName(session.name??DEFAULT_USB_NAME);$('validation').textContent='Configuration valid';}catch(e){$('validation').textContent=e.message;}}else $('validation').textContent='Connect a controller to edit settings.';
  paintOutputState();
 }
 async function run(fn){
  if(busy||disposed)return;busy=true;cancel(pollTimer);render();
  try{if(monitorWork)await monitorWork;await fn();}
  catch(e){tell(e.message,true);if(transport?.closed){invalidateMonitoring();resetTransient();}}
  finally{await drainStop();busy=false;render();if(session?.loaded&&!doc.hidden)startPolling();if(pendingDiscovery){pendingDiscovery=false;schedule(queueDiscovery,0);}}
 }
 async function sendStop(){
  stopQueued=null;testOwner=null;resetTransient();
  try{await session.client.led(255,0,0);outputMask=await session.outputStatusRead();paintOutputState();$('led-queue-status').textContent='Stop All acknowledged; firmware status refreshed.';tell('Stop All sent.');}
  catch(e){outputMask=null;paintOutputState();throw e;}
 }
 async function drainStop(){const target=stopQueued;stopQueued=null;if(!target)return;if(!target.transport||target.transport.closed){tell('Stop All not sent: original controller disconnected.',true);return;}try{if(target.session===session)await sendStop();else await target.session.client.led(255,0,0);}catch(e){tell(`Stop All failed: ${e.message}`,true);}}
 async function pollInputs(){
  if(!session?.loaded||busy||doc.hidden||!transport||transport.closed||activeBoard?.collision)return;
  const token=generation,owner=session,tab=activeTab,valid=()=>!disposed&&!doc.hidden&&token===generation&&session===owner&&owner.loaded&&!transport.closed;
  if(tab==='output'){
   const mask=await owner.outputStatusRead();if(valid()){outputMask=mask;paintOutputState();}return;
  }
  if(tab==='nudge'){const state=await owner.client.nudge();if(valid())paintNudge(state);return;}
  if(tab==='joystick'){if((owner.active.device_mask&1)&&owner.client.joystick){const state=await owner.client.joystick();if(valid())paintJoystick(state);}else paintJoystick(null);return;}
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
  cancel(pollTimer);if(disposed||doc.hidden||!session?.loaded||!transport||transport.closed||activeBoard?.collision)return;
  const tick=async()=>{
   if(disposed||doc.hidden||busy||monitoring||!session?.loaded||!transport||transport.closed||activeBoard?.collision)return;
   monitoring=true;
   const token=generation,owner=transport;
   const current=()=>!disposed&&token===generation&&owner===transport&&!doc.hidden&&!owner.closed;
   const monitorStatus=$('monitor-status');
   monitorWork=(async()=>{try{await pollInputs();if(current()){const n=owner.monitorStats?.retries??0;monitorStatus.hidden=!n;monitorStatus.textContent=n?`Live monitoring active — ${n} communication ${n===1?'retry':'retries'} this session. See diagnostics if increasing.`:'';}}catch(e){if(current()){invalidateLive();monitorStatus.hidden=false;monitorStatus.textContent=`Live status unavailable: ${e.message}. Monitoring will retry automatically; check Reliability & diagnostics if this persists.`;}}})();
   await monitorWork;monitorWork=null;monitoring=false;render();
   if(!disposed&&!doc.hidden&&!busy&&session?.loaded&&!transport.closed&&!activeBoard?.collision)pollTimer=schedule(tick,activeTab==='nudge'?100:500);
  };pollTimer=schedule(tick,100);
 }

 const visibilityChanged=()=>{invalidateMonitoring();resetTransient();if(doc.hidden&&testOwner){stopQueued={session:testOwner.session,transport:testOwner.transport};if(!busy)run(drainStop);}if(!doc.hidden&&session?.loaded&&!busy)startPolling();};doc.addEventListener('visibilitychange',visibilityChanged);
 setup();nav?.hid?.addEventListener?.('connect',connectedEvent);globalThis.addEventListener?.('beforeunload',unload);if(!fixture&&secure&&nav?.hid?.getDevices)schedule(queueDiscovery,0);if(fixture){session=fixture;transport=fixture.transport??fixture.client?.transport??transport;session.loaded=true;session.dirty=!!session.dirty;if(!('canSave' in session))Object.defineProperty(session,'canSave',{value:true,writable:true,configurable:true});session.active=session.active??session.settings;paint();}if(!secure||!nav?.hid){$('support').textContent='WebHID unavailable; use Chromium on localhost or HTTPS.';tell('WebHID is unavailable in this browser.',true);}render();return {get session(){return session;},dispose(){disposed=true;nav?.hid?.removeEventListener?.('connect',connectedEvent);globalThis.removeEventListener?.('beforeunload',unload);for(const b of manager.boards)b.transport.close(b===testOwner).catch(()=>{});doc.removeEventListener('visibilitychange',visibilityChanged);invalidateMonitoring();resetTransient();if(fixture)transport?.close();}};
}
if(typeof window!=='undefined')window.__rewriteMount=mount;
if(typeof document!=='undefined'&&!(typeof location!=='undefined'&&location.search.includes('rewrite-test'))){const auto=mount({document,navigator,secure:globalThis.isSecureContext});if(typeof window!=='undefined')window.__rewriteAuto=auto;}
