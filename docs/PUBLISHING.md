# Publish to GitHub

The companion Git bundle contains the local development history from the imported upstream ZIP through V1.4, a consolidated V1.6.3 commit, the V2.0 packaging commit, V2.1 fixes, a consolidated V2.4 snapshot, the V2.5 changes, repository cleanup and the subsequent website/installer documentation commits. The imported root is **not** original GitHub ancestry. Choose one publication method. Review NOTICE.md and confirm redistribution rights before making public.

## Recommended: genuine upstream fork

1. Visit https://github.com/kakou-fr/lwcloneu2 and click Fork, naming your copy `LWCLONEU2_WEB` if desired. Clone your fork into a fresh directory (do not initialize the upstream LUFA submodule). Configure your own Git author identity. Save the supplied bundle outside this clone.
2. In the fresh clone, with a clean worktree, import the local history and create a new branch:

```sh
git fetch /absolute/path/LWCLONEU2_WEB-v2.5.7-github.git.bundle refs/heads/main:refs/heads/web-development-history
git switch -c lwcloneu2-web
git merge --allow-unrelated-histories -s ours --no-commit web-development-history
git read-tree --reset -u web-development-history
git commit -m 'Integrate LWCLONEU2_WEB v2.5.7 development and release tooling'
git diff --exit-code web-development-history HEAD
git push -u origin lwcloneu2-web
```

This deliberately replaces the fork branch tree with the reviewed derivative while preserving both histories in a merge. It does not force-push or modify upstream. Review the diff and the new branch on GitHub. Set it as default (or rename it to `main` via GitHub if desired). If upstream changes or a submodule is checked out, stop on any Git error rather than overriding it. Run Pages manually when the default branch isn't named `main`.

## Alternative: new independent repository (simplest)

Create an empty GitHub repository `LWCLONEU2_WEB` (no README, licence or gitignore). This keeps the local history but GitHub will not label it a fork. Clone the bundle and push to your own account (replace `YOUR-USERNAME`):

```sh
git clone -b main /absolute/path/LWCLONEU2_WEB-v2.5.7-github.git.bundle LWCLONEU2_WEB
cd LWCLONEU2_WEB
git remote set-url origin https://github.com/YOUR-USERNAME/LWCLONEU2_WEB.git
git push -u origin main
```

## Actions and Pages

In your own repository enable Actions if disabled. Open Actions → Build and test; confirm host regression, Linux and Windows mock installer tests, both AVR builds and browser checks pass. Download the CI artifact and inspect memory usage. Settings → Pages → Build and deployment → Source: GitHub Actions. Run Deploy configurator to Pages on the default branch. The environment publishes the URL; the landing page uses relative links for the configurator, simulator and repo-specific release/docs URLs. See https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages.

## Draft release

After CI passes, create a tag on the reviewed default branch commit (not an unrelated snapshot):

```sh
git tag -a v2.5.7 -m 'LWCLONEU2_WEB 2.5.7 release candidate'
git push origin v2.5.7
```

The tag alone does not publish. In Actions, select Create draft release → Run workflow, choosing tag `v2.5.7` (or use `gh workflow run release.yml --ref v2.5.7`). The workflow rebuilds both MCUs, runs host/browser tests and both OS mock installer suites, generates checksums, and creates a draft prerelease with firmware, offline configurator and corresponding source. If a draft already exists, inspect it; the workflow intentionally does not overwrite an existing release. Review assets and release checklist before publishing. Keep it a prerelease until physical acceptance and licence checks are complete. No GitHub credentials are embedded or required in the source.


## Board photographs (V2.5.7)

Both annotated photographs are committed in `site/assets/` and copied into `_site/assets/`. No image download or Pillow installation is required to build or view the website. The build reports an error if either asset is missing.

To regenerate the compatible image for maintenance only, obtain [the original PNG](https://upload.wikimedia.org/wikipedia/commons/6/64/Arduino_MEGA2560.png) and run:

```sh
python -m pip install Pillow==11.3.0
python tools/release/prepare-board-photo.py --original /path/to/Arduino_MEGA2560.png
```

The script verifies the original's SHA-1 before annotating its pixels. Optional regeneration may produce slightly different label typography; the exact approved preview is already bundled. Confirm the EINSTRONIC photo's redistribution permission before public deployment; see `site/assets/PHOTO-CREDITS.md`.
