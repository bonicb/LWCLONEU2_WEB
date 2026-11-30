# Wiring and configuration

The Setup & wiring tab shows the physical Mega header layout, pin roles and names. Export CSV or print a cabinet-specific reference. It is a schematic placement aid, not an electrical wiring diagram.

| Pins | Role |
|---|---|
| D0/D1 | Reserved MCU UART; leave disconnected |
| D2–D19 | Digital inputs or remapped LED-Wiz outputs |
| D20/D21 | Digital inputs or remapped LED-Wiz outputs, or SDA/SCL when nudge enabled |
| D22–D53 | Default LED-Wiz channels 1–32 respectively; remappable or reclaimable |
| A0–A15 | Digital inputs, analog axes or remapped LED-Wiz outputs |

Normally open switches connect assigned digital pins to GND using internal pull-ups. Set inversion/debounce as needed; test with live monitor. For a rotary encoder, use two available digital inputs and common ground, configure the pair and direction actions. Test transitions and adjust debounce; this is not a high-speed USB mouse spinner.

Use an appropriate potentiometer or compatible analog sensor within the ADC reference range (normally 0–5 V on the Mega), common ground, and never exceed GPIO supply limits. Wire a potentiometer across reference supply and ground with wiper to an analog input. Save the assignment first; capture minimum and maximum for plunger or minimum, centre and maximum for centred axes. Use invert if reversed. ADC values are 0–1023; HID axes are 16-bit.

For supported nudge sensors see [nudge guide](NUDGE.md). Verify breakout supply and I²C logic voltage; bare 3.3 V sensors need appropriate level shifting and pull-ups. Do not assume a module is 5 V tolerant.

**Do not connect contactors, lamps, solenoids, motors or other cabinet loads directly to GPIO.** Use appropriately rated external driver circuits, suitable flyback/transient suppression, fusing, isolation where required, an independent physical cutoff and fail-safe inactive bias through reset. Firmware alone is not a safety system. Confirm polarity and startup behavior with no load power, then low-current dummy LEDs. Keep cabinet power disconnected when changing GPIO direction, configuration or firmware. See [bench testing](BENCH-TEST.md).

The Setup & wiring drawing follows the Mega 2560 Rev3 top view (USB at left). The main ATmega2560 is square to the PCB and its ICSP header has two columns of three pins, with pin 1 at the upper left in this view. The USB MCU ICSP header is horizontal. Always verify the pin-1 marking on your actual board, particularly clones, before attaching a programmer. Reference: [Arduino full pinout](https://docs.arduino.cc/resources/pinouts/A000067-full-pinout.pdf).
