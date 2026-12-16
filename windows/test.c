#include "protocol.h"
#include <assert.h>
static const Image *img;
static uint8_t buf[256], resp[64];
static int reset_pending;
static int escape, len, erased, finalized, fault;
static size_t pos;
static uint8_t flash[SIZE];
static unsigned page, used, commands, fragments;
static void write_records(const uint8_t *r, size_t n) {
  while (n) {
    assert(n >= 5 && r[0] + 5u <= n);
    unsigned size = r[0] + 5, addr = r[1] * 256u + r[2];
    uint8_t sum = 0;
    for (unsigned j = 0; j < size; j++)
      sum += r[j];
    assert(!sum);
    if (r[3] == 4) {
      assert(size == 7);
      page = (r[4] * 256u + r[5]) << 16;
    } else if (r[3] == 0) {
      assert(page + addr == 0x1d006000u + used && used + r[0] <= SIZE);
      memcpy(flash + used, r + 4, r[0]);
      used += r[0];
    } else
      assert(r[3] == 1 && used == SIZE);
    r += size;
    n -= size;
  }
}
static int send64(uint8_t *p) {
  if (len) {
    fragments++;
    if (fault == 5)
      return 0;
  }
  for (int i = 0; i < 64; i++) {
    unsigned x = p[i];
    if (!escape && x == 1) {
      assert(!len);
      continue;
    }
    if (!escape && x == 16) {
      escape = 1;
      continue;
    }
    if (!escape && x == 4) {
      assert(len >= 3 &&
             crc16(buf, len - 2) == (buf[len - 2] | buf[len - 1] << 8));
      uint8_t reply[] = {buf[0], 0, 0};
      int size = 1;
      switch (buf[0]) {
      case 2:
        assert(!erased && !reset_pending);
        erased = 1;
        memset(flash, 255, SIZE);
        used = page = 0;
        break;
      case 3:
        assert(erased);
        assert(pos + len - 3 <= img->size);
        assert(!memcmp(buf + 1, img->data + pos, len - 3));
        write_records(buf + 1, len - 3);
        commands++;
        pos += len - 3;
        break;
      case 4: {
        reset_pending = 1;
        uint32_t addr, n;
        memcpy(&addr, buf + 1, 4);
        memcpy(&n, buf + 5, 4);
        uint16_t c;
        if (addr == BASE) {
          assert(n == SIZE);
          c = erased ? crc16(flash, SIZE) : 0x7777;
          if (erased && fault == 2)
            c ^= 1;
        } else {
          uint8_t id[] = {0x53, 0x20, 0xa0, 0x26};
          assert(n == 1 && addr - 0xbf80f220u < 4);
          c = crc16(id + (addr - 0xbf80f220u), 1);
          if (fault == 1)
            c ^= 1;
        }
        reply[1] = c;
        reply[2] = c >> 8;
        size = 3;
        break;
      }
      case 5:
        assert(pos == img->size);
        finalized++;
        break;
      default:
        assert(0);
      }
      encode_frame(resp, reply, size);
      len = 0;
      return !(fault == 3 && pos);
    }
    escape = 0;
    assert(len < 256);
    buf[len++] = x;
  }
  return 1;
}
static int receive64(uint8_t *p) {
  memcpy(p, resp, 64);
  if (fault == 6 && pos)
    return -1;
  if (fault == 7 && pos)
    return 2;
  if (fault == 4 && erased)
    p[1] ^= 1;
  return 64;
}
int main(void) {
  uint8_t status[64] = {1, 16, 1, 16, 1, 2, 67, 36, 4}, r[64];
  assert(decode(status, 64, 1, r) == 2 && r[0] == 1 && r[1] == 2);
  for (size_t i = 0; i < NIMAGES; i++)
    for (fault = 0; fault <= 7; fault++) {
      img = &profiles[i];
      pos = erased = finalized = 0;
      len = escape = commands = fragments = 0;
      int checked = identify() && read_crc(BASE, SIZE) == 0x7777;
      assert(reset_pending);
      reset_pending = 0; // Reconnect to a fresh DFU session.
      int ok = install(img, checked);
      assert(fragments == 0);
      if (!fault)
        printf("Model %s commands=%u continuation_reports=%u\n", img->name,
               commands, fragments);
      assert(ok == (!fault || (fault == 5 && !fragments)) && finalized == ok &&
             erased == (fault != 1));
      if (fault == 6 || fault == 7)
        assert(commands == 1);
    }
  printf("PASS: %zu images, %zu cases\n", NIMAGES, NIMAGES * 8);
}
