#!/bin/sh
# One MCU at a time; no fuse/lock writes, signature overrides or skipped verification.
set -eu
cd "$(dirname "$0")/../.."
usage(){ echo 'Usage: flash-usbasp.sh m2560|m16u2 [usbasp|arduinoisp [serial-port]]' >&2; exit 2; }
case "${1:-}" in m2560|m16u2) mcu=$1;; *) usage;; esac
case "${2:-usbasp}" in
 usbasp) [ "$#" -le 2 ] || usage; set -- -c usbasp -B 10;;
 arduinoisp) [ "$#" -eq 3 ] && [ -n "$3" ] || usage; set -- -c stk500v1 -P "$3" -b 19200;;
 *) usage;;
esac
hex="build/arduino_mega2560__$mcu.hex"
[ -s "$hex" ] || { echo "Missing $hex; extract the matching release firmware ZIP first." >&2; exit 1; }
command -v avrdude >/dev/null || { echo 'Install avrdude first.' >&2; exit 1; }
echo "Selected $mcu. Disconnect load power and external wiring; use the matching ICSP header and one board power source. ISP may erase bootloader and EEPROM."
printf 'Type %s to confirm correct header and safe bench setup: ' "$mcu"
read -r answer; [ "$answer" = "$mcu" ] || exit 1
umask 077
mkdir -p board-backups
backup=$(mktemp -d "board-backups/$mcu-XXXXXXXX")
avrdude "$@" -p "$mcu" -U "flash:r:$backup/flash.hex:i" -U "eeprom:r:$backup/eeprom.hex:i" -U "lfuse:r:$backup/lfuse.txt:h" -U "hfuse:r:$backup/hfuse.txt:h" -U "efuse:r:$backup/efuse.txt:h" -U "lock:r:$backup/lock.txt:h"
for f in flash.hex eeprom.hex lfuse.txt hfuse.txt efuse.txt lock.txt; do [ -s "$backup/$f" ] || { echo "Backup incomplete: $f" >&2; exit 1; }; done
echo "Backups: $backup (check lock bits and confirm the backups are usable before proceeding)."
printf 'Type FLASH to erase/program %s with %s: ' "$mcu" "$hex"
read -r answer; [ "$answer" = FLASH ] || exit 1
avrdude "$@" -p "$mcu" -U "flash:w:$hex:i"
echo 'Write and verification completed. Remove power before moving the programmer. Repeat for the other MCU as needed.'
