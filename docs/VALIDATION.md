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
