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

#define BOARD_ID L"UG901_BPU1006_V11"
static int read_board(HANDLE h, wchar_t version[128]) {
  return HidD_GetIndexedString(h, 4, version, 254) &&
         !wcscmp(version, BOARD_ID);
}
