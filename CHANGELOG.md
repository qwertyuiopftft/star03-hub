# Changelog

## Unreleased

- Added g6n4 and g5 to the browser. Both clients now share eight firmware images and start on g6n4.
- Switched Windows downloads to a standalone x64 beta. Linux users can flash in Chromium.
- Added a silent walkthrough and a reduced-motion option for the header illustration.

## 0.5.2 · 2026-12-14

- Windows opens a desktop launcher and reads the four chip ID bytes directly. A failed run no longer launches a second copy. Physical Windows testing is pending.
- The browser validates each image and checks the chip before erasing.
- Added g6speed as an optional beta. Existing profiles are unchanged.

## [0.5.1] - 2026-12-11

### Fixed

- Windows native flasher: tolerate `xppen-tools dfu` waiting after the tablet
  has already switched to `28BD:1227`; poll for the bootloader instead of
  aborting.
- Windows native flasher: when the DEVID dump times out, explain the known
  Windows limitation and offer to continue without the DEVID check. The
  bootloader still verifies the firmware CRC before `FINALIZE`.
- Windows: the web flasher no longer offers WebUSB DFU entry (Chrome cannot
  claim the tablet's HID interfaces on Windows). The Windows guide now walks
  through the native `flash.bat`, with `xppen-tools.exe dfu --runtime-pid
  0907` + “Already in DFU” as the browser fallback.

### Changed

- Native archives are now v0.5.1 (Windows/Linux/macOS/universal).
- Firmware profiles `p8`, `p9` and `p12` are unchanged.

## [0.5.0] - 2026-12-11

### Added

- `p8` daily driver: 998.2 Hz, 99.3% 1 ms intervals, 0 drops >5 ms,
  pressure/buttons at 1/128, RAW (no smoothing).
- `p9` Pure-OSU: 1000.2 Hz, 99.5% 1 ms, 0 drops >5 ms, pressure on demand, RAW.
- `p12` experimental light smoothing: EMA alpha=32, 988 Hz,
  frame-to-frame jitter 0.012 mm.
- Setup guide in the web flasher with Windows/Linux instructions and a
  copyable udev rule for Star03, Wacom and XP-Pen HID devices.
- Update banner and changelog modal. `site/version.json` is the release feed;
  the site polls it and shows a notice when a newer version is deployed.
- GitHub Pages workflow template and version gate; tagged releases deploy `site/`.
- Native v0.5.0 archives (Windows/Linux/macOS/universal) with p8, p9 and p12.

### Changed

- Web flasher profiles are now `p8` (recommended), `p9`, `p12`,
  `v10` (rollback) and `stock` (recovery).
- `p1` and `p5` were removed from the web manifest; they remain in the
  native/legacy firmware set.
- The donation block is hidden until real links are ready.
- The setup guide targets the production HTTPS site, not localhost.

### Firmware notes

- `p8`/`p9`/`p12` keep the bootloader and calibration pages untouched.
- `p8` uses 1/128 pressure decimation while moving, 1/10 while idle.
- `p9` uses on-demand pressure sweeps and keeps 1000 Hz XY.
- `p12` is useful for static/review measurements; it adds ~8 ms lag.
- `p13`/`p14` are development-only and are not shipped in the web manifest.
- Raw 0.03 mm HF jitter with low latency is not achievable on this
  analog front-end; see `AUDIT_V05_RU.md`.
