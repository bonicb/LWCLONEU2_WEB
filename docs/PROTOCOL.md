# Rewrite protocol 1

USB: VID 0xFAFA, PID 0x00F0–0x00FF (LED-Wiz ID = PID low nibble + 1). Interface 0 is vendor usage page FF00, usage 1, unnumbered 12-byte feature report. Interface 1 provides selected HID collections; interface 2 retains upstream eight-byte LED-Wiz output reports. On USB enumeration, descriptor collections match the saved 16U2 mask. A mask of zero exposes no gamepad or keyboard collections; a dummy vendor collection remains for a valid descriptor.

UART: upstream 250 kbit/s, nine data bits, odd parity, one stop bit and original length-marked frame transport. A config request/reply has 12 data bytes and magic C9; ordinary LED-Wiz commands are eight bytes. Panel reports carry report IDs 1 (keyboard, eight bytes), 2 (consumer, three bytes), 3–6 (gamepads, twelve bytes). Heartbeat command 15 is one-way from the USB MCU every ~100 ms while configured; Mega stops requests on link loss after ~500 ms.

## Request and reply

All integers little-endian. Request `[C9, sequence, command, offset_lo, offset_hi, payload0…6]`; reply `[C9, sequence, command, status, data0…7]`. WebHID sends a feature report then polls for the matching sequence and command. Status FF = pending, 0 = success, 1 = invalid, 2 = invalid state, 3 = out of range, 4 = busy, 5 = CRC failure. No automatic retries of mutating operations.

| Command | Offset / payload | Reply data |
|---|---|---|
| 1 INFO | none | version, size u16, busy, EEPROM verify failure |
| 2 READ | byte offset | up to 8 config bytes |
| 3 BEGIN | none | start sequential staging |
| 4 WRITE | byte offset, up to 7 bytes | staging acknowledged |
| 5 COMMIT | CRC-16/CCITT-FALSE over all 720 bytes | asynchronous save started |
| 6 INPUTS | bank 0 or 1 | four current bytes, four latched bytes; clear those latches |
| 7 ADC | channel 0–15 | raw u16, signed position i8 |
| 8 OUTPUTS | none | effective nonzero-duty channel bitmap u32 |
| 9 TEST | channel 1–32; level u8, duration u16 ms | pulse accepted |
| 10 STOP | none | clear outputs and pending tests |
| 11 ID_GET | none | saved ID, enumerated ID (16U2) |
| 12 ID_SET | ID 1–16 | saved ID, enumerated ID (16U2) |
| 13 USB_STATE | none | enumerated mask, saved mask (16U2) |
| 14 MASK_SET | mask 0–31 | saved mask (16U2) |
| 15 HEARTBEAT | internal only | no reply |

## Configuration layout (720 bytes)

8-byte header: USB mask (bits 0–3 = gamepads 1–4; bit 4 = keyboard+consumer), shift pin (255 disabled), night pin (255 disabled), night toggle flag, tilt enable, tilt joystick (1–4), tilt X axis, tilt Y axis.

36 consecutive 18-byte pin records: mode (0 disabled, 1 digital, 2 centered, 3 plunger), device (0 disabled, 1 keyboard/consumer, 2–5 gamepads), axis (0–5, 255 unassigned), reverse, normal action type, normal action value u16, shifted action type, shifted action value u16, minimum u16, center u16, maximum u16, deadzone u16.

32 two-byte output records: flags (bit 0 PWM, bit 1 active high, bit 2 noisy), timeout seconds (0 unlimited). Output timeout is checked once per ~9.8 ms software-PWM cycle; the implementation rounds conservatively toward early cutoff. Output status is effective duty, not a measurement of physical load current.

Action types: 0 none; 1 HID keyboard usage; 2 modifier index 0–7; 3 consumer usage u16; 4 joystick button 1–32; 5 hat direction 0–3; 6 digital axis negative/positive pairs (0–11); 7 legacy chord (0 Alt+F4, 1 Shift+F7); 8 local output channel 1–32. Both MCU validation and browser validation reject conflicting analog axes, invalid ranges and I2C/dedicated-source conflicts.

Mega persistence: two EEPROM slots of 726 bytes each (magic u16, serial u16, CRC u16, config). The destination magic is invalidated before writing and restored last. The written slot is read and validated before applying; the previous valid slot remains available after interruption. The browser additionally reads all 720 active bytes and checks them exactly. USB mask and LED-Wiz ID live on the separate 16U2 EEPROM; a partially interrupted cross-MCU save may require reloading and saving again. JSON backups use new format `lwcloneu2-rewrite`, schema 1.
