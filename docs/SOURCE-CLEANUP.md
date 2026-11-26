# V2.5.0 publication cleanup

This is a source-tree cleanup of the existing V2.5.0 release candidate, not a new firmware or configurator version. No application C, header, MCU build script, WebUI or test code has changed. The original V2.5.0 commit is `395b444`.

Removed from the current tree:

- Unsupported legacy Windows configuration/test applications and DLL driver source; old upstream schematics and superseded flashing instructions.
- LUFA demos, example projects, bootloaders, upstream build tests, maintenance tooling, Studio integration and the top-level all-project makefile. These are not needed by the two supported application MCU targets. Factory recovery uses the official Arduino images or the user's verified backups, not the removed example bootloaders.
- Obsolete version-specific guides and the original provisional roadmap. Current guides consolidate their relevant instructions; historical details are available in Git.

The retained LUFA library includes its core driver, platform, common and build files, version and licence. Retained vendor source code is unchanged. The original vendor readme is preserved with a subset note. Copyright and redistribution notices remain in LICENSE, NOTICE and the retained source. Review NOTICE before publishing.

All removed tracked files remain in the original commit and the companion Git bundle. The clean source ZIP and GitHub's generated source snapshot exclude them. A full-history Git clone still contains historical objects; deleting paths does not purge Git history. Do not force-push or rewrite existing upstream history just to shrink the tree.

## Verification

- 97 JavaScript regression tests and all portable C regression tests passed.
- Both MCU `make -n all` command sequences are identical before and after pruning. Dry-runs are not compilation.
- No actual AVR build/HEX comparison yet: `avr-gcc` is unavailable in this environment. Before declaring stable, compile both the parent and cleaned commit with the same toolchain and compare the resulting HEX images.
- The static Pages site builds locally. Browser testing is blocked by local Chromium administrator policy. GitHub Actions and physical hardware qualification remain outstanding.

See [release gates](RELEASE-CHECKLIST.md) and [publishing](PUBLISHING.md).
