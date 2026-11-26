# Configurator guide

Open the local or hosted WebUI in Chrome, Chromium or Brave. Add a controller and select the desired board. Use distinct LED-Wiz IDs; board names are USB product strings (1–21 printable ASCII characters), applied after a full power cycle. Input and output labels are browser-local metadata included in backups. There is no separate joystick name.

## Setup & wiring
The interactive Mega map shows pin roles and saved digital input activity. Select a pin to open its configuration. Preview a template before staging it; templates preserve the destination LED-Wiz ID. The four-player template uses two boards with one joystick each. CSV and print exports describe the draft, not a dimensioned PCB or electrical circuit. Disconnect cabinet loads before changing GPIO direction.

## Inputs and calibration
Search/filter assignments, edit labels, copy pin settings and bulk-edit debounce. Dedicated shift/night sources and encoder pairs have restrictions. Press-to-identify detects saved digital inputs only, using browser-rate polling and recent-edge flags. Resolve invalid assignments before saving. For analog inputs, first save the assignment, then capture raw ADC values in increasing order: minimum and maximum for plunger, minimum/centre/maximum for centred axes. Apply the captured values, then Save & Verify. Use inversion for reversed travel. See [wiring](WIRING.md) and [nudge](NUDGE.md).

## Test & monitor
The monitor combines 80 joystick buttons, POV, six logical axis bars, digital inputs, raw analog readings, nudge and LED-Wiz status/test controls. Raw ADC is 0–1023; logical axes use ±1023 (plunger 0–1023), whereas USB HID axes are 16-bit. Monitor values are firmware logical state, not proof of host HID delivery. Keyboard/media assignments can be tested through physical input status; check the actual host using appropriate OS tools. Stop DOF/LEDSpicer and isolate load power before arming output tests. Use Stop All and disarm when finished. Fresh host commands can reassert outputs.

## Saving and backups
Save & Verify applies valid changed settings and reads them back; unchanged firmware settings are verified without rewriting EEPROM. Invalid settings, conflicts, disconnection and busy operations block saving. Undo/redo tracks up to 60 draft snapshots per board; saving or reloading clears history. Export individual and cabinet JSON backups; importing stages a draft and never silently writes hardware. Review each board and save individually. Older RGB-group and joystick-label metadata are ignored. USB changes may require a full power cycle and WebHID re-authorisation. See [troubleshooting](TROUBLESHOOTING.md) for interrupted saves.

## Simulator
Append `?sim=1` to the configurator URL for two virtual Mega boards. The same configuration client talks to an in-memory simulated transport. No real USB access, hardware profile storage or OS input injection occurs. Refresh resets virtual settings; export JSON if needed. The simulator does not establish electrical safety, actual timing or real USB compatibility.
