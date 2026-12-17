#!/bin/bash
set -eu
cd "$(dirname "$0")"
node generate.cjs >images.h
cc -O2 test.c -o test
./test >test.log
tail -1 test.log
test_backup="$(mktemp)"
trap 'rm -- "$test_backup"' EXIT
cc -O2 test_backup.c -o "$test_backup"
"$test_backup" >/dev/null
zig cc -target x86_64-windows-gnu -std=gnu23 -Os -s check.c -lsetupapi -lhid -luser32 -Wl,--subsystem,windows -o Star03-Check.exe
flags=(-target x86_64-windows-gnu -std=gnu23 -Os -s main.c -lwinusb -lsetupapi -lhid -lole32 -ladvapi32 -lgdi32 -luser32 -lshell32 -lcomdlg32 -lbcrypt)
zig cc "${flags[@]}" -Wl,--subsystem,windows -o Star03-Hub.exe
if [[ "${1:-}" == video ]]; then
 mkdir -p frames
 zig cc "${flags[@]}" -DCAPTURE -o capture.exe
 WINEDEBUG=-all wine capture.exe
fi
