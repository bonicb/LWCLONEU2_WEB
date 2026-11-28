# Validation performed

- Host C configuration core compiled with `-std=c99 -Wall -Wextra -Werror` and passed assertions.
- Node.js test suite: 8/8 passed. Coverage: binary layout, CRC, JSON, validation, action catalogue, mock HID save/readback/mask/ID and live query, rejection and corrupted readback, preview-only defaults, and invalid pulse prevention.
- Independent JavaScript encoding and C decoding of the same non-default 720-byte fixture produced matching CRC-16 value **11920**. Default config CRC is 18759.
- Both actual AVR build commands were attempted. They failed before compilation because `avr-gcc` (and on the USB build, `avr-size`) is unavailable. No target compiler verification, firmware images or physical hardware testing were performed.

## LWCLONEU2_WEB configurator update

- Firmware files and wire protocol unchanged; no new HEX images required for existing compatible firmware.
- Existing schema-1 JSON file format remains unchanged for compatibility. The UI and downloaded backup filename use LWCLONEU2_WEB.
- Host C suite and Node.js suite (including backup naming compatibility) passed.
- Browser UI regression test supplied in `tests/webui_browser_test.py`. In this environment Chromium returned `ERR_BLOCKED_BY_ADMINISTRATOR` when navigating to the local test page, so browser layout and live-status behavior were not verified here. Run locally with Python Playwright and Chromium installed: `CHROMIUM_PATH=/usr/bin/chromium python tests/webui_browser_test.py`.
- No physical hardware testing performed for this UI update.

## Protocol 2 GPIO allocation update

- Host C tests pass, including configuration validation, direction eligibility, analog-only restrictions and schema-1 migration. Node.js: 15/15 pass (including three monitoring banks, input-only save/readback, mixed allocation, cleanup and USB MCU version mismatch). Independent C and JavaScript CRCs for the 1296-byte test fixture both equal 48419; defaults CRC 10341.
- Firmware compilation remains blocked by missing avr-gcc. Physical USB enumeration, GPIO transitions, PWM/ISR timing, DOF and EEPROM migration on real hardware remain unverified. No HEX images included.
- EEPROM layout calculated as 1452 legacy bytes + 2604 new bytes = 4056 bytes of 4096. Actual flash/SRAM and runtime performance require an AVR build and bench testing.

- Browser regression attempted; Chromium returned ERR_BLOCKED_BY_ADMINISTRATOR on the local test URL. Updated browser test is included, but not executed successfully here.

## Linux LED-Wiz interface compatibility fix (USB revision 3)

- Corrected the interface order and HID descriptor/control request routing. Enabled: LED-Wiz 0, panel 1, configurator 2. Disabled: configurator 0, panel 1. Existing report formats, endpoint addresses, EEPROM layout and UART protocol are unchanged.
- Host regression test covers all 64 mask values, descriptor block ordering and exact report routing, including invalid IDs/lengths. Existing portable C and 15 Node tests pass. This is not a USB hardware test.
- AVR compiler unavailable; package repository access failed. No HEX, target memory measurements, physical LEDSpicer, DOF or WebHID verification.
- USB revision increments from 2 to 3, changing the derived bcdDevice and serial string; OS/browser reauthorization and joystick remapping may be needed. The configuration wire protocol remains 2.
- Build locally and back up both config JSON and 16U2 EEPROM before flashing. USBasp chip erase can erase EEPROM and the bootloader depending on fuse settings and flashing procedure. Disconnect output load power. Only the 16U2 firmware changed.

## V1.1 multi-board source validation

- Baseline supplied by user: Linux-fix archive; LEDSpicer operational result
  from user handoff, not independently repeated with V1.1 firmware.
- Existing 15 and new 10 Node tests pass (25 total); portable C config and USB
  interface routing tests pass. No physical device is simulated in production.
- AVR build stopped at preflight: `Required tool missing: avr-gcc`. Flash/SRAM
  consumption, compilation and USB enumeration remain unverified for V1.1.
- Chromium/Playwright regression blocked by `net::ERR_BLOCKED_BY_ADMINISTRATOR`
  for localhost; rerun on a normal development machine.
- See V1.1-MULTIBOARD.md for new physical acceptance tests and limitations.

## V1.2 validation — 25 November 2026

Baseline: exact V1.1 source archive and matching Git bundle. Retained LED-Wiz interface routing and permanent factory identity. Config protocol 3, USB descriptor revision 5.

Executed `./tests/run.sh`: 32/32 JavaScript tests passed; portable C configuration/calibration, all 64 USB layouts, shared storage byte-write power-cut simulation, CRC/header corruption, generation wrap, rollback and migration placement passed. Actual Mega `runtime.c` and `led.c` compiled and executed on host using mocked AVR GPIO, timers, and EEPROM: version mismatch, link loss, arm, maintenance persistence, blank/corrupt storage, legacy V1/V2 migration, polarity/ownership, timeout, night mode, held-input rearm and rollback passed. No real timing or peripheral/electrical guarantees from simulation. Node syntax checks passed. `./build.sh` stops at `Required tool missing: avr-gcc`; package mirror DNS unavailable. No AVR HEX, flash/SRAM measurements or physical tests. Optional Playwright browser regression attempted with `/usr/bin/chromium`; local page blocked by administrator policy (`ERR_BLOCKED_BY_ADMINISTRATOR`). Actual watchdog, USB, GPIO transition timing and output hardware remain bench acceptance items. Linux LEDSpicer operation was verified by user on the earlier Linux-fix baseline, not independently reverified on V1.2.

## V1.3 source validation

V1.2 monitor hotfix integrated before changes. 40 Node tests passed, including packed timing/filter fields, legacy JSON migration, mismatched protocol rejection, monitor retry and existing multi-board/transaction tests. Portable C tests passed: cross-language CRC (57115 fixture), six packed axes across all signed levels and full 1024-count plunger range, all USB mask/layout predicates, EEPROM cut-at-each-byte model, V1.2 slot 0 and slot 1 migration, legacy migration, actual Mega runtime simulated register tests for digital transition ordering, debounce, retry, overflow recovery, analog filtering and raw ADC, plus previous GPIO/output safety tests. The simulated runtime is not a real AVR execution or physical latency test. `./build.sh` fails preflight because `avr-gcc` is unavailable. No HEX provided. Browser visual and physical hardware verification outstanding; see V1.3-INPUT.md.

Browser test: system Chromium rejected the local HTTP test page with ERR_BLOCKED_BY_ADMINISTRATOR. New debounce and smoothing UI checks are included for local execution.

## V1.3.1 source validation
45 Node tests and portable C tests pass, including previous regression coverage, single-joystick validation, button 80 in actual simulated runtime, 24-byte expansion, coherent three-bank logical snapshot, both V1.3 migration slot positions, USB-name slot CRC and interrupted publication model, name-only save without Mega writes and rejected name write retaining draft. USB MCU name handler and real USB descriptor enumeration require AVR/hardware testing; C name test covers shared name slot validation, not execution on physical EEPROM. AVR toolchain unavailable. No HEX files supplied.

Optional browser regression attempted with Chromium: local page blocked by policy (`ERR_BLOCKED_BY_ADMINISTRATOR`).

## V1.4 source validation
- `tests/run.sh`: 49 Node tests and all host C tests passed (five mocked sensor models, both addresses and four rates, manual/auto matching, signed conversion, data-ready failures, recovery, calibration/motion rejection, orientation/filter/gain/deadzone/drift, schema-5 migration from both slots including button 80, CRC/power-cut tests, output safety and all previous regressions). Cross-language nudge encoding tested.
- Hardware/AVR builds not verified: avr-gcc unavailable in this environment; run `./build.sh` locally. Browser regression attempted with Chromium; local HTTP navigation blocked by administrator policy. No hardware measurements or HEX supplied.
- Previous V1.3.1 locally reported USB memory: program 9670, SRAM 315, EEPROM 86 bytes. Incorrect generic avr-size check counted EEPROM as data, now replaced with AVR-format parsing. This is not a V1.4 memory result.
- Actual sensor-rate and GPIO/PWM timing, USB naming, LEDSpicer/DOF, controller reconnects and remaining compiler warnings require target verification.

## V1.55 validation
- Fresh V1.4 source + read hotfix; original output driver and UART files compared byte-for-byte.
- 57 JavaScript tests and all host C tests passed, including V1.4 migration from either slot, advanced input report path and full reads with simulated PWM interrupts. C/JS fixture CRC 26131.
- AVR build attempted: blocked by missing avr-gcc. No AVR memory or timing measurement, no HEX. Browser test attempted: Chromium rejected localhost with ERR_BLOCKED_BY_ADMINISTRATOR.
- Original V1.5 hardware timeout root cause remains unverified; regression test is not an electrical or interrupt-cycle timing test.

## V1.6 configurator

77 JavaScript tests and the complete portable C regression suite passed. V1.55 firmware sources unchanged (SHA-256 file comparison). Chromium localhost test blocked by administrator policy; hardware WebHID and visual validation outstanding. No new firmware compilation or flashing required.

### V1.6.1 — wiring diagram and calibration
79 JS tests and portable C regression suite passed. Physical Mega header order and saved/draft calibration availability tested. Firmware files unchanged from V1.6. Chromium browser test blocked by administrator policy; physical hardware and visual browser testing remain outstanding.

### V1.6.2 — simulator, calibration and pin roles

84 JS tests and portable C suite passed. Tested simulator protocol, independent boards, read-back, virtual reconnection and monitoring. Browser navigation blocked by policy; browser test included but not run through. Firmware unchanged. No AVR build or physical hardware test performed for this UI-only update.

## V2.0.0 release preparation

- Source baseline: exact V1.6.3 archive; 1,425 firmware files SHA-256 identical to V1.55. No firmware version/protocol change. 89/89 JavaScript tests and complete host C regression suite passed locally.
- AVR preflight blocked by missing avr-gcc; no locally built or supplied HEX files. Browser regression attempted with system Chromium and blocked at localhost by `ERR_BLOCKED_BY_ADMINISTRATOR`. CI jobs are configured to run both checks; they have not yet run on GitHub.
- Static Pages site generated locally. Workflow YAML parsed; release packaging and Git history import tested locally using a synthetic fixture, not actual compiled firmware. See RELEASE-CHECKLIST.md for pending physical tests, licence provenance and publication gates. V2.0 is a release candidate.

## V2.1.0 configurator fixes

- Source baseline: V2.0.0 Git bundle. 93 JavaScript tests and all portable C regression tests passed. Firmware unchanged.
- Main MCU and ICSP header orientation checked against Arduino Mega 2560 Rev3 datasheet section 3.2 and full pinout ICSP page. Original vector artwork retained; not a dimensioned PCB layout.
- Added clean read-only verification, turbo timing save, invalid timing and duplicate-ID regression tests. Browser regression now covers typing without blur and save/reload of turbo timing. Browser execution blocked at localhost by ERR_BLOCKED_BY_ADMINISTRATOR; physical testing remains outstanding.

## V2.4.0 unified controller monitor

- Based on V2.3.0 source; all 1,425 firmware files unchanged. No firmware rebuild or reflash is required for existing V1.55 boards.
- All 96 JavaScript tests and portable C regression tests passed, including protocol-scale meter endpoints and simulator diagonal hats.
- Browser regression expanded for the unified tab, full-scale plunger/ADC bars and output disarming when switching tabs. Local Chromium blocked localhost navigation (ERR_BLOCKED_BY_ADMINISTRATOR); visual and physical controller testing remain outstanding.
- The monitor reports firmware logical joystick and pin status, not OS-delivered keyboard/media reports or USB latency.

## V2.5.0 USB branding and name simplification

- Based on the exact V2.4.0 source ZIP. All 97 JavaScript tests and the portable C suite passed. Legacy metadata and cabinet backup compatibility covered.
- Only firmware/descriptors.c changed in the firmware tree: the manufacturer string and device descriptor index. Numeric VID/PID and serial/product name handling are unchanged. Protocol 8, EEPROM schema and HID layouts are retained.
- AVR build blocked by missing avr-gcc; no HEX supplied. Live browser and hardware verification outstanding.

## V2.5.0 publication cleanup

- The original V2.5.0 commit is `395b444`. Removed unused legacy applications, documentation and LUFA example/tooling trees; retained application code, build scripts, WebUI and regression tests are unchanged.
- 97 JavaScript tests and the portable C suite passed. Both MCU dry-run command sequences match the original. Static Pages generation passed.
- AVR build blocked by missing avr-gcc; actual HEX comparison remains a release gate. Browser run blocked by Chromium ERR_BLOCKED_BY_ADMINISTRATOR. No physical hardware testing performed. Historical version-specific guide filenames above refer to the pre-cleanup tree; current guides replace them.


## V2.5.2 installation and documentation refresh

- All 97 JavaScript tests and portable C regression tests passed; eight Linux installer mock tests passed (both programmer types, cancellation, wrong confirmation, missing HEX/backup, read and write failures). Mock programmer files are synthetic and never distributed as firmware.
- Windows installer mock suite is configured in CI and the draft release workflow; PowerShell is unavailable locally, so Windows tests have not yet run. No physical flashing or udev installation was attempted.
- Firmware and configurator code unchanged from V2.5.1 (configurator still 2.5.0). The release number is 2.5.2 for the new documentation and installer packaging.
- Static Pages generation and local release packaging checks performed with fixture files only. Actual AVR builds, live browser, release downloads and hardware tests remain pending.

## V2.5.3 configurator layout

- All 98 JavaScript tests and the portable C suite passed, including template validation, blank template, and static tab/control layout checks.
- Static Pages generation and HTML hierarchy checks passed. Browser regressions updated for the new navigation, collapse controls, monitor and output disarming; execution blocked at localhost navigation by Chromium ERR_BLOCKED_BY_ADMINISTRATOR.
- Firmware, installation tools and release workflows are unchanged from V2.5.2. No physical controller test or AVR compilation was performed.

## V2.5.6 bundled photographs

- The supplied 954 × 539 Arduino PNG matches the pinned original SHA-1. Both annotated photographs were visually inspected and are now tracked assets. Pages preparation succeeds without fetching images or importing Pillow.
- All 98 JavaScript tests and the portable C regression suite passed. Firmware and configurator unchanged. No AVR compilation, hardware or browser testing performed for this site-only change.

## V2.5.7 labelled board photographs

- Both bundled PNGs and the generated Pages copies match the approved labelled previews byte-for-byte. Native image dimensions remain 954 × 539 and 920 × 465. Photo captions and credits updated; no remote fetch or CSS positioning required.
- All 98 JavaScript tests and portable C regression tests passed. Static Pages generation and optional Arduino photo regeneration passed. Firmware, configurator, tests, and CI workflows unchanged. No AVR, browser, or physical hardware testing performed for this site-only update. EINSTRONIC redistribution permission remains unverified.
