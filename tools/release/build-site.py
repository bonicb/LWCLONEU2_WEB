#!/usr/bin/env python3
"""Build a static Pages site; no generated hardware data or external scripts."""
import argparse, re, shutil
from pathlib import Path
from urllib.parse import quote

root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--repo', required=True, help='GitHub owner/repository')
p.add_argument('--ref', required=True, help='Git commit or branch for documentation links')
args = p.parse_args()
if not re.fullmatch(r'[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+', args.repo):
    p.error('Expected owner/repository')
if not re.fullmatch(r'[A-Za-z0-9_./-]+', args.ref):
    p.error('Invalid ref')
out = root / '_site'
if out.exists():
    shutil.rmtree(out)
out.mkdir()
html = (root/'site/index.html').read_text().replace('__REPO_URL__', 'https://github.com/'+args.repo).replace('__REF__', quote(args.ref, safe='')).replace('__REPO_SLUG__', args.repo).replace('__VERSION__', (root/'VERSION').read_text().strip())
(out/'index.html').write_text(html)
shutil.copy(root/'site/site.css', out)
shutil.copytree(root/'site/assets', out/'assets')
for name in ('compatible-atmega16u2-mega.png', 'incompatible-ch340-mega.png'):
    photo = out/'assets'/name
    if not photo.is_file() or photo.stat().st_size == 0:
        raise SystemExit(f'Missing bundled board photo: {photo}')
shutil.copytree(root/'configurator', out/'configurator', ignore=shutil.ignore_patterns('launch-webui.*'))
shutil.copy(root/'LICENSE', out/'LICENSE.txt')
shutil.copy(root/'NOTICE.md', out)
shutil.copy(root/'firmware/lufa/LUFA/License.txt', out/'LUFA-LICENSE.txt')
(out/'.nojekyll').touch()
print('Static site generated:', out)
