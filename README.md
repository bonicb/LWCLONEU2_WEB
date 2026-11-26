# LWCLONEU2_WEB — V1.6.3 configurator / V1.55 firmware

**Development source candidate — not a tested firmware release. Do not connect solenoids, motors, relays, or other cabinet loads until both images build and the bench acceptance tests pass.**

This local fork starts from the supplied `lwcloneu2-master(1).zip`, an upstream source snapshot of https://github.com/kakou-fr/lwcloneu2. The V8 HTML, CSS and browser presentation code are retained/adapted as the functional contract. The configuration codec, browser WebHID transport, session logic, action catalogue, MCU runtime and persistence code were independently implemented. No V8 firmware or configurator backend was copied. The LUFA 130901 third-party dependency is vendored from the V8 archive because the upstream ZIP has an empty submodule directory. Its license is retained; its exact equivalence to the upstream submodule commit has not been independently verified.

## Web configurator

The toolbar includes Save Config and Load Config for JSON files, and Save & Verify to apply settings to the controller. Older `lwcloneu2-rewrite` schema-1 configuration files are accepted. The live input grid displays raw ADC counts for analog assignments. V1.6 uses unchanged V1.55 protocol-8 firmware. Existing V1.55 boards need no firmware update. Older supported backups can be migrated; new exports remain schema 7. Review disabled Joystick 2–4 assignments before saving.

## V1.6.3 — staging recovery

A lost configuration block acknowledgement can trigger one fresh staging transaction, after checking MCU handshake and active generation. Individual writes and EEPROM commits are never replayed. Persistent failures report the byte offset and preserve the draft. See Reliability & diagnostics for staging restart counters. Firmware remains V1.55.

## V1.6.2 — simulator and calibration

Run `./configurator/launch-webui.sh`, then open `http://localhost:8765/?sim=1` for two independent virtual Mega controllers. Normal `http://localhost:8765/` uses real WebHID. Simulator mode uses the same protocol client but an in-memory virtual device implementation; no real WebHID calls, OS joystick injection, or hardware profile storage. Refresh resets the simulation. Export JSON to retain a demo configuration. The simulator is a UI demonstration, not a timing-accurate firmware or electrical emulator.

Plungers have two-point calibration with an internal midpoint and zero deadzone. Centred axes retain three-point calibration. Setup & wiring is first and has a role-specific palette. The theme selector has been removed; dark styling is fixed. See [V1.6.2 guide](docs/V1.6.2-SIMULATOR.md).

## V1.6 — WebUI setup tools

See [V1.6 configurator guide](docs/V1.6-CONFIGURATOR.md). Includes the V1.55 hotfixes, input labels, pin map, calibration wizard, templates, wiring CSV/print, undo/redo, fixed dark theme and read-only link diagnostics. RGB grouping has been removed. No firmware changes.

## V1.55 — clean V1.4 rebuild

Built from V1.4 plus its read hotfix. Adds digital input behaviours, rotary encoders, output labels, RGB grouping metadata and sequential single-channel testing. V1.4 LED-Wiz driver and UART (250 kbit/s) are unchanged; no V1.5 protection extensions or multi-board night mode. See [V1.55 guide](docs/V1.55-REBUILD.md). Both MCUs must be flashed. Use a known-good V1.4 JSON backup or fresh defaults, not V1.5 EEPROM contents.

## V1.4 — accelerometers and nudge

Modular MMA8451/2/3, LIS3DH and ADXL345 I²C drivers, automatic/manual detection, nominal 50–400 Hz ODR, orientation, gain, deadzone, zero calibration, smoothing, drift compensation and a dedicated live Nudge tab. See [V1.4 guide](docs/V1.4-NUDGE.md) for voltage/wiring and hardware testing. Manufacturer index removed; AVR memory budget now excludes EEPROM. Source and simulated tests passed; AVR builds and real sensor timing not yet verified.

## V1.3.1 — single joystick and USB name

One optional HID joystick per board, with 80 buttons, six signed 16-bit axes and one hat. All 68 GPIOs can be assigned to buttons when LED-Wiz and I²C are disabled. A separate Joystick tab shows the Mega logical state independently of the browser Gamepad API. Board names (1–21 printable ASCII characters) are verified in USB MCU EEPROM and advertised as the USB product string after full power cycle; default `lwclone_web`. Joystick label remains browser-local and is saved via Save & Verify. USB serial and LED-Wiz IDs are independent of names. See [V1.3.1 guide](docs/V1.3.1-JOYSTICK.md).

## V1.3 — input performance and analog precision

- Change-driven HID reports with enabled-device scheduling, acknowledged UART delivery, a bounded digital-transition FIFO and periodic full-state refresh.
- Per-pin press/release debounce, 1–16 nominal milliseconds (default 5/5).
- 16-bit USB joystick axes, preserving ADC precision; active-channel ADC scanning and selectable smoothing. Raw ADC live monitor remains 0–1023.
- USB panel polling interval 1 ms (requested), endpoint 32 bytes. Actual latency and SRAM headroom require hardware verification; joystick mappings may need refreshing.
- V1.2 monitor retry hotfix included. NKRO and accelerometer changes remain deferred.

Read [V1.3 input guide and acceptance tests](docs/V1.3-INPUT.md) before flashing.

## V1.2 — reliability and output safety

Both MCU watchdogs, versioned bidirectional handshake, authoritative Mega EEPROM
with recoverable USB descriptor cache, generation-based readback, rollback,
UART diagnostics, persistent maintenance inhibit and firmware-side output-test
arming. Blank/corrupt configuration defaults to input-only. See
[V1.2 guide and bench checklist](docs/V1.2-RELIABILITY.md) before flashing.

## V1.1 — multi-board support (retained)

Add and switch authorised controllers, assign local friendly names, identify the
physical board by its USB RX indicator, and export board or cabinet backups.
Permanent USB factory serials are independent of LED-Wiz ID and USB masks. A
fallback is explicitly provisioned if the signature is blank. Distinct LED-Wiz
IDs are still required for multi-board DOF use. See [V1.1 guide](docs/V1.1-MULTIBOARD.md)
for setup, limitations, host mapping and physical validation.

Linux permissions: `sudo ./tools/linux/install-udev.sh` then unplug/replug.

## GPIO allocation

- In Global devices & bus, uncheck LED-Wiz for input-only mode: 68 GPIO inputs (66 with MMA8451 enabled). D0/D1 are always reserved for the MCU UART.
- With LED-Wiz enabled, expand GPIO direction (D22–D53) to select each pin as Input or Output. Input assignments and local output actions that conflict with a direction change are cleared; confirm before saving. The global setting remembers individual direction selections for re-enable. Disabled inputs are high-impedance; assigned digital inputs use internal pull-ups. Only A0–A15 support analog axes.
- GPIO directions change when Save & Verify completes. USB descriptor changes require a full controller power cycle, then explicit browser reconnect. The input-only device uses VID/PID FAFA:0147, outside the LED-Wiz PID range. Mixed mode retains original LED-Wiz channel numbers; reclaimed pins ignore normal commands and tests.
- Disconnect cabinet power and wiring from reassigned pins before saving, flashing or changing direction. Export the old configuration first; ISP chip erase can erase EEPROM. If the previous EEPROM is preserved, the firmware can migrate its valid configuration in RAM, retaining the previous slots until the new configuration is saved. If erased, import the old JSON backup and verify it with the hardware disconnected.

## Repository layout

- `firmware/main_usb.c`, `descriptors.c`: ATmega16U2 USB interface, selectable gamepad/keyboard/consumer collections, LED-Wiz PID, vendor feature reports and UART bridge.
- `firmware/main_led.c`, `runtime.c`, `runtime_core.c`, `runtime.h`: ATmega2560 runtime, up to 68 inputs, ADC, calibration, shift, MMA8451, night mode, and dual-slot EEPROM configuration.
- `firmware/led.c`: upstream LED-Wiz bank and profile handling with runtime output policies, local assignments, test pulse timer and stop handling.
- `configurator/`: existing V8-style interface with new backend modules; no server-side dependency or simulated hardware in production.
- `tests/`: host C and Node.js tests. Simulated HID is confined to tests.
- `docs/PROTOCOL.md`: new wire format and configuration layout.
- `docs/BENCH-TEST.md`: validation checklist and known limitations.

## Build and local configurator

Install AVR GCC, AVR binutils, avr-libc, GNU make, a host C compiler, Node.js and Python 3 using your OS package manager. For Arch-family systems (including CachyOS), the AVR packages are typically `avr-gcc`, `avr-binutils`, `avr-libc`.

```sh
./tests/run.sh
./build.sh
```

The build script places newly compiled images in `build/` and checks conservative flash/SRAM budgets. The archive contains **no new HEX images**. Neither AVR compiler nor avr-size was installed in the environment where this source was authored. Both build attempts failed before compilation (error 127); see `docs/VALIDATION.md`. Compile on your own machine before considering a flash.

```sh
./configurator/launch-webui.sh
```

Open `http://localhost:8765` in Chromium, Chrome or Brave with WebHID enabled. On Windows run `configurator/launch-webui.bat` instead. The local HTTP server serves static files only, bound to loopback. Select the vendor feature interface of the controller, not the keyboard or LED-Wiz output-only interface. On Linux, access to the relevant `/dev/hidraw*` device may require a narrowly scoped udev rule for VID `fafa`; do not make all HID devices world-writable.

Both MCU images must be from this rewrite. Its protocol and backup schema are new and incompatible with V8. Blank or unrecoverable EEPROM defaults to input-only, no assigned inputs, USB mask 17, no night/shift source and disabled tilt. The LED-Wiz ID defaults to the USB MCU’s existing ID (4 on a fresh 16U2). The Mega owns mask and ID; the USB MCU cache reconciles automatically. USB mask or ID changes require a full power cycle before output commands can be accepted.

## Hardware mapping and design decisions

D2–D21 and A0–A15 are the 36 input positions. D0/D1 remain reserved for the inter-MCU UART. D20/D21 become the I2C bus when MMA8451 mode is enabled. D22–D53 are LED-Wiz channels 1–32 in ascending order when assigned as outputs; otherwise they are digital inputs. Global LED-Wiz disable releases all 32 pins and hides the LED-Wiz USB interface after a full power cycle. Digital inputs use active-low pull-ups and approximately 5 ms debounce. The keyboard report supports six simultaneous ordinary keys plus modifiers, and the consumer report carries one active 16-bit usage at a time. The optional gamepad exposes six signed 16-bit USB axes, 80 buttons and a hat. Centered axes scale to -32767…32767; plunger axes scale to 0…32767. Digital axis assignments take priority over ordinary ADC mappings; nudge takes priority over digital axes. Opposite digital directions cancel. MMA8451 uses address 0x1c, ±2g and a bounded I2C implementation, without a V8-specific calibration algorithm. A missing or disconnected sensor produces neutral nudge reports. Local LED-Wiz actions are level-driven, not toggle actions. Test pulses use the saved policy, last at most roughly one second and are not persisted. Stop All clears current requests; a future host LED-Wiz command can start new output activity. Stop All is not an emergency-stop interlock. Use external driver protection and a physical cutoff for cabinet power.

Existing upstream `win32/` tooling is retained for historical reference, not updated for this new configurator protocol. The original upstream HEX files have been deliberately excluded to prevent accidental use as the rewrite firmware.

## Provenance and publishing

This is a local Git derivative, not a GitHub-hosted fork. A companion Git bundle preserves the local upstream snapshot and rewrite commit. It can be cloned and pushed to a GitHub fork you create under your account. Original upstream commit ancestry cannot be reconstructed from a ZIP, so use the actual upstream history for a public PR if required. Retain upstream copyright notices and GPL license; LUFA has its own license.
