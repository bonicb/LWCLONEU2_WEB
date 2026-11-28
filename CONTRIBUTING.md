# Contributing

Open an issue with board revision, OS/browser, configurator version, firmware protocol, steps to reproduce and redacted diagnostics. Never upload cabinet backups containing identifying labels or personal paths. Do not post credentials or serials.

Keep firmware changes separate from UI changes. Preserve existing wire/EEPROM compatibility unless deliberately versioned. Run `./tests/run.sh`, `./build.sh`, and `python tests/webui_browser_test.py` (install Playwright and Chromium first). Use the simulator for UI tests. Hardware changes require the release checklist, with load power disconnected. Review new dependencies and notices. Contributions are accepted under the project licence; retain copyright notices.
