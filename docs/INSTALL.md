# Installation

## Hardware and preparation

This project is designed for an **Arduino Mega 2560 style board with an ATmega2560 main MCU and a separate ATmega16U2 USB MCU**. That second USB MCU is what allows the board to present the custom WebHID, joystick, keyboard and LED-Wiz-compatible USB interfaces used by LWCLONEU2_WEB.

If your Mega-compatible board uses a **CH340, CH340G, CP2102 or FT232** USB-to-serial bridge instead, it is **not compatible** with this project.

### How to identify the correct board

A compatible board normally has:

- the large **ATmega2560** main MCU,
- a smaller **ATmega16U2** near the USB socket,
- **two** six-pin ICSP headers:
  - one for the **ATmega2560**,
  - one for the **ATmega16U2** near the USB socket.

An incompatible USB-serial board normally has:

- the large **ATmega2560** main MCU,
- a small **CH340 / CP2102 / FT232** chip near the USB socket,
- no separately programmable USB MCU for this project's firmware.

Before flashing:

- Disconnect cabinet load power and high-current devices.
- Disconnect anything connected to **D0 / D1**.
- Export your JSON configuration backup if upgrading.
- Read [RECOVERY.md](RECOVERY.md) before erasing or rewriting anything.
- Use one appropriate power source and avoid accidental backfeeding.

> V2.6.1 requires both matching MCU images (protocol 10). Export the old JSON and back up both EEPROMs before flashing. Old EEPROM is migrated if preserved; ISP chip erase may erase it. Subsequent GPIO remaps require no firmware flash.

## Download the precompiled release firmware

Open the repository's **Releases** page and choose a published release with firmware assets. Download `LWCLONEU2_WEB-v<version>-firmware.zip` and `SHA256SUMS.txt` from that same release. Check the downloaded ZIP against its SHA-256 entry (Linux: `sha256sum <filename>`; Windows PowerShell: `Get-FileHash <filename> -Algorithm SHA256`). Extract the ZIP, then open a terminal in the extracted project folder (the folder containing `build/` and `tools/`).

The release package includes:

- `build/arduino_mega2560__m2560.hex` — ATmega2560 application firmware.
- `build/arduino_mega2560__m16u2.hex` — ATmega16U2 USB firmware.
- `tools/linux/flash-usbasp.sh` — Linux guided flashing helper (USBasp or ArduinoISP).
- `tools/windows/flash-firmware.ps1` — Windows guided flashing helper (USBasp or ArduinoISP).
- `tools/linux/install-udev.sh` and `tools/linux/70-lwcloneu2-web.rules` — Linux WebHID permissions.

Always use matching HEX files from one release. **You do not need to compile firmware or install an AVR compiler.** If no published release contains the firmware ZIP yet, the precompiled installation route is not available.

## Install the flashing tools

### Linux

Arch / CachyOS:

```sh
sudo pacman -S --needed avrdude
```

Debian / Ubuntu:

```sh
sudo apt update
sudo apt install avrdude
```

### Windows

Install [AVRDUDE](https://github.com/avrdudes/avrdude/releases), make sure `avrdude` is available in your terminal (or use the full path to its executable), and install a compatible USBasp driver using [Zadig](https://zadig.akeo.ie/) if using USBasp. Select the **programmer**, never the Mega HID interface. Python is only needed if you choose the offline configurator.

## Linux USBasp step by step

1. Download and verify the firmware ZIP from Releases. Extract it and open a terminal in the extracted root (containing `build/` and `tools/`).
2. With the target unpowered, connect USBasp to the main ATmega2560 ICSP header, checking pin 1 and supply voltage. Power from one source only.
3. Run the guided script. It reads flash, EEPROM, fuse and lock values into `board-backups/`, checks that all backup files exist and are nonempty, and asks for confirmation before writing the supplied HEX. Confirm that the backup is usable; locked chips may not yield useful contents.

```sh
sudo sh tools/linux/flash-usbasp.sh m2560
```

4. Disconnect power before moving USBasp to the ATmega16U2 ICSP header near USB. Run:

```sh
sudo sh tools/linux/flash-usbasp.sh m16u2
```

5. Remove the programmer, install the Linux WebHID permission rule below, and power cycle the Mega.

## Windows USBasp step by step

1. Install AVRDUDE and the USBasp driver as described above. Verify `avrdude.exe -?` runs in PowerShell. Use the USBasp driver only for the programmer.
2. Extract the verified firmware ZIP and open PowerShell in the extracted root. With power removed, connect USBasp to the main 2560 ICSP header. Power from one source only.
3. Run the guided Windows script:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\flash-firmware.ps1 m2560
```

4. Disconnect power, move to the 16U2 ICSP header near USB, then run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\flash-firmware.ps1 m16u2
```

The script backs up the selected chip into `board-backups/` and asks for confirmation before writing. `-ExecutionPolicy Bypass` applies only to this PowerShell process; inspect the script from the verified ZIP before running. If AVRDUDE is not on PATH, append `-Avrdude 'C:\path\to\avrdude.exe'` (use the actual path). Do not disable Windows security globally. Stop if any backup, signature, programming or verification step fails. No Python or compiler is required for flashing.

## Arduino Uno or Nano as ISP

Use a classic 5 V Arduino Uno or Nano (ATmega328P), not a 3.3 V or newer incompatible model. Download and extract the same precompiled firmware ZIP.

1. Connect the programmer board to the computer. In Arduino IDE, select its board and port, open **File → Examples → 11.ArduinoISP → ArduinoISP**, and upload normally.
2. If auto-reset interferes after uploading ArduinoISP, fit a 10 µF capacitor across the programmer RESET and GND (positive to RESET for a polarised capacitor). Close the serial monitor.
3. With power removed, connect the six signals to the target ICSP header. Verify the physical pin-1 marking; do not assume the two Mega headers face the same direction.

| Programmer Uno/Nano | Target ICSP signal (standard pin number) |
|---|---|
| D12 | MISO (1) |
| 5V | VCC (2) |
| D13 | SCK (3) |
| D11 | MOSI (4) |
| D10 | RESET (5) |
| GND | GND (6) |

Use only one power source; do not simultaneously connect target USB power and programmer 5 V. Disconnect power before rewiring. Check the board's voltage and header orientation. The scripts use `stk500v1` at 19200 baud; the port belongs to the **programmer**, not the Mega target.

**Linux** (replace `/dev/ttyACM0` with the actual serial port; classic Nano may be `/dev/ttyUSB0`):

```sh
sudo sh tools/linux/flash-usbasp.sh m2560 arduinoisp /dev/ttyACM0
```

Power off and move the wires to the 16U2 header, then:

```sh
sudo sh tools/linux/flash-usbasp.sh m16u2 arduinoisp /dev/ttyACM0
```

**Windows** (replace `COM5` with the programmer's actual port):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\flash-firmware.ps1 m2560 -Programmer arduinoisp -Port COM5
```

Power off and move the wires to the 16U2 header, then:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\windows\flash-firmware.ps1 m16u2 -Programmer arduinoisp -Port COM5
```

The backup and confirmation procedure is the same as USBasp. Do not use Burn Bootloader to install custom HEX files. See [Arduino's ISP guide](https://support.arduino.cc/hc/en-us/articles/4841602539164-Burn-the-bootloader-on-UNO-Mega-and-classic-Nano-using-another-Arduino) and [programmer definitions](https://github.com/arduino/ArduinoCore-avr/blob/master/programmers.txt).

## Linux WebHID permissions (udev)

Both firmware and offline-configurator ZIPs include the installer and rule. From the extracted root:

```sh
sudo sh tools/linux/install-udev.sh
```

It installs `70-lwcloneu2-web.rules` into `/etc/udev/rules.d/`, reloads rules and triggers hidraw. Unplug and reconnect the Mega, then grant WebHID access in the browser. The rule matches vendor `fafa` and grants active local desktop users access through `uaccess`; it does not install a USBasp driver or grant all users unrestricted HID access. If running remotely or outside a local desktop session, check the effective device permissions. No udev setup is needed on Windows.

## Download from GitHub using curl

Use the copyable commands on the project GitHub Pages landing page; they include the actual repository and release version. They download the **version-pinned** firmware ZIP and checksum manifest, verify the ZIP, then extract it. Review the scripts before invoking them; do not pipe remote code directly into a privileged shell. A published release must exist first. The checksum confirms download integrity against the published manifest, not an independent signature. If already flashed, Pages also provides a download-only option for the udev script and its companion rule from the matching GitHub tag; inspect both before running `sudo sh install-udev.sh`.

## After flashing

1. Remove the programmer.
2. Power cycle the Mega.
3. Open the hosted GitHub Pages configurator, or extract the matching offline-configurator ZIP and use `sh configurator/launch-webui.sh` (Linux) or `configurator\launch-webui.bat` (Windows). Offline launch needs Python 3.
4. Add the controller in the browser.
5. Configure LED-Wiz ID, inputs and outputs.
6. Click **Save & Verify**.
7. Power cycle again if asked.

## Important cautions

- Do **not** use `-F` with AVRDUDE.
- Do **not** skip verification.
- Do **not** change fuse settings blindly.
- Chip erase may erase EEPROM or a bootloader.
- If USBasp reports an SCK warning, use its slow-clock jumper or update the USBasp firmware separately.
- Stop immediately on signature errors, read failures or write failures.

If something goes wrong, use the [recovery guide](RECOVERY.md).

## Optional: build from source (developers only)

The precompiled release files are recommended for normal installation. Developers can follow the build instructions in [README.md](../README.md) to compile and test the source.
