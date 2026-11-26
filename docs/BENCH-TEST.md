# V1.3 bench testing

Read [V1.3 input acceptance](V1.3-INPUT.md) and complete [V1.2 reliability acceptance](V1.2-RELIABILITY.md#electrical-safety-and-bench-acceptance) first. Older notes below document prior regression coverage; protocol 4, authoritative Mega configuration, input-only blank defaults, and persistent maintenance supersede protocol-2 behavior.

# Bench acceptance (not yet performed)

1. Build both images with a real AVR toolchain; verify flash against bootloader boundaries and SRAM/stack headroom. Resolve all compiler warnings and verify descriptor stream behavior before any flash. Preserve known-good flash and EEPROM dumps for both MCUs and use ISP recovery if necessary. Do not use the old upstream binaries in place of the new images.
2. With cabinet output power physically disconnected, enumerate the controller on Linux and Windows. Check LED-Wiz vendor/product ID, each USB interface, report lengths, zero mask, keyboard-only, single and multiple gamepads and mixed masks after USB power cycles. Confirm no spurious input on connect, disconnect or save. Test Chromium WebHID permissions and explicit device selection.
3. With switches/logic analyzer only, test all 68 possible inputs, press/release/latched status, shift while held, chords, custom consumer, buttons 1–32, hat directions, simultaneous opposing axis actions, and 16 analog inputs. Verify ADC settling and calibration against known voltages. Verify MMA8451 presence/absence, axis orientation, sensitivity, GPIO restoration and I2C fault recovery. Confirm analog range is adequate for your nudge/plunger use case.
4. Exercise valid and invalid saves, reload, defaults, JSON backup, power-cycle persistence, EEPROM interruption at multiple commit phases, CRC failure, USB mask/ID mismatch recovery and transport interruption. No invalid configuration may replace the prior valid one.
5. With logic analyzer or low-current LEDs and no solenoid power, verify every output for both polarity settings, PWM levels, all four pulse profiles, timeout lockout and rearm on release, local input mapping, noisy/night behavior, test limits, Stop All, USB heartbeat loss and reset-time pin state. Measure the timer ISR worst-case latency and pulse duration, including simultaneous DOF/config traffic. Verify that active-low outputs are physically held inactive during MCU reset and bootloader execution by appropriate external circuitry.
6. Test actual DOF/VPX Windows and VPX Standalone Linux integration, including bursts of LED-Wiz profile packets. Confirm sustained USB/UART reliability and no dropped or stuck output commands. Only then test one externally protected cabinet load with a physical cutoff; do not rely on firmware alone for safety.

## Known limitations / unverified areas

- Real AVR compile/link, bootloader flash/SRAM limits, USB enumeration, browser-on-hardware tests and all electrical tests remain unverified. The source is a development candidate, not production firmware. No actual MCU images have been generated.
- USB collection streaming and endpoint allocation require hardware validation, including OS descriptor caching; the original VID/PID and normal LED-Wiz commands are retained by design, not proven compatible by testing. Legacy upstream PC configuration tools are not supported for the new schema.
- The browser/backend tests use an in-memory HID fixture; the C core tests exercise portable configuration and calibration logic, not actual AVR peripheral registers or ISR timing. The UI was syntax/import checked but not exercised in a real browser with a controller.
- Device mask and ID persist on a different MCU from the pin/output config. There is no atomic transaction spanning both EEPROM chips. If interrupted, reload, resolve any mismatch and verify before enabling outputs.
- This implementation chose one LED-Wiz device (32 outputs), matching the upstream Mega hardware and V8 visible output table. It does not implement a second logical LED-Wiz device. The keyboard is six-key rollover and media supports one simultaneous usage; uncommon keyboard usages are shown by HID usage number rather than all V8 labels.
- The runtime uses simple MMA8451 scaling, not a tuned pinball nudge filter; deadzone applies to centered analog axes, and the plunger uses the endpoint range. Sensor calibration and mechanical tuning are bench tasks.
- The firmware handles time-limited output tests and link-loss shutdown, but normal DOF traffic can reassert a stopped output. It is not a safety-rated controller. Output polarity and timeout configuration require external fail-safe driver circuitry, especially during reset. The vendor report interface is trusted local configuration access, not an authenticated security boundary.

## GPIO allocation acceptance

- Verify default 36/32, input-only 68/0, input-only with I2C 66/0, and mixed 52/16. Test D22 and D53 as inputs, including Shift, live state and latches across all three monitoring banks. Confirm only A0–A15 offer analog modes.
- With a logic analyzer and output loads disconnected, verify GPIO DDR and pull-up behavior after power-up, commits, Stop All, heartbeat loss and direction changes. Send LED-Wiz state/profile commands to all 32 channels; reclaimed pins must not change direction or drive state. Confirm raw HID test requests to reclaimed pins are rejected. Check Timer0 disabled when no outputs are selected, and re-enabled safely with mixed mode.
- Check USB descriptor interface count and total length in both modes; confirm FAFA:0147 enumerates as input-only and is not detected by DOF as LED-Wiz. Confirm original FAFA:00F0–00FF behavior in mixed/output mode. Test re-enumeration with OS caching.
- Test old JSON and preserved EEPROM migration; ensure old 36 pin assignments and all 32 policies survive, with LED-Wiz enabled. Verify an interrupted first schema-2 save does not destroy old slots. Test both mixed-version MCU combinations are rejected by the configurator.

## LEDSpicer compatibility regression

With LED-Wiz enabled and ID 1, `sudo lsusb -v -d fafa:00f0` must show interface 0 with an unnumbered eight-byte Output report, interface 1 with the selected panel collections, and interface 2 with an unnumbered 12-byte Feature report. Run `sudo ledspicerd -l` with cabinet load power disconnected. Check initialization, then SBA/PBA on LEDs or a meter, all-off and PWM, using all 32 channels. Quit the tester before using the WebUI. Reconnect the WebUI and verify readback, input reports and ID/mask persistence. Repeat with LED-Wiz disabled (FAFA:0147, two interfaces; Feature report at 0), then re-enable it and power cycle. Check Windows DOF independently.

## V1.1 multi-board acceptance

Follow the physical verification checklist in `V1.1-MULTIBOARD.md` before
connecting high-current loads. The previous Linux fix remains the baseline.

## V1.4 nudge bench tests
Follow [V1.4-NUDGE.md](V1.4-NUDGE.md), including sensor voltage compatibility, all five physical models, calibration, missing sensor and I²C fault recovery, high-rate monitoring and UART/PWM timing. Verify `lsusb -v` reports iManufacturer 0 and unchanged product identity. Test old JSON and EEPROM migration from both schema-5 slot positions.

## V1.55 release gate
See V1.55-REBUILD.md. The full native read sweep must pass with LED-Wiz enabled, not just input-only. Repeat after power cycle, then test active PWM with dummy LEDs and host traffic. Do not connect cabinet loads until verified.
