# Changelog

## 2.6.1 — fixed physical PWM slots

- Limit remapping to permutations of D22–D53. Translate logical commands, local actions, tests and readback outside the original PWM interrupt.
- Retain portable labels and shared staging buffer. Protocol 10 requires both MCU images; EEPROM schema 9 and JSON schema 8 remain, but out-of-range V2.6.0 mappings are rejected.

## 2.6.0 — configurable LED-Wiz GPIO and portable labels

- Map each of the 32 logical LED-Wiz channels to any available D2–D53 or A0–A15 GPIO, with original D22–D53 defaults, swaps, direction controls, conflict validation and reset-to-original.
- Persist mapping in protocol 9 / EEPROM schema 9 / JSON schema 8; migrate earlier verified slots and JSON backups with the legacy map. Flash both MCUs once.
- Use the actual active map in PWM and monitor paths, and the draft map in wiring and configuration previews. Native LED-Wiz packets, USB IDs and report layout unchanged.
- Keep Save & Verify available for valid label-only edits, even when duplicate LED-Wiz IDs prevent hardware writes; cross-controller JSON imports restore input/output labels by default without replacing destination hardware identity.
- Added remap, migration, cross-controller backup and label regressions. Bench and AVR target checks remain required.

## 2.5.7 — labelled board photographs

- Use the approved photos with matching thick red chip outlines and adjacent ATmega16U2 / CH340G labels embedded into the pixels.
- Keep both photos bundled locally, with attribution and no remote download dependency.
- Firmware and configurator unchanged.

## 2.5.6 — bundle both board photographs

- Include the original Arduino photo with the ATmega16U2 outlined in green directly in its pixels.
- Both annotated photos now ship in the source and Pages output; no remote image fetch or Pillow dependency during site builds.
- Firmware and configurator unchanged.

## 2.5.5 — board photo corrections

- Use the original supplied CH340 photograph, not a generated recreation; crop and draw the chip rectangle into the pixels.
- Fetch the exact Arduino photograph and draw a green rectangle into the image during Pages preparation; retain CC BY-SA attribution.
- Copy local site assets into the Pages build and remove CSS-positioned chip boxes. No firmware or configurator changes.

## 2.5.4 — site board-photo update

- Replace the incompatible-board example on the GitHub Pages site with the user-provided cropped board photo.
- Add highlighted boxes and labels around the USB interface chips on both example boards so the difference between ATmega16U2 and CH340-style boards is easier to see.
- No firmware or configurator behaviour changes.


## 2.5.3 — configurator layout

- Put global devices below the collapsible controller, and cabinet backups in the toolbar.
- Remove the Disable all inputs button and four-player template; use Blank (input-only) to clear assignments.
- Reorder tabs: Setup & wiring, Inputs, Output, Test & monitor, Diagnostics.
- Move reliability controls to Diagnostics and nudge settings/live graph to the bottom of Test & monitor. Collapse joystick and output test panels; closing the output test disarms it.
- Firmware and configuration format unchanged.

## 2.5.2 — release installation scripts and documentation

- Bundle guided Linux and Windows flashing helpers for USBasp and classic ArduinoISP. Back up flash, EEPROM, fuse and lock values before programming one MCU at a time.
- Include Linux udev installer and rule in firmware ZIP; add pinned release download commands and script instructions to Pages.
- Audit current documentation; retain historical validation records. Configurator 2.5.0 and firmware are unchanged.

## 2.5.1 — GitHub release-page and documentation refresh

- Improve the project landing page with richer feature descriptions, flashing options and board-selection guidance.
- Replace the hosted configurator requirement text with: "Chrome, Chromium or Brave; compatible Arduino Mega board required."
- Remove the earlier release-candidate safety aside from the landing page.
- Add detailed Linux and Windows USBasp instructions.
- Add instructions for using an Arduino Uno or Nano as an ISP programmer via ArduinoISP.
- Replace board illustrations with attributed real photographs from Wikimedia Commons.
- Make precompiled release HEX files the default for every flashing method; keep source builds optional. Correct ArduinoISP AVRDUDE protocol and firmware ZIP paths.
- Document nudge sensor support more clearly, including that only the MMA family has been physically tested.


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
