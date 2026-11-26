// Top view, USB on the left. Header order follows the Mega 2560 Rev3 pinout.
// Component orientation: Arduino Rev3 datasheet section 3.2 and full pinout, ICSP page.
// Illustration only: not a dimensioned PCB footprint.
export const MAP_WIDTH=1020, MAP_HEIGHT=550;
const row=(names,x,y,step=24)=>names.map((name,i)=>({name,x:x+i*step,y}));
export const MEGA_HEADERS=[
 ...row(['SCL','SDA','AREF','GND',...Array.from({length:6},(_,i)=>`D${13-i}`)],200,56),
 ...row(Array.from({length:8},(_,i)=>`D${7-i}`),452,56),
 ...row(Array.from({length:8},(_,i)=>`D${14+i}`),660,56),
 ...row(['NC','IOREF','RESET','3.3V','5V','GND','GND','VIN'],246,494),
 ...row(Array.from({length:8},(_,i)=>`A${i}`),458,494),
 ...row(Array.from({length:8},(_,i)=>`A${i+8}`),666,494),
 ...Array.from({length:18},(_,r)=>[0,1].map(c=>({name:r===0?'5V':r===17?'GND':`D${22+(r-1)*2+c}`,x:918+36*c,y:62+r*25}))).flat()
];
export const physicalPinName=name=>name==='SDA'?'D20':name==='SCL'?'D21':name;
// Decorative board and components are intentionally original vector art.
export function boardArtwork(){let leads='';for(let i=0;i<25;i++){const a=-65+i*5.4;leads+=`<path d="M${a} -71v-13 M${a} 71v13 M-71 ${a}h-13 M71 ${a}h13"/>`;}return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${MAP_WIDTH} ${MAP_HEIGHT}" aria-hidden="true" class="mega-art">
 <path d="M37 28H979Q992 28 992 42V507L968 531H37Q26 531 26 520V39Q26 28 37 28Z" fill="#17677c" stroke="#5293a5" stroke-width="3"/>
 <g fill="#0b2027" stroke="#7eb0b9" stroke-width="3"><circle cx="67" cy="48" r="12"/><circle cx="67" cy="511" r="12"/><circle cx="883" cy="40" r="10"/><circle cx="881" cy="517" r="10"/></g>
 <g fill="#13232a" stroke="#08171c" stroke-width="2"><rect x="184" y="39" width="248" height="34" rx="4"/><rect x="436" y="39" width="200" height="34" rx="4"/><rect x="644" y="39" width="200" height="34" rx="4"/><rect x="230" y="477" width="200" height="34" rx="4"/><rect x="442" y="477" width="200" height="34" rx="4"/><rect x="650" y="477" width="200" height="34" rx="4"/><rect x="899" y="46" width="74" height="457" rx="5"/></g>
 <g stroke="#9cbec4" stroke-width="2"><rect x="5" y="91" width="132" height="106" rx="7" fill="#aeb9bf"/><rect x="5" y="102" width="16" height="84" fill="#4a565d"/><path d="M30 105H119M30 116H119M30 172H119M30 183H119"/><rect x="17" y="372" width="112" height="104" rx="8" fill="#18252d"/><rect x="17" y="390" width="28" height="66" rx="4" fill="#0a141a"/></g>
 <g fill="#d0dbdf" stroke="#859ba5" stroke-width="2"><circle cx="166" cy="423" r="21"/><circle cx="166" cy="371" r="21"/><rect x="141" y="75" width="30" height="30" rx="3"/></g><circle cx="156" cy="90" r="9" fill="#b04f51"/>
 <g transform="translate(209 174)"><rect x="-28" y="-28" width="56" height="56" rx="2" fill="#20252b" stroke="#7b9098" stroke-width="2"/><text text-anchor="middle" y="4" fill="#dcece5" font-size="10">16U2</text></g>
 <g transform="translate(500 275)" stroke="#b5c0c5" stroke-width="2.2">${leads}<rect x="-71" y="-71" width="142" height="142" rx="5" fill="#20252b" stroke="#51616a"/><circle cx="-57" cy="-57" r="4" fill="#83939a" stroke="none"/></g>
 <g fill="#e3edf0" font-family="ui-monospace,monospace" text-anchor="middle"><text x="500" y="270" font-size="17" font-weight="700">ATmega</text><text x="500" y="291" font-size="16">2560</text><text x="287" y="284" font-size="26" font-weight="700">MEGA</text><text x="287" y="307" font-size="19">2560</text><text x="521" y="106" font-size="12">DIGITAL</text><text x="650" y="451" font-size="12">ANALOG IN</text><text x="330" y="451" font-size="12">POWER</text><text x="870" y="275" transform="rotate(-90 870 275)" font-size="12">DIGITAL 22–53</text></g>
 <g id="icsp-m2560" transform="translate(650 240)" fill="#14262c" stroke="#6f9ba4" stroke-width="1"><rect width="39" height="60" rx="4"/><g fill="#c3ad70" stroke="none"><rect data-icsp-pin="1" x="6" y="6" width="8" height="8"/>${[2,3,4,5,6].map(n=>`<circle data-icsp-pin="${n}" cx="${n%2?10:29}" cy="${10+Math.floor((n-1)/2)*20}" r="4"/>`).join('')}</g></g>
 <g id="icsp-m16u2" transform="translate(182 113)"><rect width="60" height="39" rx="4" fill="#14262c" stroke="#6f9ba4"/><g fill="#c3ad70">${[5,3,1,6,4,2].map((n,i)=>n===1?`<rect x="46" y="6" width="8" height="8"/>`:`<circle cx="${10+(i%3)*20}" cy="${10+Math.floor(i/3)*19}" r="4"/>`).join('')}</g></g>
 <g fill="#e3edf0" font-size="10" font-family="ui-monospace,monospace" text-anchor="middle"><text x="669" y="316">ICSP 2560</text><text x="212" y="104">ICSP 16U2</text><text x="644" y="253" text-anchor="end">1</text></g>
 <g fill="#a8bdc5"><rect x="252" y="183" width="19" height="46" rx="9"/><rect x="592" y="262" width="18" height="44" rx="9"/></g><g fill="#dbbf67"><rect x="302" y="151" width="10" height="7"/><rect x="320" y="151" width="10" height="7"/><rect x="338" y="151" width="10" height="7"/></g>
 </svg>`;}
