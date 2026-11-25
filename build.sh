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
    avr-size "$elf"
    # Reserve space for the factory bootloaders (4 KiB / 8 KiB) and stack.
    case "$mcu" in m16u2) flash=12288; ram=384;; m2560) flash=253952; ram=6144;; esac
    avr-size "$elf" | awk -v flash="$flash" -v ram="$ram" 'NR==2 {if($1+$2>flash || $2+$3>ram){print "Image exceeds conservative flash/SRAM budget" > "/dev/stderr"; exit 1}}'
done
mkdir -p build
for mcu in m16u2 m2560; do
    cp "firmware/arduino_mega2560/$mcu/arduino_mega2560__$mcu.hex" build/
done
