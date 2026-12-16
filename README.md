![Star03 Hub](windows/docs/banner.png)

[Windows x64](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Hub-x64-beta.exe?v=055) · [Linux installer](https://star03-hub.akmoy44.workers.dev/) · [45-second guide](https://star03-hub.akmoy44.workers.dev/#setup-video) · [Русский](README_RU.md)

Star03 Hub installs raw pen firmware on the XP-Pen Star 03 V2. Choose **g6n4** for four XY samples without temporal smoothing or **g6speed** for faster raw XY with pressure.

**Check the revision first.** The target is UG901_BPU1006_V11 with PIC32MX230F128H A2 (0x26A02053). Check the board on the UGEE M708 V2 and other rebrands. A matching name or USB ID alone is insufficient.

## Install

1. Connect one tablet, close tablet drivers and move the pen at least 5 cm away.
2. On Windows, use WinUSB only for bootloader interface 28BD:1227 MI_00. Keep HID on 28BD:0907. On Linux, open the installer in Chromium and grant USB access.
3. Select a profile and choose **Check tablet**. Keep USB connected through restarts. The first backup can take over an hour. Keep your computer awake.
4. Review the chip ID and profile before confirming installation. Restart your driver once the tablet reconnects.

## Your backup

Before replacing the current firmware, Hub saves the 100 KiB application as Intel HEX and checks its CRC. It skips the backup when it recognizes g6n4 or g6speed. If the firmware has already been changed, Hub cannot recover a previous factory image.

- Windows saves a new file in **Documents / Star03 Backups**.
- Linux downloads the file and keeps a copy in the current browser on this site. Keep the downloaded file separately. Browser data can be cleared.

Keep each backup with its original tablet. It excludes the bootloader. If the backup fails, installation stops before erase. If writing stops after erase, leave USB connected and save the log.

[Report an issue](https://github.com/qwertyuiopftft/star03-hub/issues) · [Windows source](windows/) · [Web source](site/)
