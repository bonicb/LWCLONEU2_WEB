# Rewrite protocol 2

USB: VID 0xFAFA, PID 0x00F0–0x00FF (LED-Wiz ID = PID low nibble + 1). When LED-Wiz is disabled, PID 0x0147 (same VID) is used and only interfaces 0 and 1 are exposed. With LED-Wiz enabled, interface 0 exposes the upstream eight-byte LED-Wiz Output report, interface 1 provides selected HID collections, and interface 2 is the configurator (vendor usage page FF00, usage 1, unnumbered 12-byte Feature report). With LED-Wiz disabled, the configurator is interface 0 and the panel remains interface 1. On USB enumeration, descriptor collections match the saved 16U2 mask. A panel mask of zero exposes no gamepad or keyboard collections; a dummy vendor collection remains for a valid descriptor.

UART: upstream 250 kbit/s, nine data bits, odd parity, one stop bit and original length-marked frame transport. A config request/reply has 12 data bytes and magic C9; ordinary LED-Wiz commands are eight bytes. Panel reports carry report IDs 1 (keyboard, eight bytes), 2 (consumer, three bytes), 3–6 (gamepads, twelve bytes). Heartbeat command 15 is one-way from the USB MCU every ~100 ms while configured; Mega stops requests on link loss after ~500 ms.

## Request and reply

All integers little-endian. Request `[C9, sequence, command, offset_lo, offset_hi, payload0…6]`; reply `[C9, sequence, command, status, data0…7]`. WebHID sends a feature report then polls for the matching sequence and command. Status FF = pending, 0 = success, 1 = invalid, 2 = invalid state, 3 = out of range, 4 = busy, 5 = CRC failure. No automatic retries of mutating operations.

| Command | Offset / payload | Reply data |
|---|---|---|
| 1 INFO | none | version, size u16, busy, EEPROM verify failure |
| 2 READ | byte offset | up to 8 config bytes |
| 3 BEGIN | none | start sequential staging |
| 4 WRITE | byte offset, up to 7 bytes | staging acknowledged |
| 5 COMMIT | CRC-16/CCITT-FALSE over all 1296 bytes | asynchronous save started |
| 6 INPUTS | bank 0, 1 or 2 | four current bytes, four latched bytes; clear those latches |
| 7 ADC | channel 0–15 | raw u16, signed position i8 |
| 8 OUTPUTS | none | effective nonzero-duty channel bitmap u32 |
| 9 TEST | channel 1–32; level u8, duration u16 ms | pulse accepted |
| 10 STOP | none | clear outputs and pending tests |
| 11 ID_GET | none | saved ID, enumerated ID (16U2) |
| 12 ID_SET | ID 1–16 | saved ID, enumerated ID (16U2) |
| 13 USB_STATE | none | enumerated mask, saved mask, protocol version 2 (16U2) |
| 14 MASK_SET | mask 0–63 | saved mask (16U2) |
| 15 HEARTBEAT | internal only | no reply |

## Configuration layout (1296 bytes)

8-byte header: USB mask (bits 0–3 = gamepads 1–4; bit 4 = keyboard+consumer; bit 5 = LED-Wiz enabled), shift pin (255 disabled), night pin (255 disabled), night toggle flag, tilt enable, tilt joystick (1–4), tilt X axis, tilt Y axis.

68 consecutive 18-byte pin records: mode (0 disabled, 1 digital, 2 centered, 3 plunger), device (0 disabled, 1 keyboard/consumer, 2–5 gamepads), axis (0–5, 255 unassigned), reverse, normal action type, normal action value u16, shifted action type, shifted action value u16, minimum u16, center u16, maximum u16, deadzone u16.

32 two-byte output records: flags (bit 0 PWM, bit 1 active high, bit 2 noisy, bit 3 input direction (1 input, 0 output when LED-Wiz enabled)), timeout seconds (0 unlimited). Output timeout is checked once per ~9.8 ms software-PWM cycle; the implementation rounds conservatively toward early cutoff. Output status is effective duty, not a measurement of physical load current.

Action types: 0 none; 1 HID keyboard usage; 2 modifier index 0–7; 3 consumer usage u16; 4 joystick button 1–32; 5 hat direction 0–3; 6 digital axis negative/positive pairs (0–11); 7 legacy chord (0 Alt+F4, 1 Shift+F7); 8 local output channel 1–32. Both MCU validation and browser validation reject conflicting analog axes, invalid ranges and I2C/dedicated-source conflicts.

Mega persistence: two EEPROM slots of 1302 bytes each, at offsets 1452 and 2754 (magic u16, serial u16, CRC u16, config). The destination magic is invalidated before writing and restored last. The written slot is read and validated before applying; the previous valid slot remains available after interruption. The browser additionally reads all 1296 active bytes and checks them exactly. USB mask and LED-Wiz ID live on the separate 16U2 EEPROM; a partially interrupted cross-MCU save may require reloading and saving again. JSON backups use format `LWCLONEU2_WEB`, schema 2; schema 1 is imported by appending 32 disabled pin records and setting LED-Wiz enabled. The older EEPROM slots at offsets 0 and 726 are preserved and checked only when no valid new slot exists. Migration requires the old EEPROM to survive flashing.

Pin indices 0–19: D2–D21; 20–35: A0–A15 (only analog-capable pins); 36–67: D22–D53. The additional input records are appended, preserving all previous indices. Input bank 0 carries indices 0–31; bank 1 carries 32–63; bank 2 carries 64–67 in its first byte, with unused bits zero.

Global LED-Wiz disable overrides all 32 direction flags, prevents local output actions/night source, and releases all output pins. When enabled, each input-direction flag reserves that physical pin from the LED-Wiz driver. Conflicting assignments are invalid in both validators. Timer0 PWM interrupts are disabled when no output pins are owned.

Both MCU protocol versions must be 2. USB descriptor changes become active at the next full controller reset/power cycle; the Mega applies GPIO allocation immediately after verified commit. The two EEPROM commits remain separate, so a failed or interrupted save must be recovered with a reload and save before reconnecting loads.

## V1.1 additive USB MCU commands (USB descriptor revision 4)

Configuration wire version remains 2; original feature report and Linux-native
LED-Wiz interface layout remain unchanged. New operations are handled locally
by the ATmega16U2 and never forwarded to the Mega. The old Mega can stay installed.

- `13 USB_STATE`: existing data[0..2] unchanged. data[3]=1 announces V1.1
  identity capability; data[4] identity kind (0 unavailable, 1 factory, 2 fallback).
- `16 IDENTITY`: offset 0, 8 or 16; returns 8 ASCII bytes of the 20-character
  USB serial; final chunk zero-padded; unavailable identity returns zeroes.
- `17 PROVISION`: offset zero, 7 random payload bytes. Accepted only when no
  factory/fallback identity exists and no fallback already committed. EEPROM
  verified, commit marker written last. Power cycle before identity changes.
- `18 IDENTIFY`: starts a bounded two-second flash on the USB MCU RX LED PD4,
  no GPIO/LED-Wiz output changes. No payload.

V1.1 configurator requires capability 1. Earlier protocol-2 USB firmware can
use its matching older configurator. Existing report IDs and data layout remain
unchanged; factory serial is independent of configuration and firmware revision.
