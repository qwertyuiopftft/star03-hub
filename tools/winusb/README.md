# Star03 HUB for Windows x64

[Download the beta](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Hub-x64-beta.exe) · [Installation and compatibility](../../README.md)

The app uses HID to request bootloader mode, then WinUSB on 28BD:1227 MI_00. Leave the runtime HID interfaces alone. The app does not install drivers. Checking the tablet can leave it in bootloader mode if you cancel. Writing requires the separate **Install firmware** confirmation.

## Build from the repository

- Windows with Node.js and Zig on PATH — run `tools\winusb\build-windows.cmd`.
- Linux with Node.js, Zig and a C compiler — run `bash tools/winusb/build.sh`.

Both builds generate the embedded image table from [the web catalog](../../site/firmware/manifest.json), run the protocol tests and produce `tools/winusb/Star03-Hub.exe`. The executable runs without Node.js or Python. See [SHA256SUMS.txt](../../site/downloads/SHA256SUMS.txt) for the hosted binary.

## Test coverage

Run `node tools/test_hub.cjs` from the repository root for browser image validation and simulated chip checks. The native build runs eight simulated cases per image. The optional Linux command `bash tools/winusb/build.sh video` uses Wine to capture simulated screens without opening USB.

A Windows diagnostic received a valid STATUS reply. Another run failed with OUT error 31. The cause remains unknown. The simulated tests cannot verify physical WinUSB transfers.
