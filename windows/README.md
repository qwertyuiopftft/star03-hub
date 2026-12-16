# Star03 HUB for Windows x64

[Download the beta](https://star03-hub.akmoy44.workers.dev/downloads/Star03-Hub-x64-beta.exe) · [Installation and compatibility](../README.md)

The app uses HID to request bootloader mode, then WinUSB on 28BD:1227 MI_00. Leave the runtime HID interfaces alone. The app does not install drivers. Checking the tablet can leave it in bootloader mode if you cancel. Writing requires the separate **Install firmware** confirmation.

## Build from the repository

- Windows with Node.js and Zig on PATH — run `windows\build-windows.cmd`.
- Linux with Node.js, Zig and a C compiler — run `bash windows/build.sh`.

Both builds generate the embedded image table from [the web catalog](../site/firmware/manifest.json), run the protocol tests and produce `windows/Star03-Hub.exe`. The executable runs without Node.js or Python. See [SHA256SUMS.txt](../site/downloads/SHA256SUMS.txt) for the hosted binary.

## Test coverage

Run `node site/tools/test_hub.cjs` from the repository root for browser image validation and simulated chip checks. The native build runs eight simulated cases per image. The optional Linux command `bash windows/build.sh video` uses Wine to capture simulated screens without opening USB.

On the tested Star 03 V2, READ_CRC triggers a delayed restart even when used to check the chip ID. The app releases the probe handle, waits for the restart and opens a new DFU session on the same USB port before it offers installation.

The g6speed test under Wine used a Linux HID bridge. The tablet accepted 3,200 reports and returned CRC 0xE4A6. Native Windows WinUSB still needs a hardware test. If error 31 appears, click **Copy log** and note which command failed.
