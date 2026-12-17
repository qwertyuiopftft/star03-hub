#include "backup.h"
#include "save.h"

#include <bcrypt.h>
// Rebuild only the known D265 application. The original instructions are
// read from this tablet, never stored in the offset list.
static int stock_hash_ok(uint8_t *data) {
  BCRYPT_ALG_HANDLE alg;
  UCHAR sum[32];
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0))
    return 0;
  int ok = !BCryptHash(alg, NULL, 0, data, SIZE, sum, sizeof sum) &&
           !memcmp(sum, d265_hash, sizeof sum);
  BCryptCloseAlgorithmProvider(alg, 0);
  return ok;
}
static int copy_known(uint8_t *dst, int wasRuntime) {
  const Image *source = &profiles[0];
  if (source->crc != 0x4bac || !check_image(source))
    return -1;
  unsigned pos = 0;
  for (size_t i = 0; i < source->size; i += source->data[i] + 5) {
    if (source->data[i + 3] == 0) {
      memcpy(dst + pos, source->data + i + 4, 16);
      pos += 16;
    }
  }
  memset(dst + 0x15800, 0xff, 0x176d8 - 0x15800);
  enum {
    BLOCK = 2048,
    PAIRS = sizeof d265_words / sizeof *d265_words,
    TOTAL = PAIRS + SIZE / BLOCK
  };
  unsigned step = 0, stalled = 0;
  ULONGLONG start = GetTickCount64();
  while (step < TOTAL) {
    if (InterlockedCompareExchange(&cancelBackup, 0, 0) ||
        !reopen_checked(wasRuntime))
      return -1;
    ULONGLONG deadline = GetTickCount64() + 125;
    if (!identify())
      return -1;
    unsigned begin = step;
    while (step < TOTAL && step - begin < 48 && GetTickCount64() < deadline) {
      if (step < PAIRS) {
        unsigned at = d265_words[step];
        if (!read_pair(at, dst + at))
          break;
      } else {
        unsigned at = (step - PAIRS) * BLOCK;
        int value = read_crc(BASE + at, BLOCK);
        if (value < 0)
          break;
        if (value != crc16(dst + at, BLOCK))
          return 0;
      }
      step++;
    }
    if (step != begin)
      stalled = 0;
    else if (++stalled > 2)
      return -1;
    PostMessage(win, WM_APP + 4, step * SIZE / TOTAL, 0);
  }
  if (!stock_hash_ok(dst))
    return 0;
  report("D265 SHA-256 and %u blocks matched in %llu ms.\n", SIZE / BLOCK,
         GetTickCount64() - start);
  return 1;
}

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
  if (oldcrc == 0xd265) {
    int fast = copy_known(data, wasRuntime);
    if (fast < 0)
      return 0;
    if (fast)
      offset = SIZE;
    else {
      report("Different application. Switching to full read.\n");
      PostMessage(win, WM_APP + 4, 0, 0);
    }
  }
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
  if (!matches_revision(data)) {
    errorText = "Saved HEX has a different revision. No erase sent.";
    return 0;
  }
  return 2;
}
