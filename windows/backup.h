#ifndef STAR03_BACKUP_H
#define STAR03_BACKUP_H
// The IC-901 exposes CRC-16/XMODEM. At exactly two bytes the mapping is
// bijective. Keep the dump bounded to the application, never the bootloader.
static uint16_t wordByCrc[65536];
static void init_words(void) {
  for (unsigned i = 0; i < 65536; i++) {
    uint8_t pair[2] = {(uint8_t)i, (uint8_t)(i >> 8)};
    wordByCrc[crc16(pair, 2)] = (uint16_t)i;
  }
}
static int read_pair(unsigned offset, uint8_t *dst) {
  if (offset > SIZE - 2)
    return 0;
  int got = read_crc(BASE + offset, 2);
  if (got < 0)
    return 0;
  uint16_t word = wordByCrc[got];
  dst[0] = (uint8_t)word;
  dst[1] = (uint8_t)(word >> 8);
  return 1;
}
// An already installed Hub image has no factory image to save. Do not rely
// on its 16-bit checksum alone. Compare the embedded profile name as well.
static int hub_image(int crc) {
  const char *tag = crc == 0x4bac   ? "g6n4_xy_four"
                    : crc == 0xe4a6 ? "g6speed_fast_no_probe"
                                    : NULL;
  if (!tag)
    return 0;
  unsigned at =
      (crc == 0x4bac ? 0x176ac : 0x171a8) + strlen("STAR03-OSU-CFW-v0.4.0:");
  for (unsigned i = 0; tag[i]; i += 2) {
    uint8_t pair[2];
    if (!read_pair(at + i, pair))
      return -1;
    if (pair[0] != tag[i] || pair[1] != tag[i + 1])
      return 0;
    if (!tag[i + 1])
      break;
  }
  return 1;
}
static int matches_revision(const uint8_t *app) {
  const char id[] = "UG901_BPU1006_V11";
  for (unsigned at = 0; at + 2*sizeof id <= SIZE; at++) {
    if (app[at] != 2*sizeof id || app[at+1] != 3)
      continue;
    unsigned j = 0;
    while (j < sizeof id-1 && app[at+2+j*2] == id[j] && !app[at+3+j*2])
      j++;
    if (j == sizeof id-1)
      return 1;
  }
  return 0;
}
static unsigned hex_record(char *dst, unsigned address, unsigned type,
                           const uint8_t *src, unsigned len) {
  static const char digits[] = "0123456789ABCDEF";
  uint8_t bytes[21] = {(uint8_t)len, (uint8_t)(address >> 8), (uint8_t)address,
                       (uint8_t)type};
  if (len)
    memcpy(bytes + 4, src, len);
  for (unsigned i = 0; i < len + 4; i++)
    bytes[len + 4] -= bytes[i];
  dst[0] = ':';
  for (unsigned i = 0; i < len + 5; i++) {
    dst[1 + i * 2] = digits[bytes[i] >> 4];
    dst[2 + i * 2] = digits[bytes[i] & 15];
  }
  dst[11 + 2 * len] = '\n';
  return 12 + 2 * len;
}
#define BACKUP_BYTES (SIZE / 16 * 44 + 44)
static unsigned app_hex(const uint8_t *data, char *hex) {
  unsigned n = 0;
  for (unsigned i = 0; i < SIZE; i += 16) {
    uint32_t address = (BASE & 0x1fffffffu) + i;
    if (!i || !(address & 65535)) {
      uint8_t high[] = {address >> 24, address >> 16};
      n += hex_record(hex + n, 0, 4, high, 2);
    }
    n += hex_record(hex + n, address & 65535, 0, data + i, 16);
  }
  return n + hex_record(hex + n, 0, 1, NULL, 0);
}

#endif
