// Write to a unique partial file, flush and read it back before publication.
// Never overwrite an earlier backup, even if a device has no USB serial.
static int save_backup(const uint8_t *app, unsigned crc) {
  static char hex[BACKUP_BYTES];
  WCHAR folder[MAX_PATH], name[MAX_PATH], tmp[MAX_PATH];
  if (crc16(app, SIZE) != crc || app_hex(app, hex) != sizeof hex)
    return 0;
  if (FAILED(SHGetFolderPathW(NULL, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, NULL, 0,
                              folder)) ||
      wcslen(folder) > MAX_PATH - 100)
    return 0;
  wcscat(folder, L"\\Star03 Backups");
  if (!CreateDirectoryW(folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    return 0;
  SYSTEMTIME tm;
  GetSystemTime(&tm);
  swprintf(name, MAX_PATH,
           L"%ls\\Star03-UG901-%04X-%04u%02u%02u-%02u%02u%02u-%03u.hex", folder,
           crc, tm.wYear, tm.wMonth, tm.wDay, tm.wHour, tm.wMinute, tm.wSecond,
           tm.wMilliseconds);
  swprintf(tmp, MAX_PATH, L"%ls.part", name);
  HANDLE h = CreateFileW(tmp, GENERIC_WRITE | GENERIC_READ, 0, NULL, CREATE_NEW,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE)
    return 0;
  DWORD n;
  int valid = WriteFile(h, hex, sizeof hex, &n, NULL) && n == sizeof hex &&
              FlushFileBuffers(h) &&
              SetFilePointer(h, 0, NULL, FILE_BEGIN) == 0;
  for (unsigned i = 0; valid && i < sizeof hex;) {
    char buf[4096];
    DWORD want = sizeof hex - i;
    if (want > sizeof buf)
      want = sizeof buf;
    valid = ReadFile(h, buf, want, &n, NULL) && n == want &&
            !memcmp(hex + i, buf, n);
    i += want;
  }
  if (!CloseHandle(h) || !valid ||
      !MoveFileExW(tmp, name, MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(tmp);
    return 0;
  }
  return 1;
}
