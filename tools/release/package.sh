#!/bin/sh
# Build must have completed in the clean checkout before packaging.
set -eu
cd "$(dirname "$0")/../.."
version=$(cat VERSION)
case "$version" in ''|*[!0-9.]*) exit 2;; esac
for mcu in m2560 m16u2; do
  test -s "build/arduino_mega2560__$mcu.hex"
done
# Package exact committed source (no local settings, backups, or build files).
git diff --quiet && git diff --cached --quiet || { echo 'Commit tracked changes before packaging.' >&2; exit 1; }
mkdir -p dist
prefix="LWCLONEU2_WEB-v$version"
git archive --format=zip --prefix="$prefix/" -o "dist/$prefix-source.zip" HEAD
python3 - "$prefix" <<'PY'
import sys, zipfile
from pathlib import Path
prefix=sys.argv[1]
common=['LICENSE','NOTICE.md','README.md','VERSION','CHANGELOG.md','firmware/lufa/LUFA/License.txt','docs/INSTALL.md','docs/RECOVERY.md','docs/WIRING.md','docs/RELEASE-CHECKLIST.md','docs/TROUBLESHOOTING.md','docs/DOF.md','docs/BENCH-TEST.md','docs/V1.4-NUDGE.md','docs/V1.1-MULTIBOARD.md','docs/V1.2-RELIABILITY.md']
# Include all docs in both packages so guide links remain usable.
common=list(dict.fromkeys(common + [str(x) for x in Path('docs').glob('*') if x.is_file()]))
for kind,files in [('firmware',common+['build/arduino_mega2560__m2560.hex','build/arduino_mega2560__m16u2.hex','tools/linux/flash-usbasp.sh']),('offline-configurator',common+[str(x) for x in Path('configurator').glob('*') if x.is_file()]+[str(x) for x in Path('tools/linux').glob('*') if x.is_file() and x.name!='flash-usbasp.sh'])]:
    with zipfile.ZipFile(f'dist/{prefix}-{kind}.zip','w',zipfile.ZIP_DEFLATED) as z:
        for f in files: z.write(f,f'{prefix}/{f}')
        if kind=='firmware': z.writestr(f'{prefix}/SOURCE.txt',f'Corresponding complete source: {prefix}-source.zip from the same GitHub release. Firmware baseline 1.55, protocol 8. Bench qualification required.\n')
PY
(cd dist; sha256sum "$prefix-source.zip" "$prefix-firmware.zip" "$prefix-offline-configurator.zip" > SHA256SUMS.txt)
