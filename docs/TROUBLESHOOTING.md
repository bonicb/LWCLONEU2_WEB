# Troubleshooting

- Browser cannot see board: use current Chromium-family browser on HTTPS or localhost, not `file://`. Linux run `sudo sh tools/linux/install-udev.sh` from the extracted firmware or offline-configurator ZIP to install the scoped udev rule, reconnect and grant permission. Select the vendor configuration interface. Verify `lsusb` and both MCU versions. No CH340 support.
- USB name/LED-Wiz ID changed: power cycle completely; wait for discovery. Use Re-authorise controller if prompted. Refresh only if recovery fails.
- Calibration greyed out: save the analog assignment before live capture; select that input and start wizard. A draft-only pin is not sampled by firmware. Plunger uses two endpoints.
- Command 4 timeout: staging block acknowledgement lost. A guarded staging restart may recover once. If persistent, note exact offset and counters, keep draft/export backup, reconnect and reload active before further writes. Stop host output traffic, disconnect cabinet load power, check both firmware versions and power stability. Underlying cause remains unconfirmed. Never blindly retry EEPROM commit.
- Command 1/2 timeouts: run read-only link diagnostics from Diagnostics → Reliability & diagnostics. Native Linux: `python3 tools/linux/lwclone-native-diagnostics.py --full` (close browser first). Repeat input-only and LED-Wiz-enabled with load power off. Do not interpret a successful simulation as hardware evidence.
- Flashing script cannot find HEX: extract the release **firmware** ZIP, not source or offline-configurator ZIP. Windows requires AVRDUDE on PATH or `-Avrdude` with its full path. If a backup fails, stop; the scripts do not program until all reads succeed and you confirm FLASH.
- USBasp SCK warning: use slow-clock jumper or a known-good programmer; verify signature without `-F`. See installation/recovery.
- Unexpected outputs: physically disconnect load power, stop host output traffic and investigate driver polarity, reset bias and saved configuration. Do not rely on Stop All alone.

When filing issues, include OS/browser, board type, exact error, protocol, LED-Wiz state, reproducible steps and redacted diagnostics. Do not include unique serials or personal cabinet labels.
