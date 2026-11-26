# Changelog

## 2.5.0 — USB branding and name simplification (release candidate)

- Remove browser-only joystick labels; old backups remain importable and legacy labels are ignored.
- Report USB manufacturer string `LWCLONE_WEB`; numeric VID/PID, serial, configurable product name, reports and protocol are unchanged.
- Rebuild/reflash the ATmega16U2 to apply the manufacturer string. ATmega2560 firmware is unchanged. Back up settings and USB name before flashing.
- Publication cleanup: remove obsolete Windows utilities, schematics, unused LUFA projects and historical guides; consolidate current documentation. No additional firmware or configurator changes.

## 2.4.0 — unified controller monitor (release candidate)

- Replace the Joystick tab with Test & monitor: live buttons, POV, logical axes, saved digital/analog inputs, nudge and armed LED-Wiz testing.
- Correct axis scaling to protocol 8 logical ±1023; plunger axes use 0–1023 across the whole bar. Raw ADC remains 0–1023.
- Preserve configuration controls and existing output arming; no MCU changes.

## 2.3.0 — live analog and joystick monitor improvements (release candidate)

- Add a live hat-position graphic to the Joystick status tab.
- Add live axis bars for all six joystick axes with signed numeric values.
- Add live analog bar meters to analog input tiles while retaining raw ADC readings.
- Keep analog monitor support working in both normal hardware mode and simulator mode.
- Firmware, protocol and EEPROM layout unchanged from V2.0.0 / firmware 1.55.

## 2.1.0 — configurator fixes

- Correct Mega 2560 / ICSP orientation, update digital timing immediately, and enable read-only verification of unchanged valid drafts.

## 2.0.0 — public release candidate

- GitHub repository, CI, Pages landing page, tagged draft release packaging and installation/recovery documentation.
- Consolidated V1.6.3 configurator; no firmware change from V1.55. Protocol 8, EEPROM schema 8 and USB descriptor revision 8 retained.
- Stable release is gated on real AVR builds, browser regression and hardware acceptance. Intermittent Command 4 timeout cause remains unresolved; one guarded staging restart is retained.

## 1.6.3
- Bounded staging restart after lost Command 4 acknowledgement; no blind commit retry.

## 1.6.2 / 1.6.1 / 1.6
- Two-board simulator, two-point plunger calibration, physical Mega map and role colours, setup/wiring first, fixed dark theme.
- Input/output labels, search, templates, wiring exports, undo/redo and guided calibration. Removed RGB grouping.

## 1.55
- Clean rebuild from 1.4, advanced digital behaviours and encoders; original UART and LED-Wiz output driver retained. WebUI B_DOUBLE and reconnect fixes.

See docs/HISTORY.md and Git history for earlier versions.
