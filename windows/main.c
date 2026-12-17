#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hid.h"
#include <objbase.h>
#include <winusb.h>
#define TARGET L"USB\\VID_28BD&PID_1227&MI_00\\"
static void progress(int);
#define PROGRESS(x) progress(x)
#include <stdarg.h>
static char logText[16384];
static int readingBackup;
static void report(const char *fmt, ...) {
  if (readingBackup && strlen(logText) > 4096)
    return;
  size_t n = strlen(logText);
  if (n >= sizeof logText - 1)
    return;
  va_list args;
  va_start(args, fmt);
  vsnprintf(logText + n, sizeof logText - n, fmt, args);
  va_end(args);
}
static int exchange64(int, uint8_t *, uint8_t *);
#define STAR03_EXCHANGE exchange64
#define printf report
#include "protocol.h"
#undef printf
static WINUSB_INTERFACE_HANDLE usb;
static HANDLE handle;
static char usbError[96];
#include "transport.h"
static WCHAR checkedPath[512];
static int use_guid(GUID *g, const WCHAR *target) {
  HDEVINFO set = SetupDiGetClassDevsW(g, NULL, NULL,
                                      DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
  SP_DEVICE_INTERFACE_DATA iface = {.cbSize = sizeof iface};
  int used = 0;
  for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, NULL, g, i, &iface); i++) {
    SP_DEVINFO_DATA d = {.cbSize = sizeof d};
    WCHAR name[512];
    DWORD size = 0;
    SetupDiGetDeviceInterfaceDetailW(set, &iface, NULL, 0, &size, NULL);
    if (!size)
      continue;
    PSP_DEVICE_INTERFACE_DETAIL_DATA_W path = calloc(1, size);
    if (!path)
      break;
    path->cbSize = sizeof *path;
    if (SetupDiGetDeviceInterfaceDetailW(set, &iface, path, size, NULL, &d) &&
        SetupDiGetDeviceInstanceIdW(set, &d, name, 512, NULL) &&
        !_wcsicmp(name, target)) {
      // WinUsb_ReadPipe/WritePipe use explicit OVERLAPPED structures.
      HANDLE h = open_path(path->DevicePath, GENERIC_READ | GENERIC_WRITE,
                           FILE_FLAG_OVERLAPPED);
      if (h == INVALID_HANDLE_VALUE)
        report("Open error %lu\n", GetLastError());
      else {
        handle = h;
        used = 1;
      }
    }
    free(path);
    if (used)
      break;
  }
  SetupDiDestroyDeviceInfoList(set);
  return used;
}
static int open_dfu(void) {
  HDEVINFO set = SetupDiGetClassDevsW(NULL, L"USB", NULL,
                                      DIGCF_ALLCLASSES | DIGCF_PRESENT);
  SP_DEVINFO_DATA d = {.cbSize = sizeof d};
  WCHAR name[512], svc[128], list[2048] = {0};
  int found = 0;
  for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &d); i++) {
    if (!SetupDiGetDeviceInstanceIdW(set, &d, name, 512, NULL) ||
        _wcsnicmp(name, TARGET, wcslen(TARGET)))
      continue;
    found = 1;
    if (*checkedPath && _wcsicmp(checkedPath, name)) {
      snprintf(usbError, sizeof usbError,
               "USB port changed during verification.");
      break;
    }
    if (!SetupDiGetDeviceRegistryPropertyW(set, &d, SPDRP_SERVICE, NULL,
                                           (BYTE *)svc, sizeof svc, NULL) ||
        _wcsicmp(svc, L"WinUSB")) {
      snprintf(usbError, sizeof usbError,
               "WinUSB required on 28BD:1227 MI_00 only.");
      break;
    }
    usbError[0] = 0;
    HKEY key = SetupDiOpenDevRegKey(set, &d, DICS_FLAG_GLOBAL, 0, DIREG_DEV,
                                    KEY_QUERY_VALUE);
    if (key == INVALID_HANDLE_VALUE) {
      snprintf(usbError, sizeof usbError, "Cannot read WinUSB device key.");
      break;
    }
    DWORD size = sizeof list - 4;
    LONG rc = RegQueryValueExW(key, L"DeviceInterfaceGUIDs", 0, NULL,
                               (BYTE *)list, &size);
    if (rc) {
      size = sizeof list - 4;
      rc = RegQueryValueExW(key, L"DeviceInterfaceGUID", 0, NULL, (BYTE *)list,
                            &size);
    }
    RegCloseKey(key);
    if (rc) {
      snprintf(usbError, sizeof usbError, "No WinUSB interface GUID (%ld)", rc);
      break;
    }
    for (WCHAR *s = list; *s; s += wcslen(s) + 1) {
      GUID g;
      if (SUCCEEDED(CLSIDFromString(s, &g)) && use_guid(&g, name)) {
        wcscpy(checkedPath, name);
        found = 2;
        goto end;
      }
    }
    snprintf(usbError, sizeof usbError,
             "WinUSB path unavailable. Close other apps.");
    break;
  }
end:
  SetupDiDestroyDeviceInfoList(set);
  return found == 2;
}
// A non-null output requests DFU. C8 can stall while the tablet switches
// modes, so its return code alone cannot tell us whether the switch worked.
static int boardMismatch;
static int runtime(DWORD *entryError) {
  HidInfo devs[64];
  int n = enumerate(devs, 64), idx = -1;
  for (int i = 0; i < n; i++)
    if (devs[i].pid == PID_RUNTIME && devs[i].usage_page == 0xff0a &&
        devs[i].usage == 1) {
      if (idx >= 0)
        return -1;
      idx = i;
    }
  if (idx < 0)
    return 0;
  if (entryError) {
    HANDLE h = open_path(devs[idx].path, GENERIC_READ | GENERIC_WRITE,
                         FILE_FLAG_OVERLAPPED);
    if (h == INVALID_HANDLE_VALUE)
      return -1;
    wchar_t version[128] = {0};
    if (!read_board(h,version)) {
      boardMismatch = 1;
      CloseHandle(h);
      return -1;
    }
    wchar_t tmp[6] = {0};
    BOOL ok = HidD_GetIndexedString(h, 0xc8, tmp, sizeof tmp);
    *entryError = ok ? ERROR_SUCCESS : GetLastError();
    CloseHandle(h);
    report("Requested DFU via C8. Waiting for 28BD:1227 MI_00.\n");
  }
  return 1;
}
static int timeout_ms(ULONG ms) {
  return WinUsb_SetPipePolicy(usb, 1, PIPE_TRANSFER_TIMEOUT, sizeof ms, &ms) &&
         WinUsb_SetPipePolicy(usb, 0x81, PIPE_TRANSFER_TIMEOUT, sizeof ms, &ms);
}
static int start(void) {
  if (!WinUsb_Initialize(handle, &usb)) {
    report("Initialize error %lu\n", GetLastError());
    return 0;
  }
  USB_INTERFACE_DESCRIPTOR d;
  if (!WinUsb_QueryInterfaceSettings(usb, 0, &d) || d.bInterfaceNumber ||
      d.bInterfaceClass != 3 || d.bNumEndpoints != 2)
    return 0;
  unsigned mask = 0;
  for (int i = 0; i < 2; i++) {
    WINUSB_PIPE_INFORMATION p;
    if (!WinUsb_QueryPipe(usb, 0, i, &p) || p.MaximumPacketSize != 64 ||
        p.PipeType != UsbdPipeTypeInterrupt)
      return 0;
    mask |= p.PipeId == 1 ? 1 : p.PipeId == 0x81 ? 2 : 0;
  }
  if (mask != 3 || !timeout_ms(3000))
    return 0;
  Sleep(800);
  return probe_route() && timeout_ms(15000);
}
// Passive USB presence check. This does not open a HID or WinUSB handle.
static int tablet_count(int *mode) {
  HDEVINFO set = SetupDiGetClassDevsW(NULL, L"USB", NULL,
                                      DIGCF_ALLCLASSES | DIGCF_PRESENT);
  if (set == INVALID_HANDLE_VALUE)
    return 0;
  SP_DEVINFO_DATA d = {.cbSize = sizeof d};
  WCHAR name[512];
  int count = 0;
  for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &d); i++) {
    if (!SetupDiGetDeviceInstanceIdW(set, &d, name, 512, NULL))
      continue;
    const WCHAR *a = L"USB\\VID_28BD&PID_0907\\",
                *b = L"USB\\VID_28BD&PID_1227\\";
    int runtimeId = !_wcsnicmp(name, a, wcslen(a));
    if (runtimeId || !_wcsnicmp(name, b, wcslen(b))) {
      count++;
      if (mode)
        *mode = runtimeId ? 1 : 2;
    }
  }
  SetupDiDestroyDeviceInfoList(set);
  return count;
}
static int single_tablet(void) {
  int count = tablet_count(NULL);
  if (count != 1)
    report("Expected one tablet, found %d. Stopping.\n", count);
  return count == 1;
}
#include "tablet.h"
enum { W = 944, H = 608, READY, CHECK, REVIEW, WRITE, DONE, ERR, LINK };
static HWND win;
static int state = READY, slot = 0, pct = 0, oldcrc = -1, hover = -1,
           pressed = -1, copied = 0;
static double shown;
static int backupState, backupProgress = -1;
static volatile LONG cancelBackup;
static int restoreSelected;
static Image restoreImage;
static char restoreName[260];
static const Image *selected(void) {
  return restoreSelected ? &restoreImage : &profiles[slot];
}
static void clear_restore(void) {
  restoreSelected = 0;
  restoreImage = (Image){0};
  restoreName[0] = 0;
}
enum { ROW_TOP = 130, ROW_HEIGHT = 86 };
static const char *desc[] = {"Four XY samples, no smoothing",
                             "Fast raw XY with pressure"};
_Static_assert(NIMAGES == sizeof desc / sizeof desc[0],
               "Unexpected firmware list");
static const char *errorText;
#include "ui.inc"
static void release_device(void) {
  if (usb) {
    WinUsb_Free(usb);
    usb = NULL;
  }
  if (handle) {
    CloseHandle(handle);
    handle = NULL;
  }
}
static void progress(int p) { PostMessage(win, WM_APP + 1, p, 0); }
static int wait_dfu(DWORD entryError) {
  for (int i = 0; i < 40 && !handle; i++) {
    Sleep(350);
    open_dfu();
  }
  if (!handle) {
    errorText = "Could not open 28BD:1227 MI_00.";
    if (entryError && !usbError[0])
      snprintf(usbError, sizeof usbError,
               "C8 error %lu. Bootloader did not appear.", entryError);
    return 0;
  }
  if (entryError)
    report("C8 returned %lu. Mode switch confirmed by USB reconnect.\n",
           entryError);
  report("Opened 28BD:1227 MI_00. Checking WinUSB.\n");
  errorText = "WinUSB check failed before erase.";
  return single_tablet() && start();
}
static int reopen_checked(int wasRuntime) {
  // Even a one-byte DEVID query uses READ_CRC, which can reboot this DFU.
  // Release stale handles before acquiring the write session on the same port.
  release_device();
  Sleep(readingBackup ? 400 : 2200);
  for (int i = 0; i < 24; i++) {
    int ready = runtime(NULL);
    if (ready < 0)
      return 0;
    if (ready) {
      if (readingBackup)
        Sleep(180);
      report("Runtime returned after CRC. Requesting fresh DFU.\n");
      DWORD entryError = 0;
      return single_tablet() && runtime(&entryError) == 1 &&
             wait_dfu(entryError);
    }
    Sleep(250);
  }
  // A tablet with no valid app can only return to the bootloader.
  return !wasRuntime && single_tablet() && wait_dfu(0);
}
#include "backup_flow.h"
#include "restore.h"
static int restore_load_file(const WCHAR *path, Image *out, char *name,
                             size_t cap, char *err, size_t errcap) {
  HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (file == INVALID_HANDLE_VALUE) {
    snprintf(err, errcap, "Cannot open backup file.");
    return 0;
  }
  LARGE_INTEGER size;
  if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) {
    CloseHandle(file);
    snprintf(err, errcap, "Cannot read backup file.");
    return 0;
  }
  if (!size.QuadPart) {
    CloseHandle(file);
    return restore_fail(RESTORE_EMPTY, 0, 0, err, errcap);
  }
  if ((uint64_t)size.QuadPart > RESTORE_MAX_HEX) {
    CloseHandle(file);
    return restore_fail(RESTORE_BIG, 0, 0, err, errcap);
  }
  size_t len = (size_t)size.QuadPart;
  char *text = malloc(len + 1);
  if (!text) {
    CloseHandle(file);
    snprintf(err, errcap, "Not enough memory to read backup file.");
    return 0;
  }
  size_t got = 0;
  int ok = 1;
  while (got < len) {
    DWORD want = len - got > 0x100000u ? 0x100000u : (DWORD)(len - got), n = 0;
    if (!ReadFile(file, text + got, want, &n, NULL) || !n) {
      ok = 0;
      break;
    }
    got += n;
  }
  CloseHandle(file);
  if (!ok || got != len) {
    free(text);
    snprintf(err, errcap, "Could not read backup file.");
    return 0;
  }
  text[len] = 0;
  const WCHAR *base = path;
  for (const WCHAR *p = path; *p; p++)
    if (*p == L'/' || *p == L'\\')
      base = p + 1;
  int need = WideCharToMultiByte(CP_ACP, 0, base, -1, NULL, 0, NULL, NULL);
  char *converted = need > 0 ? malloc((size_t)need) : NULL;
  if (!converted ||
      !WideCharToMultiByte(CP_ACP, 0, base, -1, converted, need, NULL, NULL))
    snprintf(name, cap, "backup.hex");
  else
    snprintf(name, cap, "%s", converted);
  free(converted);
  int valid = parse_backup_hex(text, len, name, out, err, errcap);
  free(text);
  if (valid)
    out->name = name;
  return valid;
}
static void pick_restore(void) {
  WCHAR path[MAX_PATH] = {0};
  OPENFILENAMEW ofn = {0};
  ofn.lStructSize = sizeof ofn;
  ofn.hwndOwner = win;
  ofn.lpstrFilter =
      L"Intel HEX backups (*.hex)\0*.hex\0All files (*.*)\0*.*\0";
  ofn.lpstrFile = path;
  ofn.nMaxFile = (DWORD)(sizeof path / sizeof path[0]);
  WCHAR folder[MAX_PATH] = {0};
  if (SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_PERSONAL,NULL,0,folder)) &&
      wcslen(folder) < MAX_PATH-20) {
    wcscat(folder,L"\\Star03 Backups");
    if (GetFileAttributesW(folder) != INVALID_FILE_ATTRIBUTES)
      ofn.lpstrInitialDir = folder;
  }
  ofn.lpstrTitle = L"Choose HEX backup";
  ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
              OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
  if (!GetOpenFileNameW(&ofn)) {
    if (CommDlgExtendedError())
      MessageBoxA(win, "Could not open the file dialog.", "Backup rejected",
                  MB_OK | MB_ICONWARNING);
    return;
  }
  clear_restore();
  char err[256] = {0};
  if (!restore_load_file(path, &restoreImage, restoreName, sizeof restoreName,
                         err, sizeof err)) {
    clear_restore();
    if (!err[0])
      snprintf(err, sizeof err, "Backup validation failed.");
    char message[512];
    snprintf(message, sizeof message, "%s\n\nNo erase sent.", err);
    report("Backup rejected: %s No erase sent.\n", err);
    MessageBoxA(win, message, "Backup rejected", MB_OK | MB_ICONWARNING);
    repaint();
    return;
  }
  restoreImage.name = restoreName;
  restoreSelected = 1;
  report("Backup validated: %s (CRC %04X).\n", restoreName, restoreImage.crc);
  repaint();
}
static DWORD WINAPI worker(void *arg) {
  const Image *img = selected();
  int result = ERR;
  if (!arg) {
    boardMismatch = 0;
    destructive = 0;
    commandNumber = 0;
    usbError[0] = 0;
    if (restoreSelected)
      report("Star03 Hub x64 / USB 2 / restore %s %04X\n", restoreName,
             img->crc);
    else
      report("Star03 Hub x64 / USB 2 / %s %04X\n", img->name, img->crc);
    errorText = restoreSelected ? "Backup validation failed. No erase sent."
                                : "Image validation failed. No erase sent.";
    if (!plan_image(img))
      goto end;
    errorText = "Connect one tablet and close its driver.";
    if (!single_tablet())
      goto end;
    DWORD entryError = 0;
    int wasRuntime = runtime(&entryError);
    if (wasRuntime == 0) {
      errorText = "Connect the tablet in normal mode first.";
      goto end;
    }
    if (wasRuntime < 0 || !wait_dfu(entryError))
      goto end;
    PostMessage(win, WM_APP + 3, 1, 0);
    errorText = "Cannot verify the chip. No erase sent.";
    if (!identify())
      goto end;
    report("Chip ID verified.\n");
    PostMessage(win, WM_APP + 3, 2, 0);
    errorText = "Could not read current firmware CRC.";
    oldcrc = read_crc(BASE, SIZE);
    if (oldcrc < 0)
      goto end;
    report("Device CRC %04X. No erase sent.\n", oldcrc);
    errorText = "Cannot back up current firmware. No erase sent.";
    readingBackup = 1;
    backupState = backup_current(wasRuntime);
    readingBackup = 0;
    if (!backupState || InterlockedCompareExchange(&cancelBackup, 0, 0))
      goto end;
    PostMessage(win, WM_APP + 4, (WPARAM)-1, 0);
    PostMessage(win, WM_APP + 3, 3, 0);
    errorText = "Tablet did not reconnect after chip check.";
    if (!reopen_checked(wasRuntime))
      goto end;
    report("Fresh session ready. Awaiting confirmation.\n");
    result = REVIEW;
  } else {
    errorText = "Connection check failed before erase.";
    if (!backupState || !single_tablet() || !stable_status())
      goto end;
    errorText = "Installation stopped.";
    if (!single_tablet() || !install(img, oldcrc >= 0 && checkedPath[0]))
      goto end;
    progress(99);
    release_device();
    Sleep(3000);
    result = LINK;
    for (int i = 0; i < 30; i++) {
      if (runtime(NULL) == 1 && single_tablet()) {
        report("Tablet reconnected as 28BD:0907.\n");
        result = DONE;
        break;
      }
      Sleep(500);
    }
  }
end:
  if (boardMismatch)
    errorText = "Expected UG901_BPU1006_V11. Check the board.";
  if (InterlockedCompareExchange(&cancelBackup, 0, 0))
    errorText = "Backup cancelled. No erase sent.";
  if (result == ERR)
    report("%s %s\n%s\n", errorText, usbError,
           destructive ? "Erase attempted. Keep USB connected."
                       : "No erase sent.");
  if (result != REVIEW)
    release_device();
  PostMessage(win, WM_APP + 2, result, 0);
  return 0;
}
static void refresh_usb(void) {
  int mode = 0, count = tablet_count(&mode);
  if (count > 1)
    mode = 3;
  if (mode != linkMode) {
    linkMode = mode;
    repaint();
  }
}
static int hit(int x, int y) {
  if (y >= 7 && y < 41) {
    if (x >= 849 && x < 889)
      return MINI;
    if (x >= 891 && x < 935 && !busy())
      return EXIT_APP;
  }
  if (state == CHECK && backupProgress >= 0 && x >= 456 && x <= 904 &&
      y >= 515 && y <= 566)
    return ACTION;
  if (busy())
    return -1;
  if (state == READY && y >= 570 && y < 604 && x >= 700 && x <= 912)
    return RESTORE_LINK;
  if (state != READY && y >= 570 && y < 604 && x >= 790 && x <= 912)
    return COPY;
  if (x >= 456 && x <= 904 && y >= 515 && y <= 566) {
    if (state != READY)
      return ACTION;
    if (restoreSelected)
      return linkMode == 1 ? ACTION : -1;
    return linkMode == 1 ? ACTION : -1;
  }
  if (state != READY)
    return -1;
  if (x >= 340 && x < 385 && y >= 26 && y < 70)
    return REPLAY;
  if (x >= 456 && x <= 622 && y >= 570 && y < 604)
    return HELP;
  if (over_pad(x, y))
    return PAD;
  if (!restoreSelected && x >= 456 && x < 904 && y >= ROW_TOP &&
      y < ROW_TOP + (int)NIMAGES * ROW_HEIGHT &&
      (y - ROW_TOP) % ROW_HEIGHT < 76)
    return (y - ROW_TOP) / ROW_HEIGHT;
  return -1;
}
static void click(int h) {
  if (h == MINI) {
    ShowWindow(win, SW_MINIMIZE);
    return;
  }
  if (h == EXIT_APP) {
    SendMessage(win, WM_CLOSE, 0, 0);
    return;
  }
  if (h == ACTION && state == CHECK && backupProgress >= 0) {
    InterlockedExchange(&cancelBackup, 1);
    repaint();
    return;
  }
  if (state == WRITE || state == CHECK || h < 0)
    return;
  if (h == RESTORE_LINK) {
    if (restoreSelected)
      clear_restore();
    else
      pick_restore();
    repaint();
    return;
  }
  if (h == REPLAY) {
    restart_ink();
    return;
  }
  if (h == HELP) {
    help = !help;
    repaint();
    return;
  }
  if (h == COPY) {
    if (!OpenClipboard(win))
      return;
    HGLOBAL text = GlobalAlloc(GMEM_MOVEABLE, strlen(logText) + 1);
    char *dst = text ? GlobalLock(text) : NULL;
    if (dst) {
      strcpy(dst, logText);
      GlobalUnlock(text);
      if (EmptyClipboard() && SetClipboardData(CF_TEXT, text)) {
        copied = 1;
        SetTimer(win, COPY_TIMEOUT, 1800, NULL);
        text = NULL;
      }
    }
    if (text)
      GlobalFree(text);
    CloseClipboard();
    InvalidateRect(win, NULL, FALSE);
    return;
  }
  if (h == ACTION) {
    if (state == READY && linkMode != 1) {
      refresh_usb();
      return;
    }
    if (state != READY && state != REVIEW) {
      DestroyWindow(win);
      return;
    }
    int write = state == REVIEW;
    if (write) {
      char confirm[512];
      if (restoreSelected)
        snprintf(confirm, sizeof confirm,
                 "Erase the tablet and restore this backup?\n\n%s\nCRC "
                 "0x%04X\n\nKeep USB connected and the pen away.",
                 restoreName, selected()->crc);
      else
        snprintf(confirm, sizeof confirm,
                 "Replace the current firmware? Keep USB connected and the "
                 "pen away.");
      if (MessageBoxA(win, confirm,
                      restoreSelected ? "Confirm backup restore"
                                      : "Confirm firmware installation",
                      MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
        return;
    }
    copied = 0;
    checkStep = 0;
    points = 0;
    hover = -1;
    state = write ? WRITE : CHECK;
    HANDLE job =
        CreateThread(NULL, 0, worker, (void *)(intptr_t)write, 0, NULL);
    if (job)
      CloseHandle(job);
    else {
      errorText = "Could not start USB worker.";
      state = ERR;
    }
  } else if (state == READY && (unsigned)h < NIMAGES) {
    clear_restore();
    slot = h;
    restart_ink();
  }
  repaint();
}
static LRESULT CALLBACK wnd(HWND w, UINT m, WPARAM a, LPARAM b) {
  switch (m) {
  case WM_NCHITTEST: {
    POINT pt = {(short)LOWORD(b), (short)HIWORD(b)};
    ScreenToClient(w, &pt);
    return pt.y < 52 && hit(pt.x, pt.y) < 0 ? HTCAPTION : HTCLIENT;
  }
  case WM_NCLBUTTONDBLCLK:
    return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC dst = BeginPaint(w, &ps);
    draw();
    present(dst);
    EndPaint(w, &ps);
    return 0;
  }
  case WM_DEVICECHANGE:
    SetTimer(w, USB_REFRESH, 180, NULL);
    return TRUE;
  case WM_MOUSELEAVE:
    hover = -1;
    repaint();
    return 0;
  case WM_SETCURSOR:
    if (LOWORD(b) == HTCLIENT) {
      POINT cursor;
      GetCursorPos(&cursor);
      ScreenToClient(w, &cursor);
      int h = hit(cursor.x, cursor.y);
      SetCursor(h == PAD ? NULL
                         : LoadCursor(NULL, h >= 0 ? IDC_HAND : IDC_ARROW));
      return TRUE;
    }
    break;
  case WM_MOUSEMOVE: {
    TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, w, 0};
    TrackMouseEvent(&track);
    int x = (short)LOWORD(b), y = (short)HIWORD(b), h = hit(x, y);
    if (h == PAD) {
      nibX = x;
      nibY = y;
      if (pressed == PAD)
        sketch_point(x, y);
    }
    if (hover != h || h == PAD) {
      hover = h;
      repaint();
    }
    if (pressed == PAD)
      SetCursor(h == PAD ? NULL : LoadCursor(NULL, IDC_ARROW));
    return 0;
  }
  case WM_LBUTTONDOWN:

    pressed = hit(LOWORD(b), HIWORD(b));
    if (pressed == PAD) {
      nibX = LOWORD(b);
      nibY = HIWORD(b);
      points = 0;
      replay = 1;
      sketch_point((int)nibX, (int)nibY);
    }
    SetCapture(w);
    repaint();
    return 0;
  case WM_CAPTURECHANGED:
    pressed = -1;
    repaint();
    return 0;
  case WM_LBUTTONUP: {
    int h = pressed;
    ReleaseCapture();
    if (h >= 0 && h == hit(LOWORD(b), HIWORD(b)))
      click(h);
    return 0;
  }
  case WM_KEYDOWN:
    if (!busy() && a == VK_RETURN && !(b & (1 << 30)))
      click(ACTION);
    if (a == VK_ESCAPE)
      SendMessage(w, WM_CLOSE, 0, 0);
    if (state == READY) {
      if (a == VK_TAB || a == VK_DOWN || a == VK_UP || a == VK_LEFT ||
          a == VK_RIGHT)
        click((slot + 1) % NIMAGES);
      if (a == VK_SPACE)
        click(REPLAY);
      if (a == VK_F1)
        click(HELP);
    }
    return 0;
  case WM_APP + 1:
    if (pct != (int)a) {
      pct = (int)a;
      if (!animate)
        shown = pct;
      repaint();
    }
    return 0;
  case WM_TIMER:
    if (a == FRAME_TICK)
      tick();
    if (a == USB_REFRESH) {
      KillTimer(w, USB_REFRESH);
      refresh_usb();
    }
    if (a == COPY_TIMEOUT) {
      KillTimer(w, COPY_TIMEOUT);
      copied = 0;
      repaint();
    }
    return 0;
  case WM_APP + 2:
    state = (int)a;
    refresh_usb();
    repaint();
    return 0;
  case WM_APP + 4:
    backupProgress = (int)a;
    repaint();
    return 0;
  case WM_APP + 3:
    checkStep = (int)a;
    repaint();
    return 0;
  case WM_CLOSE:
    if (state != WRITE && state != CHECK)
      DestroyWindow(w);
    return 0;
  case WM_DESTROY:
    release_device();
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProc(w, m, a, b);
}
#ifdef CAPTURE
static void capture(int idx) {
  HDC c = CreateCompatibleDC(NULL);
  BITMAPINFO bi = {0};
  bi.bmiHeader.biSize = 40;
  bi.bmiHeader.biWidth = W;
  bi.bmiHeader.biHeight = H;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void *pixels;
  HBITMAP bmp = CreateDIBSection(c, &bi, DIB_RGB_COLORS, &pixels, NULL, 0);
  HGDIOBJ prev = SelectObject(c, bmp);
  pick = slot;
  linkMode = state == READY || state == DONE ? 1 : 2;
  draw();
  present(c);
  GdiFlush();
  BITMAPFILEHEADER bf = {0};
  bf.bfType = 0x4d42;
  bf.bfOffBits = 54;
  bf.bfSize = 54 + W * H * 4;
  char path[64];
  snprintf(path, sizeof path, "frames/%03d.bmp", idx);
  FILE *f = fopen(path, "wb");
  fwrite(&bf, 14, 1, f);
  fwrite(&bi, 40, 1, f);
  fwrite(pixels, 4, W * H, f);
  fclose(f);
  SelectObject(c, prev);
  DeleteObject(bmp);
  DeleteDC(c);
}
int main(void) {
  oldcrc = 0xD265;
  capture(0);
  slot = 1;
  capture(1);
  hover = 4;
  capture(2);
  hover = -1;
  state = CHECK;
  capture(3);
  state = REVIEW;
  capture(4);
  state = WRITE;
  for (pct = 0; pct < 100; pct++) {
    shown = pct;
    capture(5 + pct);
  }
  state = DONE;
  capture(105);
  return 0;
}
#else
int WINAPI WinMain(HINSTANCE app, HINSTANCE prior, LPSTR args, int show) {
  (void)prior;
  (void)args;
  SetProcessDPIAware();
  WNDCLASSA cl = {0};
  cl.hInstance = app;
  cl.lpfnWndProc = wnd;
  cl.lpszClassName = "Star03Hub";
  cl.hCursor = LoadCursor(NULL, IDC_ARROW);
  if (!RegisterClassA(&cl))
    return 1;
  RECT area = {0, 0, GetSystemMetrics(SM_CXSCREEN),
               GetSystemMetrics(SM_CYSCREEN)};
  SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
  win = CreateWindowExA(
      WS_EX_APPWINDOW, cl.lpszClassName, "Star03 HUB",
      WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, (area.left + area.right - W) / 2,
      (area.top + area.bottom - H) / 2, W, H, NULL, NULL, app, NULL);
  if (!win)
    return 1;
  BOOL effects = TRUE;
  SystemParametersInfoA(SPI_GETCLIENTAREAANIMATION, 0, &effects, 0);
  animate = effects;
  refresh_usb();
  restart_ink();
  ShowWindow(win, show);
  MSG msg;
  while (GetMessage(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  return 0;
}
#endif
