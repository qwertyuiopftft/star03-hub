![Star03 Hub](windows/docs/banner.png)

[Windows x64](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Hub-x64.exe?v=056) · [Linux installer](https://star03-hub.akmoy44.workers.dev/) · [Revision checker](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Check.exe?v=056) · [45-second guide](https://star03-hub.akmoy44.workers.dev/#setup-video) · [Русский](README_RU.md)

Star03 Hub installs firmware on compatible XP-Pen Star 03 V2 and UGEE M708 V2 tablets. **g6n4** takes four XY samples per report. **g6speed** prioritizes fast XY with pressure. Neither applies temporal smoothing.

## Check your tablet

Both models can appear as `28BD:0907`. Check the firmware ID and the chip before installing.

1. Connect one tablet in normal pen mode. On Windows, run **Star03 Check** and press Ctrl+C to copy the report. It reads USB strings without switching modes or installing drivers. In Chromium on Linux, open **Which tablets are compatible?** and select **Read USB revision**.
2. The firmware ID must match **UG901_BPU1006_V11**. Hub checks the PIC32MX230F128H A2 chip ID **0x26A02053** in the bootloader. Stop if either ID differs or cannot be read.

## Install

1. Close tablet drivers, lift the pen at least 5 cm and keep the computer awake.
2. On Windows, use WinUSB only for bootloader interface `28BD:1227 MI_00`. Keep HID on `28BD:0907`. On Linux, grant access to **TABLET** whenever Chromium asks during reconnection.
3. Choose a profile and select **Check tablet**. Hub saves the current application before erasing. Review the chip ID and target CRC, then confirm installation. Keep USB connected until the tablet returns to pen mode. Restart the driver.

## Restore your backup

Use a file from **this tablet**. Start in normal pen mode.

- **Windows** — click **Restore backup…**, select the HEX from **Documents / Star03 Backups** and check the filename and CRC.
- **Linux** — choose **Restore** from the browser’s saved backups or **Choose HEX backup…** to import the downloaded file. Keep a copy outside the browser.

Select **Restore backup**, review the checks and confirm. Hub verifies the written CRC. If writing stops after erase, leave USB connected and save the log. This flow requires a working pen mode for revision checks.

## What the HEX contains

Hub saves the 100 KiB application, excluding the bootloader. For D265 it reads changed words from the tablet, reuses unchanged bytes from g6n4, then checks 50 blocks, the full CRC and the reconstructed image’s SHA-256. Other builds use a full read that can take over an hour. A backup error stops installation before erase.

If Hub recognizes g6n4 or g6speed, it skips the backup. Installing a different profile cannot recover an earlier factory image. Keep the original HEX for each tablet separately.

[Report an issue](https://github.com/qwertyuiopftft/star03-hub/issues) · [Windows source](windows/) · [Web source](site/)
