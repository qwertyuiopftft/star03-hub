![Star03 HUB — XP-Pen Star 03 V2](docs/banner.png)

[Windows x64 beta](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Hub-x64-beta.exe) · [Linux web flasher](https://star03-hub.akmoy44.workers.dev/) · [45-second walkthrough](https://star03-hub.akmoy44.workers.dev/#setup-video) · [Русский](README_RU.md)

I built this for my XP-Pen Star 03 V2 to get raw pen coordinates at close to 1,000 reports per second. The Windows app and the Linux web flasher now offer the same eight firmware images.

> **Check your board first.** My tablet reports `UG901_BPU1006_V11` and uses a PIC32MX230F128H A2 (`0x26A02053`). Some UGEE M708 V2 boards may differ. A matching model name or USB ID alone cannot confirm compatibility. Stop if you cannot verify the revision.

## Install

Connect one tablet and close OpenTabletDriver or the XP-Pen driver. Keep the pen at least 5 cm away through the check and restart. Leave USB connected until verification finishes and the tablet returns.

| Platform | How to start |
| --- | --- |
| Windows x64 | Run the standalone EXE. Choose a profile and click **Check tablet**. Review the chip ID and profile before confirming **Install firmware**. |
| Linux | Open the site in Chromium. Follow the Linux permissions guide, click **Connect device** and select the bootloader when prompted. Choose a profile and confirm the update. |

The Windows beta needs WinUSB on **bootloader interface 28BD:1227 MI_00 only**. Keep the HID drivers on the normal device (`28BD:0907`). The app does not install drivers. A complete Windows flash still needs testing on hardware. Diagnostics have returned intermittent OUT error 31.

<details>
<summary>Preview the Windows app</summary>

![Profile selection in Star03 HUB](docs/desktop.png)

</details>

## Choose a profile

| Profile | What changes |
| --- | --- |
| **g6n4** · default | Four XY samples, no temporal smoothing. |
| g6speed · beta | Faster sample sorting, raw coordinates and pressure. |
| g5 | Six XY samples, no temporal smoothing. |
| p8 | Raw coordinates with pressure. |
| p9 | Pressure on demand. |
| p12 · experimental | Light temporal smoothing. |
| v10 | Earlier custom firmware. |
| stock | Factory image for the tested revision. |

On g6speed I measured 990.23 reports/s and a mean distance of 82.44 µm between consecutive reports at one fixed position. The browser jitter test uses a different metric. Results vary across the surface.

## If the update stops

If the chip check fails, stop and save the log. If writing has started, leave the tablet connected and record the last completed step. Include your OS, firmware string, USB IDs and the error when [reporting a problem](https://github.com/qwertyuiopftft/star03-hub/issues). Remove serial numbers first.

[Windows source and tests](tools/winusb/) · [Web flasher](site/) · [Hardware notes](HARDWARE_MAP.md) · [Changes](CHANGELOG.md)
