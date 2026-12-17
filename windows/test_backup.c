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
#include "restore.h"
#ifdef _WIN32
#include "save.h"
#endif
static uint8_t original[SIZE], copy[SIZE];
static char alt_hex[BACKUP_BYTES], mut_hex[BACKUP_BYTES + 32];
static int fail;
static unsigned alt_record(char *dst, uint32_t address, unsigned type,
                           const uint8_t *src, unsigned len) {
  static const char digits[] = "0123456789abcdef";
  uint8_t bytes[260] = {(uint8_t)len, (uint8_t)(address >> 8),
                        (uint8_t)address, (uint8_t)type};
  if (len)
    memcpy(bytes + 4, src, len);
  uint8_t sum = 0;
  for (unsigned i = 0; i < len + 4; i++)
    sum += bytes[i];
  bytes[len + 4] = (uint8_t)-sum;
  unsigned n = 0;
  dst[n++] = ':';
  for (unsigned i = 0; i < len + 5; i++) {
    dst[n++] = digits[bytes[i] >> 4];
    dst[n++] = digits[bytes[i] & 15];
  }
  dst[n++] = '\r';
  dst[n++] = '\n';
  return n;
}
static unsigned alt_image_hex(const uint8_t *data, char *out) {
  unsigned n = 0;
  uint32_t high = 0;
  for (unsigned i = 0; i < SIZE;) {
    uint32_t address = (BASE & 0x1fffffffu) + i;
    uint32_t next = address & 0xffff0000u;
    if (next != high) {
      uint8_t word[] = {(uint8_t)(next >> 24), (uint8_t)(next >> 16)};
      n += alt_record(out + n, 0, 4, word, 2);
      high = next;
    }
    unsigned len = SIZE - i;
    if (len > 32)
      len = 32;
    unsigned bank = 0x10000u - (address & 0xffffu);
    if (len > bank)
      len = bank;
    n += alt_record(out + n, address & 0xffffu, 0, data + i, len);
    i += len;
  }
  return n + alt_record(out + n, 0, 1, NULL, 0);
}
static unsigned canonical_text(const Image *img, char *dst) {
  static const char digits[] = "0123456789ABCDEF";
  unsigned n = 0;
  for (size_t i = 0; i < img->size;) {
    const uint8_t *r = img->data + i;
    unsigned len = r[0] + 5;
    dst[n++] = ':';
    for (unsigned j = 0; j < len; j++) {
      dst[n++] = digits[r[j] >> 4];
      dst[n++] = digits[r[j] & 15];
    }
    dst[n++] = '\n';
    i += len;
  }
  dst[n] = 0;
  return n;
}
static void fix_checksum(char *line) {
  unsigned count = restore_nibble(line[1]) * 16 + restore_nibble(line[2]);
  unsigned sum = 0;
  for (unsigned i = 0; i < count + 4; i++)
    sum += restore_nibble(line[1 + i * 2]) * 16 +
           restore_nibble(line[2 + i * 2]);
  static const char digits[] = "0123456789ABCDEF";
  unsigned checksum = (256 - (sum & 255)) & 255;
  line[1 + (count + 4) * 2] = digits[checksum >> 4];
  line[2 + (count + 4) * 2] = digits[checksum & 15];
}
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
  assert(!matches_revision(original));
  const char id[] = "UG901_BPU1006_V11";
  original[600] = 36;
  original[601] = 3;
  for (unsigned j = 0; j < sizeof id-1; j++) {
    original[602+2*j] = id[j];
    original[603+2*j] = 0;
  }
  assert(matches_revision(original));
  for (unsigned i = 0; i < SIZE; i += 2)
    assert(read_pair(i, copy + i));
  assert(!memcmp(original, copy, SIZE));
  assert(!read_pair(SIZE - 1, copy));
  static char hex[BACKUP_BYTES];
  assert(app_hex(copy, hex) == sizeof hex);
  assert(!memcmp(hex, ":020000041D00DD\n", 16));
  assert(!memcmp(hex + sizeof hex - 12, ":00000001FF\n", 12));
  uint16_t imageCrc = crc16(copy, SIZE);
  char name[128], err[256];
  Image parsed;
  snprintf(name, sizeof name, "Star03-UG901-%04X-20261217-120000-000.hex",
           imageCrc);
  assert(parse_backup_hex(hex, sizeof hex, name, &parsed, err, sizeof err));
  assert(parsed.size == RESTORE_IMAGE_BYTES && parsed.crc == imageCrc);
  static char text[BACKUP_BYTES];
  assert(canonical_text(&parsed, text) == sizeof hex);
  assert(!memcmp(text, hex, sizeof hex));
  assert(plan_image(&parsed));
  unsigned altLen = alt_image_hex(copy, alt_hex);
  assert(altLen < sizeof alt_hex);
  snprintf(name, sizeof name, "c:\\backups\\star03-ug901-%04x.hex", imageCrc);
  assert(parse_backup_hex(alt_hex, altLen, name, &parsed, err, sizeof err));
  assert(parsed.crc == imageCrc);
  assert(canonical_text(&parsed, text) == sizeof hex);
  assert(!memcmp(text, hex, sizeof hex));
  assert(plan_image(&parsed));
  assert(parse_backup_hex(alt_hex, altLen - 2, "copy.hex", &parsed, err,
                          sizeof err));
  assert(canonical_text(&parsed, text) == sizeof hex);
  assert(!memcmp(text, hex, sizeof hex));

  snprintf(name, sizeof name, "Star03-UG901-%04X-backup.hex", imageCrc ^ 1);
  assert(!parse_backup_hex(hex, sizeof hex, name, &parsed, err, sizeof err));
  assert(restore_error_code == RESTORE_CRC && restore_error_crc == imageCrc);
  assert(strstr(err, "CRC"));
  assert(!parse_backup_hex("", 0, NULL, &parsed, err, sizeof err));
  assert(restore_error_code == RESTORE_EMPTY && strstr(err, "empty"));
  assert(!parse_backup_hex(hex, RESTORE_MAX_HEX + 1, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_BIG);
  memcpy(mut_hex, hex, sizeof hex);
  mut_hex[0] = 'X';
  assert(!parse_backup_hex(mut_hex, sizeof hex, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_FORMAT && restore_error_line == 1);
  memcpy(mut_hex, hex, sizeof hex);
  mut_hex[25] = mut_hex[25] == '0' ? '1' : '0';
  assert(!parse_backup_hex(mut_hex, sizeof hex, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_CHECKSUM && restore_error_line == 2);
  memcpy(mut_hex, hex, sizeof hex);
  mut_hex[25] = mut_hex[25] == '0' ? '1' : '0';
  fix_checksum(mut_hex + 16);
  assert(!parse_backup_hex(mut_hex, sizeof hex, name, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_CRC && restore_error_crc != imageCrc);
  assert(parse_backup_hex(mut_hex, sizeof hex, "modified.hex", &parsed, err,
                          sizeof err));
  assert(parsed.crc != imageCrc);

  static const char wrongAddress[] =
      ":020000041D00DD\n:0100000000FF\n:00000001FF\n";
  assert(!parse_backup_hex(wrongAddress, sizeof wrongAddress - 1, NULL,
                           &parsed, err, sizeof err));
  assert(restore_error_code == RESTORE_ADDRESS && restore_error_line == 2);
  static const char badType[] = ":020000021000EC\n:00000001FF\n";
  assert(!parse_backup_hex(badType, sizeof badType - 1, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_RECORD && restore_error_line == 1);
  char shortHex[128];
  unsigned shortLen = 16;
  memcpy(shortHex, ":020000041D00DD\n", 16);
  shortLen += hex_record(shortHex + shortLen, 0x6000, 0, copy, 16);
  shortLen += hex_record(shortHex + shortLen, 0, 1, NULL, 0);
  assert(!parse_backup_hex(shortHex, shortLen, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_SIZE);
  assert(!parse_backup_hex(hex, sizeof hex - 12, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_EOF);
  memcpy(mut_hex, hex, sizeof hex);
  memcpy(mut_hex + sizeof hex, ":00000001FF\n", 12);
  assert(!parse_backup_hex(mut_hex, sizeof hex + 12, NULL, &parsed, err,
                           sizeof err));
  assert(restore_error_code == RESTORE_TRAILING);

  fail = 1;
  assert(hub_image(0x4bac) < 0 && !read_pair(0, copy));
#if defined(_WIN32) && defined(TEST_DISK)
  assert(!save_backup(copy, crc16(copy, SIZE) ^ 1));
  assert(save_backup(copy, crc16(copy, SIZE)));
  printf("Windows disk readback OK\n");
#else
  assert(fwrite(hex, 1, sizeof hex, stdout) == sizeof hex);
#endif
  fprintf(stderr, "PASS: 65536 pairs, profile markers, full backup, restore "
                  "parser and rejection checks\n");
}
