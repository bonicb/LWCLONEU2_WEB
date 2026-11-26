#!/bin/sh
# One MCU at a time. No fuse/lock writes, no signature override.
set -eu
cd "$(dirname "$0")/../.."
case "${1:-}" in m2560|m16u2) mcu=$1;; *) echo 'Usage: flash-usbasp.sh m2560|m16u2' >&2; exit 2;; esac
hex="build/arduino_mega2560__$mcu.hex"
[ -s "$hex" ] || { echo "Missing $hex; build or unpack release firmware first." >&2; exit 1; }
command -v avrdude >/dev/null || { echo 'Install avrdude first.' >&2; exit 1; }
echo "Selected $mcu. Disconnect all load power and wiring; use the matching ICSP header and one board power source. ISP may erase bootloader and EEPROM."
printf 'Type %s to confirm correct header and safe bench setup: ' "$mcu"
read -r answer; [ "$answer" = "$mcu" ] || exit 1
umask 077
mkdir -p board-backups
backup=$(mktemp -d "board-backups/$mcu-XXXXXXXX")
avrdude -c usbasp -p "$mcu" -B 10 -U "flash:r:$backup/flash.hex:i" -U "eeprom:r:$backup/eeprom.hex:i" -U "lfuse:r:$backup/lfuse.txt:h" -U "hfuse:r:$backup/hfuse.txt:h" -U "efuse:r:$backup/efuse.txt:h" -U "lock:r:$backup/lock.txt:h"
for f in flash.hex eeprom.hex lfuse.txt hfuse.txt efuse.txt lock.txt; do [ -s "$backup/$f" ] || { echo "Backup incomplete: $f" >&2; exit 1; }; done
echo "Backups: $backup (check lock bits and confirm the backups are usable before proceeding)."
printf 'Type FLASH to erase/program %s with %s: ' "$mcu" "$hex"
read -r answer; [ "$answer" = FLASH ] || exit 1
avrdude -c usbasp -p "$mcu" -B 10 -U "flash:w:$hex:i"
echo 'Write and verification completed. Remove power before moving the programmer. Repeat for the other MCU as needed.'
