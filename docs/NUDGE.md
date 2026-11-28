# Accelerometer nudge

## Supported I²C sensors

Only MMA-family hardware has been reported tested by the project owner; not every MMA model is individually qualified. LIS3DH and ADXL345 are implemented but physical validation remains pending.

| Part | 7-bit address | Identification | Output data rate selections |
| --- | --- | --- | --- |
| MMA8451Q | 0x1C, 0x1D | WHO_AM_I 0x0D = 0x1A | 50, 100, 200, 400 Hz |
| MMA8452Q | 0x1C, 0x1D | WHO_AM_I 0x0D = 0x2A | 50, 100, 200, 400 Hz |
| MMA8453Q | 0x1C, 0x1D | WHO_AM_I 0x0D = 0x3A | 50, 100, 200, 400 Hz |
| LIS3DH | 0x18, 0x19 | WHO_AM_I 0x0F = 0x33 | 50, 100, 200, 400 Hz (high resolution) |
| ADXL345 | 0x53, 0x1D | DEVID 0x00 = 0xE5 | 50, 100, 200, 400 Hz (full resolution) |

Reference documents: NXP MMA8451Q/MMA8452Q/MMA8453Q data sheets (https://www.nxp.com/docs/en/data-sheet/MMA8451Q.pdf, https://www.nxp.com/docs/en/data-sheet/MMA8452Q.pdf, https://www.nxp.com/docs/en/data-sheet/MMA8453Q.pdf); ST LIS3DH data sheet (https://www.st.com/resource/en/datasheet/lis3dh.pdf); Analog Devices ADXL345 data sheet (https://www.analog.com/media/en/technical-documentation/data-sheets/adxl345.pdf) and AN-1077 (https://www.analog.com/en/resources/app-notes/an-1077.html). Drivers independently implemented; no third-party driver code imported. Other parts are not inferred compatible merely from a similar chip name or ID.

All sensors are set to nominal ±2 g. Mega D20 is SDA, D21 is SCL; connect GND. **The sensor ICs are not 5 V tolerant.** Check the actual breakout's regulator and I/O level shifting, use compatible 3.3 V pull-ups/level shifter and wiring suitable for 400 kHz I²C. Do not assume a VIN regulator also provides level shifting. Use short wiring, correct address/CS straps (I²C mode), and common ground. Disconnect cabinet load power when modifying wiring. No INT pin is needed; firmware polls data-ready. Only one matching accelerometer is supported per board. Auto detects all candidates one address/register probe per 20 ms, then configures only the single match. Multiple matches fail closed; select one sensor type manually or disconnect extras. Manual selection still verifies identity; two of the same type are ambiguous.

## Setup

1. With the sensor mounted securely, enable Accelerometer nudge in Global devices & bus below Controller, and choose two distinct joystick axes (usually X/Y). Joystick must be enabled. Avoid assigning other controls to these same axes. D20/D21 cannot be used as switch inputs while nudge is active, even if the sensor is missing; when disabled, normal GPIO allocation resumes.
2. Open Test & monitor → Accelerometer / Nudge, select Auto detect (or exact sensor), 100 Hz to start. Save & Verify. After enabling nudge, allow time for probing and inspect sensor state, 7-bit address and sample counter. Select a supported rate and save again to change it.
3. Keep cabinet stationary, choose Calibrate zero offset, then Save & Verify. The firmware collects 32 data-ready samples and calculates signed X/Y offset in mg. A peak-to-peak spread greater than 50 mg rejects the capture. Offsets are staged, not silently applied. Clear zero offset is also staged. If changing sensor type or rate, save first. Recalibrate when moving or replacing the sensor.
4. Raw X/Y are sensor coordinates in milli-g, independent of gain, deadzone and orientation. Swap and invert X/Y to align with cabinet motion. Two physical axes only; no Z-axis mapping. Output joystick axes remain 16-bit USB, with signed 11-bit internal resolution. At 100% gain, 2000 mg corresponds to full scale (±1023 internal). Deadzone is subtractive, measured after orientation and smoothing; gain is 25–400%. Smoothing is optional 1/2, 1/4, 1/8 or 1/16 IIR, with increasing latency. Drift option slowly tracks small bias near the calibrated rest point (within ±30 mg on both axes), off by default. No automatic offset persistence or motion-integrating filter.
5. Inspect live raw and filtered X/Y in Test & monitor → Accelerometer / Nudge. The plot is sampled by the browser at approximately 500 ms plus transfer time; it is not a sensor-rate acquisition and can miss fast peaks. Sensor sample counter wraps at 65536; error counter saturates at 255. These counters reset when applying settings. Filtered values are before gain/deadzone. Use Test & monitor tab and evtest/jstest to verify output, and VPX to tune nudge response. Browser is not involved in actual sensor processing.

Missing, ambiguous, failed setup, failed data-read or no fresh samples for over 100 ms: nudge axes are neutral until fresh readings resume; periodic rediscovery. I²C functions use bounded waits; output PWM interrupts remain enabled. Sensor initialization and reads are synchronous but bounded; real sampling, scan and PWM timing under load are not verified. 400 Hz is an ODR target, not a guaranteed delivered rate. 400 kHz bus may not be appropriate with poor/long wiring.


See [release checklist](RELEASE-CHECKLIST.md) for physical validation. The supported rates are targets, not measured throughput.
