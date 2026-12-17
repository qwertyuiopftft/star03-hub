@echo off
cd /d "%~dp0"
node generate.cjs > images.h || exit /b 1
zig cc -target x86_64-windows-gnu -O2 test.c -o test.exe || exit /b 1
test.exe > test.log || exit /b 1
findstr PASS test.log || exit /b 1
zig cc -target x86_64-windows-gnu -O2 test_backup.c -o test_backup.exe || exit /b 1
test_backup.exe > NUL || exit /b 1
zig cc -target x86_64-windows-gnu -std=gnu23 -Os -s check.c -lsetupapi -lhid -luser32 -Wl,--subsystem,windows -o Star03-Check.exe || exit /b 1
zig cc -target x86_64-windows-gnu -std=gnu23 -Os -s main.c -lwinusb -lsetupapi -lhid -lole32 -ladvapi32 -lgdi32 -luser32 -lshell32 -lcomdlg32 -lbcrypt -Wl,--subsystem,windows -o Star03-Hub.exe
