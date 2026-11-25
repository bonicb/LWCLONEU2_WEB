# LWCLONEU2_WEB protocol 3 — V1.2

Both MCUs must run V1.2. USB descriptor revision 5. The 12-byte unnumbered WebHID Feature report and all native LED-Wiz and panel formats remain unchanged. Stable V1.1 board serials are retained. VID FAFA; LED-Wiz PID 00F0–00FF; input-only PID 0147. When LED-Wiz is enabled: interface 0 LED-Wiz, interface 1 panel, interface 2 configurator. When disabled: interface 0 configurator, interface 1 panel. This preserves the tested Linux interface ordering.

UART: upstream 250 kbit/s, nine data bits, odd parity, one stop bit, length-marked frames. Config request/reply has 12 bytes and magic C9; LED-Wiz commands eight bytes; panel reports IDs 1 (8 bytes), 2 (3 bytes), 3–6 (12 bytes). A new bidirectional heartbeat replaces command 15. An old peer never qualifies for output operation.

## Feature requests

Little endian. Request `[C9, seq, cmd, offset_lo, offset_hi, payload0…6]`; reply `[C9, seq, cmd, status, data0…7]`. Status FF pending, 0 OK, 1 invalid, 2 invalid state, 3 range, 4 busy, 5 CRC. No automatic mutating retries. Commands 12, 14, 15 retired (independent writes unsafe); native legacy SETID signature ignored. Set ID using full save.

| Command | Offset / payload | Reply data |
|---|---|---|
| 1 INFO | none | protocol 3, size u16, busy, failure, generation u16, storage kind (0 defaults,1 legacy,2 GPIO,3 V1.2) |
| 2 READ | byte offset | up to 8 active configuration bytes |
| 3 BEGIN | LED-Wiz ID 1–16 | start sequential staging; stop outputs |
| 4 WRITE | byte offset, up to 7 bytes | staging acknowledged |
| 5 COMMIT | CRC-16/CCITT-FALSE over all 1296 config bytes | asynchronous commit started or identical config no-op |
| 6 INPUTS | bank 0–2 | four current and four latched bytes |
| 7 ADC | channel 0–15 | raw u16, signed position i8 |
| 8 OUTPUTS | none | effective nonzero duty bitmap u32 |
| 9 TEST | channel 1–32; level u8, duration u16 ms | pulse accepted only with fresh arm and safe state |
| 10 STOP | none | stop all outputs, disarm |
| 11 ID_GET | none | saved ID, enumerated ID |
| 13 USB_STATE | none | enumerated mask, saved mask, protocol 3, identity capability 1, kind, peer flags (bit0 configured handshake, bit1 matching descriptors), generation u16 |
| 16 IDENTITY | offset 0,8,16 | ASCII serial chunk, padded |
| 17 PROVISION | 7 random payload bytes | one-time fallback provision when factory ID unavailable |
| 18 IDENTIFY | none | USB RX indicator flashes for 2 seconds |
| 19 LINK | internal only | see below |
| 20 DIAG | 0 Mega, 1 USB | see below |
| 21 ARM | 1 arm, 0 disarm/stop | single-use arm, expires in 2 seconds |
| 22 MAINT | 1 inhibit, 0 resume | persistent maintenance state |
| 23 ROLLBACK | none | commit prior valid V1.2 slot as new generation |

**Internal LINK:** USB sends `[C9,seq,19,3,enumerated_mask,enumerated_id,host_configured,0xA5,2,0,0,0]` every ~100 ms, including unconfigured state. Mega replies `[C9,seq,19,3,active_mask,active_id,gen_lo,gen_hi,flags,reset_cause,2,0x5A]`; flags: bit0 commit busy, bit1 maintenance, bit2 matching mask and ID, bit3 host configured. The USB MCU accepts only its latest matching sequence and validates the release and marker. The Mega gates every output source on compatible link, configured host, matching descriptors, no maintenance/commit/staging, and a short reconnect settling period. After >500 ms without valid handshake, Mega stops outputs and clears pending staging/arm. USB sends neutral reports when link becomes invalid or host resets/suspends. Exact physical timing requires bench verification. Hardware watchdogs nominal 2 s.

**DIAG:** Mega bytes: release minor 2, reset flags, UART errors, drops, link-loss count, flags (bit0 link, bit1 matched, bit2 maintenance, bit3 armed, bit4 outputs permitted), storage kind, stored ID. USB bytes: release minor 2, reset flags, UART errors, drops, peer flags, peer alive, enumerated ID, saved ID. Counters saturate at 255, clear on MCU reset. Reset cause may have been altered by bootloader. USB-state generation reflects last acknowledged Mega generation.

## Configuration layout (1296 bytes)

8-byte header: USB mask (bits 0–3 = gamepads 1–4; bit 4 = keyboard+consumer; bit 5 = LED-Wiz enabled), shift pin (255 disabled), night pin (255 disabled), night toggle flag, tilt enable, tilt joystick (1–4), tilt X axis, tilt Y axis.

68 consecutive 18-byte pin records: mode (0 disabled, 1 digital, 2 centered, 3 plunger), device (0 disabled, 1 keyboard/consumer, 2–5 gamepads), axis (0–5, 255 unassigned), reverse, normal action type, normal action value u16, shifted action type, shifted action value u16, minimum u16, center u16, maximum u16, deadzone u16.

32 two-byte output records: flags (bit 0 PWM, bit 1 active high, bit 2 noisy, bit 3 input direction (1 input, 0 output when LED-Wiz enabled)), timeout seconds (0 unlimited). Output timeout is checked once per ~9.8 ms software-PWM cycle; the implementation rounds conservatively toward early cutoff. Output status is effective duty, not a measurement of physical load current.

Action types: 0 none; 1 HID keyboard usage; 2 modifier index 0–7; 3 consumer usage u16; 4 joystick button 1–32; 5 hat direction 0–3; 6 digital axis negative/positive pairs (0–11); 7 legacy chord (0 Alt+F4, 1 Shift+F7); 8 local output channel 1–32. Both MCU validation and browser validation reject conflicting analog axes, invalid ranges and I2C/dedicated-source conflicts.

## Persistence and recovery

Mega is authoritative for GPIO settings, USB mask and LED-Wiz ID. Each slot is 1304 bytes: magic u16 B9C4, CRC u16, generation u16, schema u8 (3), LED-Wiz ID u8, configuration 1296 bytes. CRC covers generation, schema, ID and configuration. Slots start at 0 and 2754. Legacy protocol-1 slots are 0/726; protocol-2 slots 1452/2754. On migration choose the non-overlapping first target, invalidate magic, write body, publish magic last, verify readback, then write migration marker A6 at 4095. Legacy configuration is loaded in RAM until first explicit successful save. On later corrupt slots with marker present, do not resurrect obsolete legacy data: use input-only safe defaults. Previous V1.2 slot remains valid; rollback requires two valid V1.2 saves. Generation wraps using signed difference. Unchanged valid config avoids writing. Abandoned staging times out after 3 s without a chunk, or immediately on USB host loss/link timeout; an already-started verified EEPROM transaction finishes independently of WebHID.

Two maintenance bytes at 4093–4094: FF/FF (never set) or 5A/A5 = resumed; A5/5A = inhibited; all other patterns fail closed. Explicit disable/resume writes and verifies both bytes. Maintenance is not a safety-rated physical isolation and can be erased by ISP. EEPROM total allocated 2608 + 3 = 2611; unallocated 1485 bytes, largest contiguous gap 1450. Some of those bytes still contain old data; do not repurpose before successful migration. Old JSON backup schema 1 and 2 remain supported.

USB MCU retains its original EEPROM descriptor cache and V1.1 identity. It repairs saved mask and ID from each authoritative Mega heartbeat. It never independently accepts the old split writes. An interrupted cache update is repaired after next compatible handshake; mismatched enumerated settings inhibit output until full power cycle. Save verification requires exact configuration readback and the USB cache generation, mask and ID to match. The two EEPROM chips are not physically atomic; reconciliation plus inhibition is the recovery mechanism. Back up JSON and EEPROM before ISP; flashing may erase them. Do not downgrade onto the same EEPROM without restoring a matching backup.

Pin indices 0–19: D2–D21; 20–35: A0–A15 (only analog-capable pins); 36–67: D22–D53. The additional input records are appended, preserving all previous indices. Input bank 0 carries indices 0–31; bank 1 carries 32–63; bank 2 carries 64–67 in its first byte, with unused bits zero.

Global LED-Wiz disable overrides all 32 direction flags, prevents local output actions/night source, and releases all output pins. When enabled, each input-direction flag reserves that physical pin from the LED-Wiz driver. Conflicting assignments are invalid in both validators. Timer0 PWM interrupts are disabled when no output pins are owned.

