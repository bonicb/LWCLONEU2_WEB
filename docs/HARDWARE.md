# Hardware selection

## Compatible board type

LWCLONEU2_WEB requires an **Arduino Mega 2560 style board with a separate ATmega16U2 USB MCU**.

Why? Because this project replaces the normal USB firmware with custom descriptors and report handling for:

- WebHID configuration,
- joystick reports,
- keyboard and multimedia reports,
- LED-Wiz-compatible feature reports.

A simple USB-to-serial converter chip cannot do that.

## Compatible: Mega with ATmega16U2

Look for:

- **ATmega2560** main MCU,
- **ATmega16U2** near the USB port,
- an extra **ICSP header near the USB socket** for the 16U2.

This is the preferred board style for the project.

## Not compatible: CH340 / CP2102 / FT232 Mega clones

Many cheap Mega-compatible boards use a USB-to-serial chip instead of an ATmega16U2. Common examples are:

- CH340 / CH340G
- CP2102
- FT232

These boards are fine for ordinary Arduino projects but they **cannot run this project's custom USB firmware**.

## Summary

| Board type | Works with LWCLONEU2_WEB? | Why |
|---|---|---|
| Mega 2560 + ATmega16U2 | Yes | Programmable USB MCU |
| Mega 2560 + CH340/CP2102/FT232 | No | USB bridge only |
| ATmega8U2 Mega boards | Not supported | Different USB MCU baseline |

See also [INSTALL.md](INSTALL.md) and [WIRING.md](WIRING.md).
