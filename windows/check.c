// Standalone, read-only compatibility report for users without WinUSB.
// Only queries USB strings 4 and 5. No DFU entry or firmware transport linked.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include "hid.h"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR args, int show) {
  HidInfo devices[64];
  int n = enumerate(devices, 64), index = -1, count = 0, dfu = 0;
  unsigned pid = 0;
  for (int i = 0; i < n; i++) {
    HidInfo *d = devices + i;
    if (d->pid == PID_DFU)
      dfu = 1;
    pid = d->pid;
    if (d->usage_page == 0xff0a && d->usage == 1) {
      index = i;
      count++;
    }
  }
  const WCHAR *title = L"Star03 / M708 V2   |   USB revision check";
  WCHAR report[920] = {0}, version[128] = {0}, build[128] = {0};
  const WCHAR *result = L"No tablet found. Connect one tablet directly by USB.";
  int match = 0;
  if (n < 0)
    result = L"Unable to enumerate HID devices.";
  else if (count > 1)
    result = L"More than one tablet found. Connect just one.";
  else if (dfu)
    result = L"Bootloader detected. Check in normal pen mode.";
  else if (count == 1) {
    HidInfo *d = devices + index;
    pid = d->pid;
    if (pid == PID_RUNTIME) {
      HANDLE h = open_path(d->path, 0, 0);
      if (h != INVALID_HANDLE_VALUE) {
        match = read_board(h, version);
        HidD_GetIndexedString(h, 5, build, 254);
        CloseHandle(h);
      }
      result = match ? L"Firmware ID matches UG901_BPU1006_V11.\nHub still "
                       L"needs to check the chip before installation."
               : version[0]
                   ? L"Different firmware revision. Do not install."
                   : L"Firmware ID unavailable. Close the driver and repeat.";
    } else
      result = L"Different USB product. Do not install.";
  } else if (n)
    result = L"No matching tablet HID interface. Do not install.";
  WCHAR ids[32] = L"unavailable";
  if (pid && count < 2)
    swprintf(ids, 32, L"28BD:%04X", pid);
  swprintf(
      report, 920,
      L"XP-Pen Star 03 V2 / UGEE M708 V2\n\nUSB    %ls\nFirmware    %ls\nBuild "
      L"   %ls\n\n%ls\n\nRead only. Press Ctrl+C to copy this report.",
      ids, version[0] ? version : L"unavailable",
      build[0] ? build : L"unavailable", result);
  MessageBoxW(NULL, report, title,
              MB_OK | (match ? MB_ICONINFORMATION : MB_ICONWARNING));
  return match ? 0 : 1;
}
