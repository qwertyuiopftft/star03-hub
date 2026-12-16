#include "backup.h"
#include "save.h"

// READ_CRC starts a short reset timer. A new session always checks the device
// and the previous word before reading the next span. Nothing here can erase.
static int backup_current(int wasRuntime) {
  static uint8_t data[SIZE];
  init_words();
  int hub = hub_image(oldcrc);
  if (hub < 0)
    return 0;
  if (hub) {
    report("Installed Hub profile identified. No factory image is present.\n");
    return 1;
  }
  report("Reading %u bytes of application firmware. No erase sent.\n", SIZE);
  unsigned offset = 0, retries = 0;
  PostMessage(win, WM_APP + 4, 0, 0);
  while (offset < SIZE) {
    if (InterlockedCompareExchange(&cancelBackup, 0, 0))
      return 0;
    if (!reopen_checked(wasRuntime))
      return 0;
    ULONGLONG deadline = GetTickCount64() + 125;
    if (!identify())
      return 0;
    uint8_t overlap[2];
    if (offset && (!read_pair(offset - 2, overlap) ||
                   memcmp(overlap, data + offset - 2, 2)))
      return 0;
    unsigned begin = offset;
    while (offset < SIZE && offset - begin < 120 &&
           GetTickCount64() < deadline) {
      if (!read_pair(offset, data + offset))
        break;
      offset += 2;
    }
    if (offset == begin) {
      if (++retries > 2)
        return 0;
    } else
      retries = 0;
    PostMessage(win, WM_APP + 4, offset, 0);
  }
  if (InterlockedCompareExchange(&cancelBackup, 0, 0) ||
      crc16(data, SIZE) != oldcrc)
    return 0;
  if (!reopen_checked(wasRuntime) || !identify() ||
      read_crc(BASE, SIZE) != oldcrc)
    return 0;
  errorText = "Cannot save in Documents / Star03 Backups.";
  if (!save_backup(data, oldcrc))
    return 0;
  report("Saved and verified HEX in Documents / Star03 Backups. CRC %04X.\n",
         oldcrc);
  return 2;
}
