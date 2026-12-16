# Star03 HUB for Windows x64

[Download for Windows x64](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Hub-x64-beta.exe) · [Installation and backups](../README.md)

The app uses HID to request bootloader mode, then WinUSB on 28BD:1227 MI_00. Leave the runtime HID interfaces alone. The app does not install drivers. Checking the tablet can leave it in bootloader mode if you cancel. Writing requires the separate **Install firmware** confirmation.

## Using the window

The USB indicator follows the tablet when it enters and leaves the bootloader. **WinUSB setup** opens driver instructions. When the selected CRC matches the tablet, the button says **Reinstall firmware**. Confirming still erases and rewrites the firmware.

Use the arrow keys to switch profiles. Drag across the illustrated tablet to sketch with the mouse. The replay button or Space redraws the sample. During installation the pen follows write progress. The illustration does not measure pen input.

In the log, a C8 return code of 31 can occur during a successful mode change. Look for the subsequent USB reconnect and STATUS replies. An **OUT error 31** refers to a failed transfer. Keep the tablet connected and save the log.

## Build from the repository

Use a Zig toolchain with C23 `#embed` support. The build embeds `tablet.bmp` and `stylus.bmp`. To redraw the layers on Linux, install Cairo and Fira Sans, then compile and run `art.c` from this folder as described in that file.

- Windows with Node.js and Zig on PATH — run `windows\build-windows.cmd`.
- Linux with Node.js, Zig and a C compiler — run `bash windows/build.sh`.

Both builds generate the embedded image table from [the web catalog](../site/firmware/manifest.json), run the protocol tests and produce `windows/Star03-Hub.exe`. The executable runs without Node.js or Python. See [SHA256SUMS.txt](../site/downloads/SHA256SUMS.txt) for the hosted binary.

If an update stops, click **Copy log**. Include the failing command and USB error code in your issue.
