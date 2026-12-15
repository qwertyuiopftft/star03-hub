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
#define STAR03_DELAY_MS(ms) Sleep(ms)
#include "protocol.h"
static WINUSB_INTERFACE_HANDLE usb;
static HANDLE handle;
static char usbError[96];
static int pipe_transfer(UCHAR pipe, uint8_t *data, ULONG length,
                         ULONG *transferred, BOOL output) {
  OVERLAPPED overlapped = {0};
  overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
  if (!overlapped.hEvent) {
    printf("CreateEvent error %lu\n", GetLastError());
    return 0;
  }

  BOOL started =
      output ? WinUsb_WritePipe(usb, pipe, data, length, NULL, &overlapped)
             : WinUsb_ReadPipe(usb, pipe, data, length, NULL, &overlapped);
  DWORD error = started ? ERROR_SUCCESS : GetLastError();
  BOOL ok = started;
  if (started || error == ERROR_IO_PENDING) {
    ok = WinUsb_GetOverlappedResult(usb, &overlapped, transferred, TRUE);
    if (!ok)
      error = GetLastError();
  }

  CloseHandle(overlapped.hEvent);
  if (!ok)
    printf("%s error %lu\n", output ? "OUT" : "IN", error);
  if (!ok)
    snprintf(usbError, sizeof usbError, "WinUSB %s error %lu",
             output ? "OUT" : "IN", error);
  else
    usbError[0] = 0;
  return ok;
}

static int send64(uint8_t *data) {
  ULONG n = 0;
  if (!pipe_transfer(1, data, 64, &n, TRUE)) {
    return 0;
  }
  if (n != 64) {
    printf("Short OUT %lu/64\n", n);
    snprintf(usbError, sizeof usbError, "Short OUT %lu of 64 bytes", n);
    return 0;
  }
  // The DFU bootloader can stall if consecutive interrupt reports are
  // queued at the endpoint's 1 ms polling interval.
  Sleep(10);
  return 1;
}
static int receive64(uint8_t *data) {
  for (int attempt = 0; attempt < 4; attempt++) {
    ULONG n = 0;
    if (pipe_transfer(0x81, data, 64, &n, FALSE))
      return (int)n;
    if (attempt < 3) {
      puts("Retrying IN after USB pipe reset...");
      WinUsb_ResetPipe(usb, 0x81);
      Sleep(100);
    }
  }
  return -1;
}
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
        printf("Open error %lu\n", GetLastError());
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
    if (!SetupDiGetDeviceRegistryPropertyW(set, &d, SPDRP_SERVICE, NULL,
                                           (BYTE *)svc, sizeof svc, NULL) ||
        _wcsicmp(svc, L"WinUSB")) {
      puts("MI_00 is not WinUSB");
      break;
    }
    puts("28BD:1227 MI_00 WinUSB present");
    HKEY key = SetupDiOpenDevRegKey(set, &d, DICS_FLAG_GLOBAL, 0, DIREG_DEV,
                                    KEY_QUERY_VALUE);
    if (key == INVALID_HANDLE_VALUE) {
      puts("No device key");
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
      printf("No interface GUID (%ld)\n", rc);
      break;
    }
    for (WCHAR *s = list; *s; s += wcslen(s) + 1) {
      GUID g;
      if (SUCCEEDED(CLSIDFromString(s, &g)) && use_guid(&g, name)) {
        found = 2;
        goto end;
      }
    }
    puts("No matching WinUSB path");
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
    HidD_GetIndexedString(h, 0xc8, tmp, sizeof tmp);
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
    printf("Initialize error %lu\n", GetLastError());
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
  for (int i = 0; i < 3; i++) {
    uint8_t r[64];
    if (transaction(1, NULL, 0, r) == 2) {
      printf("Status %u/%u\n", r[0], r[1]);
      return r[0] == 1 && r[1] == 2 && timeout_ms(15000);
    }
    if (i < 2) {
      puts("Retrying status after USB pipe reset...");
      WinUsb_ResetPipe(usb, 1);
      WinUsb_ResetPipe(usb, 0x81);
      WinUsb_FlushPipe(usb, 0x81);
      Sleep(900);
    }
  }
  return 0;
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
    printf("Expected one tablet, found %d. Stopping.\n", count);
  return count == 1;
}
#include "tablet.h"
enum { W = 944, H = 608, READY, CHECK, REVIEW, WRITE, DONE, ERR, LINK };
static HWND win;
static int state = READY, slot = 0, tab = 0, pct = 0, oldcrc = -1, hover = -1,
           focus = 0;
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
static DWORD WINAPI worker(void *arg) {
  const Image *img = selected();
  int result = ERR;
  if (!arg) {
    errorText = "Image validation failed. No erase sent.";
    if (!plan_image(img))
      goto end;
    errorText = "Connect one tablet and close its driver.";
    if (!single_tablet() || runtime(1) < 0)
      goto end;
    for (int i = 0; i < 40 && !handle; i++) {
      Sleep(350);
      open_dfu();
    }
    errorText = "No WinUSB connection. No erase sent.";
    if (!handle || !start())
      goto end;
    errorText = "Cannot verify the chip. No erase sent.";
    if (!identify())
      goto end;
    oldcrc = read_crc(BASE, SIZE);
    if (oldcrc < 0)
      goto end;
    result = REVIEW;
  } else {
    errorText = "Installation unconfirmed. Recovery may be needed.";
    if (!single_tablet() || !install(img, oldcrc))
      goto end;
    progress(99);
    release_device();
    Sleep(3000);
    result = LINK;
    for (int i = 0; i < 30; i++) {
      if (runtime(0) == 1) {
        result = DONE;
        break;
      }
      Sleep(500);
    }
  }
end:
  if (result != REVIEW)
    release_device();
  PostMessage(win, WM_APP + 2, result, 0);
  return 0;
}
static int hit(int x,int y){if(x>=456&&x<=904&&y>=515&&y<=566)return 4;if(state!=READY||x<447||x>913)return -1;if(y>=78&&y<117&&x<760)return x<600?5:6;if(y>=130&&y<426)return (y-130)/74;return -1;}
static void click(int h) {
  if (state == WRITE || state == CHECK || h < 0)
    return;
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
  case WM_MOUSEMOVE: {
    int h = hit(LOWORD(b), HIWORD(b));
    if (hover != h) {
      hover = h;
      InvalidateRect(w, NULL, FALSE);
    }
    SetCursor(LoadCursor(NULL, h >= 0 ? IDC_HAND : IDC_ARROW));
    return 0;
  }
  case WM_LBUTTONUP:
    click(hit(LOWORD(b), HIWORD(b)));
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
    pct = (int)a;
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
  for (pct = 0; pct < 100; pct++)
    capture(5 + pct);
  state = DONE;
  capture(105);
  return 0;
}
#else
int WINAPI WinMain(HINSTANCE app, HINSTANCE prior, LPSTR args, int show) {
  WNDCLASSA cl = {0};
  cl.hInstance = app;
  cl.lpfnWndProc = wnd;
  cl.lpszClassName = "Star03Hub";
  cl.hCursor = LoadCursor(NULL, IDC_ARROW);
  if (!RegisterClassA(&cl))
    return 1;
  DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT r = {0, 0, W, H};
  AdjustWindowRect(&r, style, FALSE);
  win = CreateWindowA(cl.lpszClassName, "Star03 HUB", style, CW_USEDEFAULT,
                      CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL,
                      NULL, app, NULL);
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
