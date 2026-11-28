# Backup and recovery

ISP flash writes generally perform chip erase. A factory bootloader and EEPROM may be lost. Back up each chip while it is still working, with cabinet power disconnected and the appropriate ICSP header selected. Lock bits may prevent a complete backup; check the reads before relying on them. Keep backups private.

The guided Linux and Windows scripts create a separate `board-backups/<chip>-<unique-id>/` directory per attempt with `flash.hex`, `eeprom.hex`, `lfuse.txt`, `hfuse.txt`, `efuse.txt` and `lock.txt`. Copy these to private storage and label which physical board they belong to. See [installation](INSTALL.md) for both script interfaces. On Windows omit `sudo` from manual examples; for ArduinoISP replace `-c usbasp -B 10` with `-c stk500v1 -P <programmer-port> -b 19200`.

Example for the ATmega2560 (repeat with `m16u2` and distinct names for the other ICSP header):

```sh
sudo avrdude -c usbasp -p m2560 -B 10 \
  -U flash:r:m2560-flash.hex:i -U eeprom:r:m2560-eeprom.hex:i \
  -U lfuse:r:m2560-lfuse.txt:h -U hfuse:r:m2560-hfuse.txt:h \
  -U efuse:r:m2560-efuse.txt:h -U lock:r:m2560-lock.txt:h
```

To restore a known-good complete backup to the same chip, verify the file and correct header, then write the flash and EEPROM using ISP. Example: `sudo avrdude -c usbasp -p m2560 -B 10 -U flash:w:m2560-flash.hex:i -U eeprom:w:m2560-eeprom.hex:i`. Do not automatically restore fuse or lock bytes; compare with the original board settings and consult the datasheet. Wrong fuses can disable ISP. Restore both chips from a matched backup.

To return to stock Arduino operation, use the official Arduino AVR Boards package for the exact revision. For the 16U2, use the combined DFU + USB serial image `Arduino-COMBINED-dfu-usbserial-atmega16u2-Mega2560-Rev3.hex` via ISP if DFU was erased. If DFU is intact, follow [Arduino's USB serial recovery guide](https://support.arduino.cc/hc/en-us/articles/4408887452434-Flash-the-USB-to-serial-firmware-for-UNO-Rev3-and-earlier-and-Mega-boards) (official article ID 4408887452434). For the 2560, use Arduino IDE's Burn Bootloader with Mega 2560 selected and the correct ISP programmer; then upload a normal sketch. See [ArduinoCore-avr](https://github.com/arduino/ArduinoCore-avr/tree/master/firmwares/atmegaxxu2). Do not use Uno or Mega 8U2 images.

If a configuration save fails, do not assume the draft committed. Reconnect, reload active, check generation and read-back, then restore known-good JSON if necessary. Persistent maintenance mode and rollback are explained in [reliability guide](RELIABILITY.md). A firmware rollback is different from configuration rollback. Keep output power disconnected throughout recovery.
