#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -std=c99 -Wall -Wextra -Werror -I firmware tests/core_test.c firmware/runtime_core.c -o "$tmp/core"
cc -std=c99 -Wall -Wextra -Werror -I firmware tests/usb_layout_test.c -o "$tmp/usb-layout"
cc -std=c99 -Wall -Wextra -Werror -Ifirmware tests/nudge_test.c firmware/nudge.c firmware/runtime_core.c -o "$tmp/nudge"
"$tmp/nudge"
cc -std=c99 -Wall -Wextra -Werror -Ifirmware tests/behaviour_test.c firmware/runtime_core.c -o "$tmp/behaviour"
"$tmp/behaviour"
"$tmp/usb-layout"
cc -std=c99 -Wall -Wextra -Werror -Ifirmware tests/input_report_test.c firmware/runtime_core.c -o "$tmp/input-report"
"$tmp/input-report"
cc -std=c99 -Wall -Wextra -Werror -I firmware tests/storage_test.c firmware/runtime_core.c -o "$tmp/storage"
cc -std=c99 -Wall -Wextra -Werror -Wno-comment -Wno-unused-function -Wno-unused-parameter -D__AVR_ATmega2560__ -Itests/avr_mock -Ifirmware -Ifirmware/arduino_mega2560/m2560 tests/runtime_test.c firmware/runtime.c firmware/runtime_core.c firmware/nudge.c firmware/led.c -o "$tmp/runtime"
for scenario in standard blank corrupt maint v1 policy v3a v3b v4a v4b v5a v5b v6a v6b v8a v8b sharedstage remap input button80 ledcycle behaviour; do "$tmp/runtime" "$scenario"; done
"$tmp/storage"
cc -std=c99 -Wall -Wextra -Werror -Ifirmware tests/usb_name_test.c -o "$tmp/name"
"$tmp/name"
node --input-type=module - "$tmp/settings.bin" <<'JS'
import {writeFileSync} from 'node:fs';import {defaults,encode,crc} from './configurator/codec.mjs';const s=defaults();Object.assign(s.pins[0],{mode:1,device:1,normal:{type:3,value:0x223}});Object.assign(s.pins[20],{mode:2,device:2,axis:5});s.outputs[31]={pwm:1,positive:1,noisy:1,timeout:17,input:0};s.outputPins[0]=67;s.outputPins[31]=36;Object.assign(s.nudge,{sensor:5,rate:3,orientation:7,smoothing:4,gain:250,deadzone:15,offset_x:-321,offset_y:222,drift:1});const b=encode(s);writeFileSync(process.argv[2],b);console.log('JS cross-language CRC',crc(b));
JS
"$tmp/core" "$tmp/settings.bin"
node --test tests/config.test.mjs
