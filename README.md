# LWCLONEU2_WEB

[WEBPAGE](https://bonicb.github.io/LWCLONEU2_WEB/)

Open-source USB input and LED-Wiz-compatible output controller for the **Arduino Mega 2560 Rev3 with ATmega16U2**. Designed for virtual pinball and arcade cabinets, with an offline or HTTPS WebHID configurator.

**V2.5.7 public release candidate — configurator 2.5.3, firmware baseline 1.55 + USB manufacturer string update, protocol 8.** The source is ready for GitHub review. Physical bench qualification, target compilation and browser CI must be completed before promoting a stable release. Never connect high-current cabinet loads until the [bench checklist](docs/RELEASE-CHECKLIST.md) passes. This is not a safety-rated controller.

## Features

- One optional 32-channel LED-Wiz-compatible device; D22–D53 can instead be inputs. Up to 68 GPIO inputs with LED-Wiz and I²C disabled.
- One optional joystick with 80 buttons, six 16-bit axes and one POV; keyboard (6KRO) and multimedia actions.
- Shift, debounce, inversion, toggle, pulse, turbo, long/double press and paired rotary encoder inputs.
- ADC plunger (two-point) and centred-axis (three-point) calibration; MMA8451/2/3, LIS3DH and ADXL345 nudge support (only MMA-family hardware has been reported physically tested so far).
- Multiple boards with persistent identities, independent settings, JSON backups and live monitoring.
- Interactive Mega wiring map, pin labels, templates, undo/redo, CSV/print wiring reference and two-board simulator.
- EEPROM CRC/generation, rollback, maintenance inhibit, link watchdog and bounded output testing. Existing V1.55 output driver and policies retained.

## Try it

Install Python 3 and open a terminal in this project:

```sh
./configurator/launch-webui.sh
```

Windows: run `configurator\launch-webui.bat` (Python 3 with the Windows `py` launcher).

- [Hardware configurator](http://localhost:8765/) — Chrome, Chromium or Brave, WebHID permissions required.
- [Simulator](http://localhost:8765/?sim=1) — two independent virtual Megas; no physical USB access, no firmware or electrical timing emulation. Refresh resets virtual settings; JSON export retains them.

GitHub Pages can serve the same static interface over HTTPS once enabled. See [publishing instructions](docs/PUBLISHING.md). No cloud backend is needed. Linux: `sudo sh tools/linux/install-udev.sh`, then reconnect the board and grant WebHID permission.

## Install or upgrade

Already on V1.55 firmware (both MCUs)? The configurator is compatible without reflashing. To apply the V2.5 `LWCLONE_WEB` USB manufacturer string, back up settings and reflash only the ATmega16U2; the Mega firmware is unchanged. For new installations read the [installation guide](docs/INSTALL.md) and [recovery guide](docs/RECOVERY.md). This does not support CH340/CP2102/FT232 USB-serial Mega clones, ATmega8U2 boards or mixed firmware versions. USBasp programming can erase EEPROM and factory bootloaders. Do not change fuses blindly.

For normal installation, download the verified precompiled firmware ZIP from GitHub Releases. It includes Windows PowerShell and Linux shell flashing scripts for USBasp and ArduinoISP, plus the Linux udev installer. See [installation](docs/INSTALL.md). The hosted page includes version-pinned curl download commands.

Optional developer build from source (Linux): install a host C compiler, GNU make, Node.js 22+, Python 3, AVR GCC, AVR binutils and avr-libc.

```sh
./tests/run.sh
./build.sh
```

The build checks flash and static SRAM budgets and writes the two application HEX images into `build/`. Release workflows build these images before packaging; no unverified HEX files are included in this source archive. See [compatibility and validation](docs/RELEASE-CHECKLIST.md).

## Documentation

| Guide | Contents |
|---|---|
| [Installation](docs/INSTALL.md) | Linux/Windows, USBasp, Arduino-as-ISP, firmware updates |
| [Hardware selection](docs/HARDWARE.md) | How to identify a compatible Mega board |
| [Recovery](docs/RECOVERY.md) | Backup and Arduino restoration |
| [Wiring](docs/WIRING.md) | Inputs, analog, sensors, outputs and electrical precautions |
| [DOF / multi-board](docs/DOF.md) | LED-Wiz IDs, channel mapping, host testing |
| [Troubleshooting](docs/TROUBLESHOOTING.md) | USB permissions, timeouts, diagnostics |
| [Release checklist](docs/RELEASE-CHECKLIST.md) | Hardware gates and compatibility matrix |
| [Configurator](docs/CONFIGURATOR.md) | Setup tools and calibration |
| [Nudge](docs/NUDGE.md) | Sensor setup and calibration |
| [Multiple controllers](docs/MULTIBOARD.md) | Board identities and host mapping |
| [Reliability](docs/RELIABILITY.md) | Maintenance, diagnostics and rollback |
| [Protocol](docs/PROTOCOL.md) | Wire format, firmware layout |
| [Roadmap](docs/ROADMAP.md) | Release gates and optional future work |
| [Development history](docs/HISTORY.md) | Previous releases and provenance |
| [Publishing](docs/PUBLISHING.md) | Fork, CI, Pages and release procedure |

## Licence and attribution

Derived from [kakou-fr/lwcloneu2](https://github.com/kakou-fr/lwcloneu2), retaining Andreas Dittrich's original copyright notices and GPL terms. See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md). The vendored LUFA dependency retains its own [licence](firmware/lufa/LUFA/License.txt). This is an independent derivative, not an official Arduino or LED-Wiz product. Legacy Windows tooling and unused LUFA examples have been removed from the current tree and remain in Git history. See [repository cleanup](docs/SOURCE-CLEANUP.md).

Contributions: [CONTRIBUTING.md](CONTRIBUTING.md). Changes: [CHANGELOG.md](CHANGELOG.md).
