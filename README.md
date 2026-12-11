# Star03 HUB

Web flasher and community firmware for the **XP-Pen Star 03 v2** /
**UGEE M708 V2** family (PIC32MX230F128H, USB `28BD:0907`).

The resident DFU bootloader (`28BD:1227`), the boot flag and the calibration
page are never touched. Every profile is CRC-checked by the device before
`FINALIZE`.

Deep technical notes: [`HANDOFF_RU.md`](HANDOFF_RU.md) and
[`AUDIT_V05_RU.md`](AUDIT_V05_RU.md) (Russian).

## Firmware profiles (v0.5.0)

| Key | What | Measured |
|---|---|---|
| `p8` | daily driver, RAW, pressure/buttons 1/128 | 998.2 Hz, 99.3% 1 ms, 0 drops >5 ms |
| `p9` | Pure-OSU, RAW, pressure on demand | 1000.2 Hz, 99.5% 1 ms, 0 drops >5 ms |
| `p12` | experimental light smoothing (EMA α=32) | 988 Hz, 0.012 mm frame-to-frame |
| `v10` | proven safe rollback | 380 Hz, 0 drops |
| `stock` | factory recovery | ~266 Hz |

Raw HF jitter of 0.03 mm with low latency is not reachable on this analog
front-end; the trade-off is documented in `AUDIT_V05_RU.md`.

Release: <https://github.com/qwertyuiopftft/star03-hub/releases/tag/v0.5.1>
(private repository).

## Web flasher

`site/` is a fully static Chrome/Edge WebHID/WebUSB flasher.

- `site/index.html`, `site/app.js`, `site/styles.css`, `site/tokens.css`
- `site/firmware/*.b64` and `site/firmware/manifest.json`
- `site/version.json` — release feed for the update banner and changelog
- `site/downloads/` — native v0.5.1 archives (Windows/Linux/macOS/universal)
- Setup guide with Windows/Linux instructions and a copyable udev rule
- RU/EN/ZH interface and local fonts; no CDN

Local preview:

```bash
cd site
python3 -m http.server 8799 --bind 127.0.0.1
# http://127.0.0.1:8799/
```

Production must be served over HTTPS.

On Windows, WebUSB cannot switch the HID tablet into DFU, so the page hides
that button. Use the native archive: `flash.bat` runs the check and the
flasher, which enters DFU and verifies CRC by itself. If you already switched
to DFU with `bin\windows-x64\xppen-tools.exe dfu --runtime-pid 0907`, click
**Already in DFU** to finish in the browser.
Do **not** install Zadig/WinUSB just for this: it replaces the HID driver and
breaks pen input, OpenTabletDriver and the native HID tools until the HID
driver is restored.

### Hosting

Live site: <https://star03-hub.pages.dev> — Cloudflare Pages, connected to
GitHub `qwertyuiopftft/star03-hub`, production branch `main`.

Every push to `main` triggers an automatic build:

- build command: `bash tools/build_site.sh`
- build output: `site-dist`

`tools/build_site.sh` copies `site/` into a clean output tree and drops
`.hallmark`, `.wrangler`, README and `serve.sh`. `site-dist/` is generated and
ignored by Git.

Manual direct upload is still available for local testing:

```bash
./tools/deploy_site.sh
```

`*.pages.dev` is blocked by some ISPs. A free Workers mirror is available at
<https://star03-hub.akmoy44.workers.dev>. It proxies the current Pages
production deployment, so it follows every Pages deploy automatically.
`./tools/deploy_worker.sh` redeploys the proxy only when `worker/proxy.js`
changes. For a permanent solution, attach a custom domain to the same
Cloudflare Pages project.

### Release / update sync

1. Update `site/version.json` (version, date, notes), `site/app.js`
   `APP_VERSION`, and `CHANGELOG.md`.
2. Commit and push.
3. Tag and push the tag:

```bash
git tag v0.5.1
git push origin main --tags
```

After tagging, deploy the site to Cloudflare Pages with
`./tools/deploy_site.sh`. Open tabs poll `version.json`; when a newer version
appears they show the update banner and changelog.

The repository also keeps `tools/github-pages.yml` as an alternative GitHub
Pages workflow. It checks that the tag, `site/version.json` and `APP_VERSION`
agree, then deploys `site/`.

The private source repository is
<https://github.com/qwertyuiopftft/star03-hub>. GitHub Pages on a private
repository requires a plan that supports it; Cloudflare Pages is the current
hosting path.

## Firmware build

Requirements: `clang` with `mipsel-none-elf`, `ld.lld`, `llvm-objcopy`,
`llvm-nm`, Python packages `capstone`, `keystone`, `unicorn`.

The stock application image is **not committed** (vendor firmware). Point the
builder at your own immutable dump:

```bash
export STAR03_STOCK_BIN=/path/to/ic901-code.bin
python3 build_cfw.py
./cfw-flash verify
```

Generated profiles go to `profiles/` and `profiles/manifest.json`.

## Repository layout

- `src/`, `build_cfw.py`, `verify_cfw_unicorn.py` — firmware source and checks
- `profiles/` — generated Intel HEX images and manifest
- `cfw-flash` — flash/bench/rollback CLI
- `lab/` — hardware probe, capture and pressure-matrix tools
- `site/` — web flasher and release feed
- `tools/check_release.py` — version gate for releases
- `tools/build_site.sh` — clean static build for Pages Git deploys
- `tools/deploy_site.sh` — manual Cloudflare Pages deployment
- `tools/deploy_worker.sh` — deploy the Workers.dev mirror proxy
- `worker/proxy.js`, `worker/wrangler.jsonc` — mirror proxy configuration
- `HANDOFF_RU.md`, `AUDIT_V05_RU.md` — engineering notes

## Safety

- Only `0x9D006000..0x9D01EFFF` (application) is written.
- Bootloader `0x9D000000..0x9D005FFF` and calibration
  `0x9D01E000..0x9D01EFFF` must not be touched.
- Keep a stock image and test rollback (`v10` / `stock`) before flashing.
- The firmware is experimental; use at your own risk.

## Licensing

Tektur is included under the SIL Open Font License (see
`site/fonts/OFL-Tektur.txt`). The Noto Sans CJK subset follows the Noto CJK
license. Project source licensing is not finalised yet.
