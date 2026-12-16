// Offline reader with the same XMODEM response as IC-901.
#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif
#define STAR03_EXCHANGE fake_usb
#include <stdint.h>
#include <assert.h>
static int fake_usb(int cmd, uint8_t *data, uint8_t *out);
#include "protocol.h"
#include "backup.h"
#ifdef _WIN32
#include "save.h"
#endif
static uint8_t original[SIZE], copy[SIZE];
static int fail;
static int fake_usb(int cmd, uint8_t *data, uint8_t *out) {
  uint8_t q[64] = {0};
  assert(cmd == 4);
  assert(decode(data, 64, cmd, q) == 8);
  uint32_t addr, len;
  memcpy(&addr, q, 4);
  memcpy(&len, q + 4, 4);
  assert(len == 2 && addr >= BASE && addr <= BASE + SIZE - 2);
  if (fail)
    return -1;
  unsigned crc = crc16(original + addr - BASE, 2);
  uint8_t reply[] = {4, crc, crc >> 8};
  return (int)encode_frame(out, reply, 3);
}
int main(void) {
  init_words();
  for (unsigned i = 0; i < 65536; i++) {
    uint8_t pair[] = {i, i >> 8};
    assert(wordByCrc[crc16(pair, 2)] == i);
  }
  for (unsigned i = 0; i < NIMAGES; i++) {
    unsigned used = 0;
    const Image *p = profiles + i;
    for (unsigned j = 0; j < p->size; j += p->data[j] + 5) {
      if (!p->data[j + 3]) {
        memcpy(original + used, p->data + j + 4, p->data[j]);
        used += p->data[j];
      }
    }
    assert(used == SIZE && hub_image(p->crc) == 1);
    memset(original, 0xff, SIZE);
    assert(hub_image(p->crc) == 0);
  }
  for (unsigned i = 0; i < SIZE; i++)
    original[i] = (i * 31u) ^ (i >> 7);
  for (unsigned i = 0; i < SIZE; i += 2)
    assert(read_pair(i, copy + i));
  assert(!memcmp(original, copy, SIZE));
  assert(!read_pair(SIZE - 1, copy));
  static char hex[BACKUP_BYTES];
  assert(app_hex(copy, hex) == sizeof hex);
  assert(!memcmp(hex, ":020000041D00DD\n", 16));
  assert(!memcmp(hex + sizeof hex - 12, ":00000001FF\n", 12));
  fail = 1;
  assert(hub_image(0x4bac) < 0 && !read_pair(0, copy));
#if defined(_WIN32) && defined(TEST_DISK)
  assert(!save_backup(copy, crc16(copy, SIZE) ^ 1));
  assert(save_backup(copy, crc16(copy, SIZE)));
  printf("Windows disk readback OK\n");
#else
  assert(fwrite(hex, 1, sizeof hex, stdout) == sizeof hex);
#endif
  fprintf(stderr, "PASS: 65536 pairs, both profile markers, full application "
                  "and failed reads\n");
}
