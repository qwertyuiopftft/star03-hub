#include "protocol.h"
#include <assert.h>
static const Image *img;
static uint8_t buf[256], resp[64];
static int escape, len, erased, finalized, fault;
static size_t pos;
static int send64(uint8_t *p) {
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
        assert(!erased);
        erased = 1;
        break;
      case 3:
        assert(erased);
        assert(pos + len - 3 <= img->size);
        assert(!memcmp(buf + 1, img->data + pos, len - 3));
        pos += len - 3;
        break;
      case 4: {
        uint32_t addr, n;
        memcpy(&addr, buf + 1, 4);
        memcpy(&n, buf + 5, 4);
        uint16_t c;
        if (addr == BASE) {
          assert(n == SIZE);
          c = erased ? img->crc : 0x7777;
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
  if (fault == 4 && erased)
    p[1] ^= 1;
  return 64;
}
int main(void) {
  uint8_t status[64] = {1, 16, 1, 16, 1, 2, 67, 36, 4}, r[64];
  assert(decode(status, 64, 1, r) == 2 && r[0] == 1 && r[1] == 2);
  for (size_t i = 0; i < NIMAGES; i++)
    for (fault = 0; fault <= 4; fault++) {
      img = &profiles[i];
      pos = erased = finalized = 0;
      int ok = install(img, 0x7777);
      assert(ok == (fault == 0) && finalized == ok && erased == (fault != 1));
    }
  puts("PASS: 6 images, 30 cases");
}
