# V2.5.3 release gates

Public release candidate, not bench-qualified stable firmware. Source uses the V1.55 firmware baseline with only the USB manufacturer descriptor changed in V2.5.0. Mark stable only after all applicable gates have recorded evidence.

- [ ] Verify [provenance and redistribution rights](../NOTICE.md), including V8 presentation and vendored LUFA.
- [ ] GitHub Actions host C/JS, real AVR builds and browser regression pass. Compare pre-cleanup and cleaned HEX files built with the same toolchain. Record compiler versions, flash/SRAM and warnings; assess stack margin.
- [ ] Both MCUs enumerate and reconnect on Linux and Windows; distinct IDs and USB names, input-only and LED-Wiz modes, two physical boards.
- [ ] With load power disconnected, repeated native full reads and configuration saves in both modes, including active dummy PWM and host traffic. Record any Command 4 timeouts, offset, generation and counters; investigate recurring errors. Avoid excessive EEPROM writes; test a finite series and restore original config.
- [ ] All GPIO, shift, debounce, toggle/pulse/turbo/long/double, encoder, keyboard/media, all joystick axes/buttons/hat and 16 ADC channels; check latency and transitions.
- [ ] All supported sensor models, actual rates, calibration, I²C failures, reset and recovery.
- [ ] Confirm blank/corrupt EEPROM handling, rollback, interrupted save, maintenance, watchdog and output rearm on physical hardware. Use dummy LEDs and logic analyzer; verify safe external reset bias and cutoff.
- [ ] DOF on Windows and VPX Standalone / LEDSpicer on Linux with actual versions recorded; no stuck outputs or dropped commands.
- [ ] Review installer/recovery instructions, test clean Linux/Windows install and restore on spare hardware, including both scripts with USBasp and ArduinoISP, verified curl downloads and udev installation.
- [ ] Confirm Pages simulator and real WebHID permissions on target browsers; offline package opens without network.
- [ ] Verify release assets and SHA-256; review draft before publishing as prerelease. Promote only after hardware gates pass.

## Compatibility evidence

| Target | Evidence |
|---|---|
| Mega 2560 Rev3 + ATmega16U2 | Intended hardware; user previously exercised earlier builds; no independent current-release physical test |
| CachyOS + Brave | User previously configured and flashed hardware; intermittent save timeout reported |
| LEDSpicer Linux | User reported success on earlier LED-Wiz interface baseline; current-release verification pending |
| Windows DOF / VPX | Pending |
| VPX Standalone Linux | Pending |
| Chrome / Chromium / Brave | WebHID target; live browser regression pending |
| Other browsers / CH340 / ATmega8U2 | Not supported as real hardware configurator/board targets |

See [bench checklist](BENCH-TEST.md) for detailed electrical validation. Host tests and simulator do not verify physical timing or safety.

- [ ] Confirm USB iManufacturer reads `LWCLONE_WEB` in LED-Wiz and input-only modes, with original VID/PID and product name preserved.
