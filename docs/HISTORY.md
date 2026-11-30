# Development history and provenance

See [CHANGELOG](../CHANGELOG.md) for release summaries and [VALIDATION](VALIDATION.md) for historical test records. The project began from an upstream LWCloneU2 ZIP snapshot, not a verified upstream Git commit. The V8 archive supplied adapted browser presentation and vendored LUFA 130901; the configuration codec, transport, runtime and persistence were independently implemented according to the development record. See [NOTICE](../NOTICE.md) for attribution and unresolved redistribution checks.

Earlier version-specific guides, original Windows utilities, schematics, upstream LUFA examples and the obsolete roadmap are retained in the parent commit `395b444` of the cleanup, not in the current source tree. To inspect them after cloning the development bundle, use `git show 395b444:docs/ROADMAP.txt` or `git ls-tree -r --name-only 395b444`. Historical results and instructions are not current release qualification.

Current guides supersede old installation instructions. Firmware remains V1.55/protocol 8 with the V2.5 USB manufacturer string change; no obsolete Windows configurator, RGB groups, joystick aliases, extra LED-Wiz devices or multi-board night mode are supported.
