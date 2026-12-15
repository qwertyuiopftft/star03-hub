#!/bin/bash
set -eu
cd "$(dirname "$0")"
node generate.cjs >images.h
cc -O2 test.c -o test
./test >test.log
tail -1 test.log
flags=(-target x86_64-windows-gnu -Os -s main.c -lwinusb -lsetupapi -lhid -lole32 -ladvapi32 -lgdi32 -luser32)
zig cc "${flags[@]}" -Wl,--subsystem,windows -o Star03-Hub.exe
if [[ "${1:-}" == video ]]; then
 mkdir -p frames
 zig cc "${flags[@]}" -DCAPTURE -o capture.exe
 WINEDEBUG=-all wine capture.exe
fi
