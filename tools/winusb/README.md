# Star03 WinUSB beta

This standalone x64 console build targets one specific Windows setup. The normal tablet uses HID. The bootloader needs WinUSB on 28BD:1227 MI_00 with interrupt endpoints 01 and 81. The program does not install drivers. Keep other tablets disconnected and close tablet drivers.

Build with `bash tools/winusb/build.sh` on Linux with Node, a C compiler and Zig. The executable in `build/winusb` embeds the six website images. Run it, select a profile, lift the pen 5 cm and type CHECK. The tablet may restart into DFU. Cancelling at the second prompt leaves it there. Only typing the displayed FLASH phrase authorizes an update. Keep USB connected throughout. If an error occurs after erase, save the output and leave the tablet connected for recovery.

The v3 diagnostic received a valid status reply on one device. The next diagnostic failed on OUT. The underlying cause remains unknown. Only the initial status request is retried. The test harness simulates the protocol and cannot establish USB reliability or bootloader behavior. A physical Windows flash has not been verified.
