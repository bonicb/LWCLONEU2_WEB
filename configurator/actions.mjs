// UI action catalogue; protocol values defined independently in runtime_core.c.
import {AXES} from './codec.mjs';
const item=(type,value,label,group)=>({type,value,label,group});
const keys=new Map();
for(let i=0;i<26;i++)keys.set(4+i,String.fromCharCode(65+i));
for(let i=0;i<10;i++)keys.set(30+i,String((i+1)%10));
['Enter','Escape','Backspace','Tab','Space','Minus','Equal','Left bracket','Right bracket','Backslash','Non-US #','Semicolon','Apostrophe','Grave','Comma','Period','Slash','Caps Lock'].forEach((n,i)=>keys.set(40+i,n));
for(let i=0;i<12;i++){keys.set(58+i,`F${i+1}`);keys.set(104+i,`F${i+13}`);}
['Print Screen','Scroll Lock','Pause','Insert','Home','Page Up','Delete','End','Page Down','Right','Left','Down','Up','Num Lock','Keypad /','Keypad *','Keypad -','Keypad +','Keypad Enter','Keypad 1','Keypad 2','Keypad 3','Keypad 4','Keypad 5','Keypad 6','Keypad 7','Keypad 8','Keypad 9','Keypad 0','Keypad decimal','Non-US backslash','Application','Power','Keypad equal'].forEach((n,i)=>keys.set(70+i,n));
for(let i=116;i<=221;i++)if(!keys.has(i))keys.set(i,`HID key usage 0x${i.toString(16)}`);
export const ACTIONS=[item(0,0,'No action','None'),...[...keys].map(([v,n])=>item(1,v,n,'Keyboard')),
 ...['Left Ctrl','Left Shift','Left Alt','Left GUI','Right Ctrl','Right Shift','Right Alt','Right GUI'].map((n,i)=>item(2,i,n,'Modifier')),
 ...[[233,'Volume up'],[234,'Volume down'],[226,'Mute'],[205,'Play/pause'],[181,'Next track'],[182,'Previous track'],[183,'Stop'],[387,'Media select'],[402,'Calculator'],[547,'Browser home']].map(([v,n])=>item(3,v,n,'Media')),
 ...Array.from({length:32},(_,i)=>item(4,i+1,`Button ${i+1}`,'Joystick')),
 ...['Up','Right','Down','Left'].map((n,i)=>item(5,i,n,'Hat')),
 ...AXES.flatMap((n,i)=>[item(6,i*2,`${n} negative`,'Digital axes'),item(6,i*2+1,`${n} positive`,'Digital axes')]),
 item(7,0,'Alt + F4','Chords'),item(7,1,'Shift + F7','Chords'),
 ...Array.from({length:32},(_,i)=>item(8,i+1,`Output ${i+1}`,'LED-Wiz'))];
export const actionId=a=>`${a.type}:${a.value}`;
export function parseAction(id){const a=ACTIONS.find(a=>actionId(a)===id);if(!a)throw Error('Unknown action');return {type:a.type,value:a.value};}
