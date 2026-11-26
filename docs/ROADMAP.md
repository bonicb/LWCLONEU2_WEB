# Roadmap

## Current release: V2.5.0 candidate
Feature development is complete for the initial public release: one optional LED-Wiz device and one optional 80-button joystick per Mega, keyboard/media, configurable GPIO, calibration, nudge, encoders, independent multi-board configuration, wiring and Test & monitor, and an offline/hosted simulator. No firmware or WebUI functionality changes are included in repository cleanup.

## Before stable publication
- Confirm licence/provenance review and complete [release gates](RELEASE-CHECKLIST.md).
- Run real AVR builds, record memory usage and run browser CI. Compare pruned/unpruned HEX using the same toolchain.
- Investigate persistent Command 4 failures; validate saves, reconnection, two boards and real host compatibility.
- Publish draft prerelease assets and checksums; enable Pages after validation.

## Optional future work (not committed)
Input latency diagnostics, higher-speed encoder/spinner support and USB mouse emulation may be considered after measuring flash, SRAM and timing. Keep existing hardware, protocol compatibility and output safety constraints. No extra LED-Wiz devices, extra joysticks per board, RGB grouping, or cabinet-wide night mode are planned.
