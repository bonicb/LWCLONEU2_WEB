#!/bin/sh
# Rebuild both application images. Never flashes hardware.
set -eu
cd "$(dirname "$0")"
for tool in avr-gcc avr-size avr-objcopy make; do
    command -v "$tool" >/dev/null || { echo "Required tool missing: $tool" >&2; exit 1; }
done
for mcu in m16u2 m2560; do
    dir="firmware/arduino_mega2560/$mcu"
    make -C "$dir" clean
    make -C "$dir" all
    elf="$dir/arduino_mega2560__$mcu.elf"
    # Use AVR-specific totals: Berkeley format can count EEPROM as data.
    report=$(LC_ALL=C avr-size --mcu="atmega${mcu#m}" --format=avr "$elf")
    printf '%s\n' "$report"
    # Reserve space for the factory bootloaders (4 KiB / 8 KiB) and stack.
    case "$mcu" in m16u2) flash=12288; ram=384;; m2560) flash=253952; ram=6144;; esac
    printf '%s\n' "$report" | awk -v flash="$flash" -v ram="$ram" '
        /^Program:[[:space:]]+[0-9]+[[:space:]]+bytes/ { p=$2; have_p=1 }
        /^Data:[[:space:]]+[0-9]+[[:space:]]+bytes/ { r=$2; have_r=1 }
        END {
            if (!have_p || !have_r) {
                print "Cannot determine AVR flash/SRAM usage" > "/dev/stderr"; exit 1
            }
            if (p>flash || r>ram) {
                printf "Image exceeds conservative budget: flash %d/%d, SRAM %d/%d bytes\n", p, flash, r, ram > "/dev/stderr"; exit 1
            }
            printf "Memory budget passed: flash %d/%d, SRAM %d/%d bytes\n", p, flash, r, ram
        }'
done
mkdir -p build
for mcu in m16u2 m2560; do
    cp "firmware/arduino_mega2560/$mcu/arduino_mega2560__$mcu.hex" build/
done
