#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <stdint.h>
#include <stdio.h>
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
#include "protocol.h"
static WINUSB_INTERFACE_HANDLE usb;
static HANDLE handle;
static int send64(uint8_t *data) {
  ULONG n = 0;
  if (!WinUsb_WritePipe(usb, 1, data, 64, &n, NULL)) {
    printf("OUT error %lu\n", GetLastError());
    return 0;
  }
  if (n != 64) {
    printf("Short OUT %lu/64\n", n);
    return 0;
  }
  Sleep(1);
  return 1;
}
static int receive64(uint8_t *data) {
  ULONG n = 0;
  if (!WinUsb_ReadPipe(usb, 0x81, data, 64, &n, NULL)) {
    printf("IN error %lu\n", GetLastError());
    return -1;
  }
  return n;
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
  HDEVINFO set = SetupDiGetClassDevsW(NULL, L"USB", NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
  if (set == INVALID_HANDLE_VALUE) return 0;
  SP_DEVINFO_DATA d = {.cbSize = sizeof d};
  WCHAR name[512];
  int count = 0;
  for (DWORD i=0; SetupDiEnumDeviceInfo(set,i,&d);i++) {
    if (!SetupDiGetDeviceInstanceIdW(set,&d,name,512,NULL)) continue;
    const WCHAR *a = L"USB\\VID_28BD&PID_0907\\", *b = L"USB\\VID_28BD&PID_1227\\";
    if (!_wcsnicmp(name,a,wcslen(a)) || !_wcsnicmp(name,b,wcslen(b))) count++;
  }
  SetupDiDestroyDeviceInfoList(set);
  if(count!=1) printf("Expected one tablet, found %d. Stopping.\n",count);
  return count==1;
}
static int run(void) {
  char line[64], confirm[64];
  puts("STAR03 HUB   /   Windows x64   /   WinUSB beta\n\nOnly one Star 03 V2 "
       "should be connected. Close tablet drivers.\nLift the pen 5 cm and keep "
       "USB connected until reboot.\nRequires WinUSB on DFU MI_00. This build "
       "has not been tested on hardware.");
  for (size_t i = 0; i < NIMAGES; i++)
    printf("  %zu  %-10s  CRC %04X\n", i + 1, profiles[i].name,
           profiles[i].crc);
  puts("Choose a profile to check. Press Enter to quit.");
  if (!fgets(line, sizeof line, stdin) || line[0] < '1' ||
      line[0] > '0' + (int)NIMAGES || line[1] != '\n')
    return 1;
  const Image *img = &profiles[line[0] - '1'];
  if (!check_image(img)) {
    puts("Invalid embedded image");
    return 1;
  }
  printf("Type CHECK to enter the bootloader for %s. No firmware writes yet.\n",
         img->name);
  if (!fgets(line, sizeof line, stdin) || strcmp(line, "CHECK\n"))
    return 1;
  if (!single_tablet() || runtime(1) < 0)
    return 1;
  for (int i = 0; i < 40 && !handle; i++) {
    Sleep(350);
    open_dfu();
  }
  if (!handle || !start() || !identify()) {
    puts("Device check failed. No erase sent.");
    return 1;
  }
  int old = read_crc(BASE, SIZE);
  if (old < 0) {
    puts("Cannot read current CRC. No erase sent.");
    return 1;
  }
  printf("Chip 0x26A02053 verified. Current CRC %04X.\n", old);
  snprintf(confirm, sizeof confirm, "FLASH %s\n", img->name);
  printf("Interrupted writes may require recovery. Type %s", confirm);
  puts("to install, or press Enter to cancel and stay in DFU.");
  if (!fgets(line, sizeof line, stdin) || strcmp(line, confirm))
    return 1;
  if (!single_tablet() || !install(img, old)) {
    puts("Update not confirmed. Keep USB connected. Do not force reboot.");
    return 1;
  }
  WinUsb_Free(usb);
  usb = NULL;
  CloseHandle(handle);
  handle = NULL;
  Sleep(3000);
  for (int i = 0; i < 30; i++) {
    if (runtime(0) == 1) {
      puts("CRC verified and tablet reconnected.");
      return 0;
    }
    Sleep(500);
  }
  puts("CRC matched but runtime reconnect not confirmed.");
  return 1;
}
int main(void) {
  setbuf(stdout, NULL);
  int rc = run();
  if (usb)
    WinUsb_Free(usb);
  if (handle)
    CloseHandle(handle);
  puts("Press Enter to close.");
  getchar();
  return rc;
}
