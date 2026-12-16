#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VENDOR_ID 0x28BD
#define PID_RUNTIME 0x0907
#define PID_DFU 0x1227
#define REPORT_BYTES 64

typedef struct {
  wchar_t path[MAX_PATH];
  USHORT vid, pid;
  USHORT input_len, output_len, feature_len;
  USAGE usage_page, usage;
} HidInfo;
static HANDLE open_path(const wchar_t *path, DWORD access, DWORD flags) {
  return CreateFileW(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                     OPEN_EXISTING, flags, NULL);
}

static BOOL read_caps(HANDLE h, HidInfo *info) {
  PHIDP_PREPARSED_DATA pp = NULL;
  if (!HidD_GetPreparsedData(h, &pp))
    return FALSE;
  HIDP_CAPS caps;
  NTSTATUS st = HidP_GetCaps(pp, &caps);
  HidD_FreePreparsedData(pp);
  if (st != HIDP_STATUS_SUCCESS)
    return FALSE;
  info->input_len = caps.InputReportByteLength;
  info->output_len = caps.OutputReportByteLength;
  info->feature_len = caps.FeatureReportByteLength;
  info->usage_page = caps.UsagePage;
  info->usage = caps.Usage;
  return TRUE;
}

static int enumerate(HidInfo *out, int max) {
  GUID guid;
  HidD_GetHidGuid(&guid);
  HDEVINFO set = SetupDiGetClassDevsW(&guid, NULL, NULL,
                                      DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
  if (set == INVALID_HANDLE_VALUE)
    return -1;
  int count = 0;
  for (DWORD i = 0; count < max; i++) {
    SP_DEVICE_INTERFACE_DATA did = {0};
    did.cbSize = sizeof(did);
    if (!SetupDiEnumDeviceInterfaces(set, NULL, &guid, i, &did)) {
      if (GetLastError() == ERROR_NO_MORE_ITEMS)
        break;
      continue;
    }
    DWORD needed = 0;
    SetupDiGetDeviceInterfaceDetailW(set, &did, NULL, 0, &needed, NULL);
    if (needed < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
      continue;
    SP_DEVICE_INTERFACE_DETAIL_DATA_W *detail =
        (SP_DEVICE_INTERFACE_DETAIL_DATA_W *)malloc(needed);
    if (!detail)
      break;
    detail->cbSize = sizeof(*detail);
    if (!SetupDiGetDeviceInterfaceDetailW(set, &did, detail, needed, NULL,
                                          NULL)) {
      free(detail);
      continue;
    }
    HANDLE h = open_path(detail->DevicePath, 0, 0);
    if (h != INVALID_HANDLE_VALUE) {
      HIDD_ATTRIBUTES attrs = {0};
      attrs.Size = sizeof(attrs);
      HidInfo info = {0};
      if (HidD_GetAttributes(h, &attrs) && attrs.VendorID == VENDOR_ID &&
          (attrs.ProductID == PID_RUNTIME || attrs.ProductID == PID_DFU) &&
          read_caps(h, &info)) {
        wcsncpy(info.path, detail->DevicePath, MAX_PATH - 1);
        info.vid = attrs.VendorID;
        info.pid = attrs.ProductID;
        out[count++] = info;
      }
      CloseHandle(h);
    }
    free(detail);
  }
  SetupDiDestroyDeviceInfoList(set);
  return count;
}
#include <objbase.h>
#include <winusb.h>
#define TARGET L"USB\\VID_28BD&PID_1227&MI_00\\"
static void progress(int);
#define PROGRESS(x) progress(x)
#include <stdarg.h>
static char logText[16384];
static void report(const char *fmt, ...) {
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
static int runtime(int enter) {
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
  if (enter) {
    HANDLE h = open_path(devs[idx].path, GENERIC_READ | GENERIC_WRITE,
                         FILE_FLAG_OVERLAPPED);
    if (h == INVALID_HANDLE_VALUE)
      return -1;
    wchar_t tmp[6] = {0};
    BOOL ok = HidD_GetIndexedString(h, 0xc8, tmp, sizeof tmp);
    report("DFU request C8 result=%d error=%lu. Checking USB enumeration.\n",
           ok, ok ? 0 : GetLastError());
    CloseHandle(h);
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
static int single_tablet(void) {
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
    if (!_wcsnicmp(name, a, wcslen(a)) || !_wcsnicmp(name, b, wcslen(b)))
      count++;
  }
  SetupDiDestroyDeviceInfoList(set);
  if (count != 1)
    report("Expected one tablet, found %d. Stopping.\n", count);
  return count == 1;
}
#include "tablet.h"
enum { W = 944, H = 608, READY, CHECK, REVIEW, WRITE, DONE, ERR, LINK };
static HWND win;
static int state = READY, slot = 0, tab = 0, pct = 0, oldcrc = -1, hover = -1,
           pressed = -1, copied = 0;
static double shown;
static const int order[] = {6, 1, 7, 0, 2, 3, 4, 5};
static const char *desc[] = {"Four XY samples, no smoothing",
                             "Faster sorting, no smoothing",
                             "Six XY samples, no smoothing",
                             "Raw coordinates with pressure",
                             "Pressure on demand",
                             "Light smoothing",
                             "Earlier custom firmware",
                             "Factory image for this revision"};
static const char *titles[] = {
    "g6n4", "g6speed   /   Beta",     "g5",  "p8",
    "p9",   "p12   /   Experimental", "v10", "Stock"};
static const char *errorText;
static const Image *selected(void) { return &profiles[order[slot]]; }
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
static int wait_dfu(void) {
  for (int i = 0; i < 40 && !handle; i++) {
    Sleep(350);
    open_dfu();
  }
  if (!handle) {
    errorText = "Waiting for 28BD:1227 MI_00 timed out.";
    return 0;
  }
  errorText = "WinUSB check failed before erase.";
  return single_tablet() && start();
}
static int reopen_checked(int wasRuntime) {
  // Even a one-byte DEVID query uses READ_CRC, which can reboot this DFU.
  // Release stale handles before acquiring the write session on the same port.
  release_device();
  Sleep(2200);
  for (int i = 0; i < 24; i++) {
    int ready = runtime(0);
    if (ready < 0)
      return 0;
    if (ready) {
      report("Runtime returned after CRC. Requesting fresh DFU.\n");
      return single_tablet() && runtime(1) == 1 && wait_dfu();
    }
    Sleep(250);
  }
  // A tablet with no valid app can only return to the bootloader.
  return !wasRuntime && single_tablet() && wait_dfu();
}
static DWORD WINAPI worker(void *arg) {
  const Image *img = selected();
  int result = ERR;
  if (!arg) {
    destructive = 0;
    commandNumber = 0;
    usbError[0] = 0;
    report("Star03 Hub x64 / USB 2 / %s %04X\n", img->name, img->crc);
    errorText = "Image validation failed. No erase sent.";
    if (!plan_image(img))
      goto end;
    errorText = "Connect one tablet and close its driver.";
    if (!single_tablet())
      goto end;
    int wasRuntime = runtime(1);
    if (wasRuntime < 0 || !wait_dfu())
      goto end;
    errorText = "Cannot verify the chip. No erase sent.";
    if (!identify())
      goto end;
    report("Chip ID verified.\n");
    errorText = "Could not read current firmware CRC.";
    oldcrc = read_crc(BASE, SIZE);
    if (oldcrc < 0)
      goto end;
    report("Device CRC %04X. No erase sent.\n", oldcrc);
    errorText = "Tablet did not reconnect after chip check.";
    if (!reopen_checked(wasRuntime))
      goto end;
    report("Fresh session ready. Awaiting confirmation.\n");
    result = REVIEW;
  } else {
    errorText = "Connection check failed before erase.";
    if (!single_tablet() || !stable_status())
      goto end;
    errorText = "Installation stopped.";
    if (!single_tablet() || !install(img, oldcrc >= 0 && checkedPath[0]))
      goto end;
    progress(99);
    release_device();
    Sleep(3000);
    result = LINK;
    for (int i = 0; i < 30; i++) {
      if (runtime(0) == 1 && single_tablet()) {
        result = DONE;
        break;
      }
      Sleep(500);
    }
  }
end:
  if (result == ERR)
    report("%s %s\n%s\n", errorText, usbError,
           destructive ? "Erase attempted. Keep USB connected."
                       : "No erase sent.");
  if (result != REVIEW)
    release_device();
  PostMessage(win, WM_APP + 2, result, 0);
  return 0;
}
static int hit(int x, int y) {
  if (y >= 7 && y < 41) {
    if (x >= 849 && x < 889)
      return 7;
    if (x >= 891 && x < 935)
      return 8;
  }
  if ((state == ERR || state == LINK || state == DONE || state == REVIEW) &&
      y >= 570 && y < 604 && x >= 790 && x <= 912)
    return 9;
  if (x >= 456 && x <= 904 && y >= 515 && y <= 566)
    return 4;
  if (state != READY || x < 447 || x > 913)
    return -1;
  if (y >= 78 && y < 117 && x < 760)
    return x < 600 ? 5 : 6;
  if (y >= 130 && y < 426)
    return (y - 130) / 74;
  return -1;
}
static void click(int h) {
  if (h == 7) {
    ShowWindow(win, SW_MINIMIZE);
    return;
  }
  if (h == 8) {
    SendMessage(win, WM_CLOSE, 0, 0);
    return;
  }
  if (state == WRITE || state == CHECK || h < 0)
    return;
  if (h == 9) {
    if (!OpenClipboard(win))
      return;
    HGLOBAL text = GlobalAlloc(GMEM_MOVEABLE, strlen(logText) + 1);
    char *dst = text ? GlobalLock(text) : NULL;
    if (dst) {
      strcpy(dst, logText);
      GlobalUnlock(text);
      if (EmptyClipboard() && SetClipboardData(CF_TEXT, text)) {
        copied = 1;
        text = NULL;
      }
    }
    if (text)
      GlobalFree(text);
    CloseClipboard();
    InvalidateRect(win, NULL, FALSE);
    return;
  }
  if (h == 4) {
    if (state != READY && state != REVIEW) {
      DestroyWindow(win);
      return;
    }
    int write = state == REVIEW;
    if (write &&
        MessageBoxA(win,
                    "Replace the current firmware? Keep USB connected and the "
                    "pen away.",
                    "Confirm firmware installation",
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
      return;
    copied = 0;
    state = write ? WRITE : CHECK;
    HANDLE job =
        CreateThread(NULL, 0, worker, (void *)(intptr_t)write, 0, NULL);
    if (job)
      CloseHandle(job);
    else {
      errorText = "Could not start USB worker.";
      state = ERR;
    }
  } else if (state == READY) {
    if (h >= 5) {
      tab = h - 5;
      slot = 4 * tab;
    } else
      slot = 4 * tab + h;
  }
  InvalidateRect(win, NULL, FALSE);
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
    HDC dst = BeginPaint(w, &ps), c = CreateCompatibleDC(dst);
    HBITMAP map = CreateCompatibleBitmap(dst, W, H);
    HGDIOBJ prev = SelectObject(c, map);
    draw(c);
    BitBlt(dst, 0, 0, W, H, c, 0, 0, SRCCOPY);
    SelectObject(c, prev);
    DeleteObject(map);
    DeleteDC(c);
    EndPaint(w, &ps);
    return 0;
  }
  case WM_MOUSELEAVE:
    hover = -1;
    InvalidateRect(w, NULL, FALSE);
    return 0;
  case WM_MOUSEMOVE: {
    TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, w, 0};
    TrackMouseEvent(&track);
    int h = hit(LOWORD(b), HIWORD(b));
    if (hover != h) {
      hover = h;
      InvalidateRect(w, NULL, FALSE);
    }
    SetCursor(LoadCursor(NULL, h >= 0 ? IDC_HAND : IDC_ARROW));
    return 0;
  }
  case WM_LBUTTONDOWN:
    pressed = hit(LOWORD(b), HIWORD(b));
    SetCapture(w);
    return 0;
  case WM_CAPTURECHANGED:
    pressed = -1;
    return 0;
  case WM_LBUTTONUP: {
    int h = pressed;
    ReleaseCapture();
    if (h == hit(LOWORD(b), HIWORD(b)))
      click(h);
  }
    return 0;
  case WM_KEYDOWN:
    if (a == VK_RETURN && !(b & (1 << 30)))
      click(4);
    if (a == VK_ESCAPE)
      SendMessage(w, WM_CLOSE, 0, 0);
    if (state == READY) {
      if (a == VK_TAB)
        click(5 + !tab);
      if (a == VK_DOWN || a == VK_UP)
        click((slot + (a == VK_DOWN ? 1 : 3)) % 4);
    }
    return 0;
  case WM_APP + 1:
    if (shown >= pct)
      SetTimer(w, 1, 16, NULL);
    pct = (int)a;
    return 0;
  case WM_TIMER:
    shown += (pct - shown) * 0.32;
    if (pct - shown < 0.05) {
      shown = pct;
      KillTimer(w, 1);
    }
    InvalidateRect(w, NULL, FALSE);
    return 0;
  case WM_APP + 2:
    state = (int)a;
    InvalidateRect(w, NULL, FALSE);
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
  draw(c);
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
  ShowWindow(win, show);
  MSG msg;
  while (GetMessage(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  return 0;
}
#endif
