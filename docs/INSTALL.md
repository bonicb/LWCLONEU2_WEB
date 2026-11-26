# Installation

## Hardware and preparation

Use a Mega 2560 Rev3 with an ATmega2560 and a separate ATmega16U2 USB MCU (not CH340). Identify both six-pin ICSP headers before connecting USBasp. Disconnect cabinet load power and external wiring, including anything on D0/D1. Use a single appropriate board power source; avoid backfeeding USB or the programmer. Export JSON if upgrading. See [recovery](RECOVERY.md) and make backups before erasing anything.

Both MCUs must use the same firmware baseline. Existing V1.55/protocol-8 boards remain compatible with the new configurator. To apply the V2.5.0 USB manufacturer string, back up the configuration and USB name, rebuild and flash only the ATmega16U2; the ATmega2560 does not need reflashing. Do not flash V1.5 protected-output experiments or old upstream firmware alongside this firmware.

## Linux (CachyOS / Arch)

```sh
sudo pacman -S --needed base-devel avr-gcc avr-binutils avr-libc avrdude nodejs python
./tests/run.sh
./build.sh
sudo ./tools/linux/install-udev.sh
```

Debian/Ubuntu: `sudo apt install build-essential gcc-avr binutils-avr avr-libc avrdude nodejs python3` (use Node 22+ if the packaged version is older).

## Windows

Install Python 3, AVRDUDE and a compatible USBasp driver (e.g. libusb driver for the programmer, not the Mega HID interface). Use a verified release firmware archive or build using Linux/WSL and copy the HEX files. WSL USB passthrough is not required when flashing with Windows AVRDUDE. Run `configurator\launch-webui.bat` to open the local configurator at http://localhost:8765/. Do not replace the HID driver on the controller with a generic USB driver.

## Flashing

Use the guided Linux script from the project root or unpacked firmware archive. It backs up flash, EEPROM and fuses for each selected MCU, then asks for explicit confirmation before writing. Run once per chip, moving the programmer with power removed between operations. Read [recovery](RECOVERY.md) first.

```sh
sudo ./tools/linux/flash-usbasp.sh m2560
sudo ./tools/linux/flash-usbasp.sh m16u2
```

Alternatively, after backups, the explicit commands are:

```sh
sudo avrdude -c usbasp -p m2560 -B 10 -U flash:w:build/arduino_mega2560__m2560.hex:i
sudo avrdude -c usbasp -p m16u2 -B 10 -U flash:w:build/arduino_mega2560__m16u2.hex:i
```

Use the matching header for each. AVRDUDE checks the signature and verifies writes; never use `-F` or disable verification. Chip erase may erase EEPROM and bootloader. A USBasp SCK warning may indicate an old programmer; use its slow-clock jumper if needed, or update programmer firmware separately. Do not continue on signature/read/write errors. No fuse writes are performed by the helper.

Remove programmer, reconnect USB, open the configurator and Add controller. Confirm protocol 8, configure LED-Wiz ID and input assignments, Save & Verify, then power cycle when asked. If browser permission changes, use Re-authorise controller. Test with unloaded pins/dummy LEDs before connecting any driver or load.
