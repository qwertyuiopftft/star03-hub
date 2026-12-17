#ifndef STAR03_RESTORE_H
#define STAR03_RESTORE_H
#include "backup.h"
#define RESTORE_MAX_HEX (1024u * 1024u)
enum {
  RESTORE_OK = 0,
  RESTORE_EMPTY,
  RESTORE_BIG,
  RESTORE_FORMAT,
  RESTORE_CHECKSUM,
  RESTORE_RECORD,
  RESTORE_ADDRESS,
  RESTORE_SIZE,
  RESTORE_EOF,
  RESTORE_TRAILING,
  RESTORE_CRC
};
static int restore_error_code;
static unsigned restore_error_line;
static uint16_t restore_error_crc;
#define RESTORE_IMAGE_BYTES (7u + (SIZE / 16u) * 21u + 7u + 5u)
static uint8_t restore_image[RESTORE_IMAGE_BYTES];
static unsigned restore_record_bytes(uint8_t *dst, unsigned address,
                                     unsigned type, const uint8_t *src,
                                     unsigned len) {
  dst[0] = (uint8_t)len;
  dst[1] = (uint8_t)(address >> 8);
  dst[2] = (uint8_t)address;
  dst[3] = (uint8_t)type;
  if (len)
    memcpy(dst + 4, src, len);
  uint8_t sum = 0;
  for (unsigned i = 0; i < len + 4; i++)
    sum += dst[i];
  dst[len + 4] = (uint8_t)-sum;
  return len + 5;
}
// Emit the same raw Intel HEX record stream used by the embedded profiles and
// install(); the text form in save.h is only for files on disk.
static unsigned restore_canonical(const uint8_t *app, uint8_t *out) {
  unsigned n = 0;
  for (unsigned i = 0; i < SIZE; i += 16) {
    uint32_t address = (BASE & 0x1fffffffu) + i;
    if (!i || !(address & 65535)) {
      uint8_t high[] = {address >> 24, address >> 16};
      n += restore_record_bytes(out + n, 0, 4, high, 2);
    }
    n += restore_record_bytes(out + n, address & 65535, 0, app + i, 16);
  }
  return n + restore_record_bytes(out + n, 0, 1, NULL, 0);
}

static int restore_nibble(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  return -1;
}

static int restore_filename_crc(const char *name, uint16_t *crc) {
  if (!name)
    return 0;
  const char *base = name;
  for (const char *p = name; *p; p++)
    if (*p == '/' || *p == '\\')
      base = p + 1;
  static const char prefix[] = "star03-ug901-";
  for (unsigned i = 0; prefix[i]; i++) {
    int c = (unsigned char)base[i];
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
    if (c != prefix[i])
      return 0;
  }
  const char *hex = base + sizeof prefix - 1;
  uint16_t value = 0;
  for (int i = 0; i < 4; i++) {
    int n = restore_nibble((unsigned char)hex[i]);
    if (n < 0)
      return 0;
    value = (uint16_t)(value * 16 + n);
  }
  if (hex[4] != '-' && hex[4] != '.')
    return 0;
  if (crc)
    *crc = value;
  return 1;
}

static int restore_fail(int code, unsigned line, uint16_t crc, char *err,
                        size_t cap) {
  restore_error_code = code;
  restore_error_line = line;
  restore_error_crc = crc;
  if (!err || !cap)
    return 0;
  switch (code) {
  case RESTORE_EMPTY:
    snprintf(err, cap, "Backup file is empty.");
    break;
  case RESTORE_BIG:
    snprintf(err, cap, "Backup file is too large.");
    break;
  case RESTORE_FORMAT:
    snprintf(err, cap, "Invalid HEX record on line %u.", line);
    break;
  case RESTORE_CHECKSUM:
    snprintf(err, cap, "HEX checksum mismatch on line %u.", line);
    break;
  case RESTORE_RECORD:
    snprintf(err, cap, "Unsupported HEX record on line %u.", line);
    break;
  case RESTORE_ADDRESS:
    snprintf(err, cap, "Unexpected address or length on line %u.", line);
    break;
  case RESTORE_SIZE:
    snprintf(err, cap, "Backup does not cover the full 100 KiB application area.");
    break;
  case RESTORE_EOF:
    snprintf(err, cap, "Backup is missing the HEX end record.");
    break;
  case RESTORE_TRAILING:
    snprintf(err, cap, "Unexpected data after the HEX end record.");
    break;
  case RESTORE_CRC:
    snprintf(err, cap, "Filename CRC does not match the image (CRC %04X).",
             crc);
    break;
  default:
    err[0] = 0;
  }
  return 0;
}

// Strict Intel HEX backup parser. Only a full 100 KiB application image at
// 0x1D006000 is accepted. Records may use lower- or uppercase and any data
// length; coverage must be contiguous. The result is re-emitted as the
// canonical 16-byte Intel HEX stream consumed by install().
static int parse_backup_hex(const char *text, size_t len, const char *filename,
                            Image *out, char *err, size_t cap) {
  restore_error_code = RESTORE_OK;
  restore_error_line = 0;
  restore_error_crc = 0;
  if (err && cap)
    err[0] = 0;
  if (!text || !len)
    return restore_fail(RESTORE_EMPTY, 0, 0, err, cap);
  if (len > RESTORE_MAX_HEX)
    return restore_fail(RESTORE_BIG, 0, 0, err, cap);
  static uint8_t app[SIZE];
  memset(app, 0, sizeof app);
  size_t pos = 0, at = 0;
  uint32_t high = 0;
  unsigned line = 0;
  int eof = 0;
  while (at < len) {
    size_t end = at;
    while (end < len && text[end] != '\n')
      end++;
    line++;
    if (eof)
      return restore_fail(RESTORE_TRAILING, line, 0, err, cap);
    size_t lineEnd = end;
    if (lineEnd > at && text[lineEnd - 1] == '\r')
      lineEnd--;
    size_t lineLen = lineEnd - at;
    if (!lineLen || text[at] != ':' || ((lineLen - 1) & 1))
      return restore_fail(RESTORE_FORMAT, line, 0, err, cap);
    size_t count = (lineLen - 1) / 2;
    if (count < 5 || count > 260)
      return restore_fail(RESTORE_FORMAT, line, 0, err, cap);
    uint8_t rec[260];
    for (size_t i = 0; i < count; i++) {
      int hi = restore_nibble((unsigned char)text[at + 1 + i * 2]);
      int lo = restore_nibble((unsigned char)text[at + 2 + i * 2]);
      if (hi < 0 || lo < 0)
        return restore_fail(RESTORE_FORMAT, line, 0, err, cap);
      rec[i] = (uint8_t)(hi * 16 + lo);
    }
    if ((size_t)rec[0] + 5 != count)
      return restore_fail(RESTORE_FORMAT, line, 0, err, cap);
    uint8_t sum = 0;
    for (size_t i = 0; i < count; i++)
      sum += rec[i];
    if (sum)
      return restore_fail(RESTORE_CHECKSUM, line, 0, err, cap);
    unsigned addr = ((unsigned)rec[1] << 8) | rec[2];
    unsigned type = rec[3];
    if (type == 4) {
      if (rec[0] != 2 || addr != 0)
        return restore_fail(RESTORE_RECORD, line, 0, err, cap);
      high = ((uint32_t)rec[4] << 24) | ((uint32_t)rec[5] << 16);
    } else if (type == 0) {
      size_t n = rec[0];
      if (!n || high + addr != 0x1d006000u + pos || pos + n > SIZE)
        return restore_fail(RESTORE_ADDRESS, line, 0, err, cap);
      memcpy(app + pos, rec + 4, n);
      pos += n;
    } else if (type == 1) {
      if (rec[0] != 0 || addr != 0)
        return restore_fail(RESTORE_RECORD, line, 0, err, cap);
      if (pos != SIZE)
        return restore_fail(RESTORE_SIZE, line, 0, err, cap);
      eof = 1;
    } else {
      return restore_fail(RESTORE_RECORD, line, 0, err, cap);
    }
    at = end < len ? end + 1 : len;
  }
  if (!eof)
    return restore_fail(RESTORE_EOF, 0, 0, err, cap);
  if (pos != SIZE)
    return restore_fail(RESTORE_SIZE, 0, 0, err, cap);
  uint16_t crc = crc16(app, SIZE);
  uint16_t named = 0;
  if (restore_filename_crc(filename, &named) && named != crc)
    return restore_fail(RESTORE_CRC, 0, crc, err, cap);
  if (!matches_revision(app)) {
    if (err && cap) snprintf(err, cap, "Backup is not for UG901_BPU1006_V11.");
    return 0;
  }
  if (restore_canonical(app, restore_image) != sizeof restore_image)
    return restore_fail(RESTORE_SIZE, 0, 0, err, cap);
  if (out) {
    out->name = "";
    out->data = restore_image;
    out->size = sizeof restore_image;
    out->crc = crc;
  }
  return 1;
}
#endif
