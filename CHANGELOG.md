# Changelog

## 2.1.0 — configurator fixes (release candidate)

- Correct the ATmega2560 orientation and vertical 2×3 ICSP header; mark pin 1 and distinguish the two programming headers.
- Update digital timing and custom secondary media ID drafts immediately while typing.
- Enable Save & Verify for any valid connected configuration, including clean drafts; unchanged firmware settings use read-only verification and do not rewrite EEPROM.
- Disable Save & Verify for invalid drafts, duplicate visible LED-Wiz IDs, disconnected/busy controllers and board identity conflicts. Display the validation reason.
- Firmware, protocol and EEPROM layout unchanged from V2.0.0 / firmware 1.55.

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

See docs/HISTORY.md and historical guides for earlier versions.
