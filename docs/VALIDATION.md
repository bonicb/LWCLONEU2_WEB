# Validation performed

- Host C configuration core compiled with `-std=c99 -Wall -Wextra -Werror` and passed assertions.
- Node.js test suite: 8/8 passed. Coverage: binary layout, CRC, JSON, validation, action catalogue, mock HID save/readback/mask/ID and live query, rejection and corrupted readback, preview-only defaults, and invalid pulse prevention.
- Independent JavaScript encoding and C decoding of the same non-default 720-byte fixture produced matching CRC-16 value **11920**. Default config CRC is 18759.
- Both actual AVR build commands were attempted. They failed before compilation because `avr-gcc` (and on the USB build, `avr-size`) is unavailable. No target compiler verification, firmware images or physical hardware testing were performed.
