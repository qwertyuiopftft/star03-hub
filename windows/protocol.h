#ifndef PROGRESS
#define PROGRESS(x) ((void)0)
#endif
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct {
  const char *name;
  const uint8_t *data;
  size_t size;
  uint16_t crc;
} Image;
#include "images.h"
#define NIMAGES (sizeof profiles / sizeof profiles[0])
#define BASE 0x9d006000u
#define SIZE 0x19000u
static uint16_t crc16(const uint8_t *data, size_t n) {
  uint16_t crc = 0;
  for (size_t i = 0; i < n; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (int bit = 0; bit < 8; bit++)
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021)
                           : (uint16_t)(crc << 1);
  }
  return crc;
}

static size_t encode_frame(uint8_t *out, const uint8_t *body, size_t n) {
  uint8_t tmp[256];
  if (n + 2 > sizeof(tmp))
    return 0;
  memcpy(tmp, body, n);
  uint16_t crc = crc16(body, n);
  tmp[n] = (uint8_t)(crc & 0xff);
  tmp[n + 1] = (uint8_t)(crc >> 8);
  size_t o = 0;
  out[o++] = 0x01;
  for (size_t i = 0; i < n + 2; i++) {
    if (tmp[i] == 0x01 || tmp[i] == 0x04 || tmp[i] == 0x10)
      out[o++] = 0x10;
    out[o++] = tmp[i];
  }
  out[o++] = 0x04;
  return o;
}

static int decode(const uint8_t *buf, int n, uint8_t op, uint8_t *payload) {
  uint8_t b[64];
  int k = 0;
  if (!n || n > 64 || buf[0] != 1)
    return -1;
  for (int i = 1; i < n; i++) {
    if (buf[i] == 4) {
      if (k < 3 || b[0] != op || crc16(b, k - 2) != (b[k - 2] | b[k - 1] << 8))
        return -1;
      memcpy(payload, b + 1, k - 3);
      return k - 3;
    }
    if (buf[i] == 16 && ++i >= n)
      return -1;
    b[k++] = buf[i];
  }
  return -1;
}
static int check_image(const Image *img) {
  static uint8_t bin[SIZE];
  unsigned high = 0, pos = 0;
  for (size_t i = 0; i < img->size;) {
    const uint8_t *r = img->data + i;
    unsigned len = r[0] + 5;
    if (len > img->size - i)
      return 0;
    uint8_t sum = 0;
    for (unsigned j = 0; j < len; j++)
      sum += r[j];
    if (sum)
      return 0;
    i += len;
    unsigned addr = (r[1] << 8) | r[2];
    if (r[3] == 4 && len == 7 && !addr)
      high = ((unsigned)r[4] << 24) | ((unsigned)r[5] << 16);
    else if (r[3] == 0 && len == 21 && pos + 16 <= SIZE &&
             high + addr == BASE - 0x80000000u + pos) {
      memcpy(bin + pos, r + 4, 16);
      pos += 16;
    } else if (r[3] == 1 && len == 5 && !addr && i == img->size && pos == SIZE)
      return crc16(bin, SIZE) == img->crc;
    else
      return 0;
  }
  return 0;
}
#ifndef STAR03_EXCHANGE
static int send64(uint8_t *data);
static int receive64(uint8_t *data);
#endif
// Include escaping and both checksum bytes in the report budget.
static size_t next_chunk(const Image *img, size_t pos) {
  uint8_t body[232] = {3}, frame[576];
  size_t end = pos;
  while (end < img->size) {
    size_t next = end + img->data[end] + 5;
    if (next > img->size || next - pos > 231)
      break;
    memcpy(body + 1, img->data + pos, next - pos);
    if (encode_frame(frame, body, next - pos + 1) > 64)
      break;
    end = next;
  }
  return end;
}
static int plan_image(const Image *img) {
  if (!check_image(img))
    return 0;
  for (size_t pos = 0; pos < img->size;) {
    size_t end = next_chunk(img, pos);
    if (end <= pos)
      return 0;
    pos = end;
  }
  return 1;
}
static int transaction(int cmd, const uint8_t *data, size_t len,
                       uint8_t *reply) {
  uint8_t body[232], wire[576] = {0}, buf[64];
  if (len > 231)
    return -1;
  body[0] = cmd;
  if (len)
    memcpy(body + 1, data, len);
  size_t total = encode_frame(wire, body, len + 1);
  if (!total || total > 64)
    return -1;
#ifdef STAR03_EXCHANGE
  int n = STAR03_EXCHANGE(cmd, wire, buf);
  if (cmd == 5)
    return n;
#else
  if (!send64(wire))
    return -1;
  if (cmd == 5)
    return 0;
  int n = receive64(buf);
#endif
  if (n < 1)
    return -1;
  int r = decode(buf, n, cmd, reply);
  if (r < 0)
    printf("Invalid response to command %d\n", cmd);
  return r;
}
static int read_crc(uint32_t address, uint32_t len) {
  uint8_t query[8], reply[64];
  memcpy(query, &address, 4);
  memcpy(query + 4, &len, 4);
  if (transaction(4, query, 8, reply) != 2)
    return -1;
  return reply[0] | reply[1] << 8;
}
static int identify(void) {
  uint8_t expected[] = {0x53, 0x20, 0xa0, 0x26};
  for (int i = 0; i < 4; i++)
    if (read_crc(0xbf80f220u + i, 1) != crc16(expected + i, 1))
      return 0;
  return 1;
}
static int install(const Image *img, int verified) {
  uint8_t reply[64];
  // READ_CRC schedules a reset. Probe the chip in a separate session.
  if (!verified || !plan_image(img))
    return 0;
  PROGRESS(1);
  printf("Erasing application. Keep USB connected.\n");
  if (transaction(2, NULL, 0, reply) < 0)
    return 0;

  for (size_t i = 0, idx = 0; i < img->size; idx++) {
    size_t end = next_chunk(img, i);
    if (idx < 3)
      printf("Programming chunk %zu (%zu HEX bytes)\n", idx + 1, end - i);
    if (end == i || transaction(3, img->data + i, end - i, reply) < 0) {
      printf("Programming failed at chunk %zu, offset %zu\n", idx + 1, i);
      return 0;
    }
    i = end;
    if (idx % 8 == 0)
      PROGRESS(2 + 94 * i / img->size);

    if (idx % 100 == 0)
      printf("\rWriting %zu%%   ", 100 * i / img->size);
  }
  PROGRESS(97);
  int result = read_crc(BASE, SIZE);
  printf("\nExpected %04X, received %04X\n", img->crc, result);
  if (result != img->crc)
    return 0;
  // A verified image can restart before the last USB transfer completes.
  if (transaction(5, NULL, 0, reply) != 0)
    printf("Finalize unconfirmed, waiting for runtime.\n");
  return 1;
}
