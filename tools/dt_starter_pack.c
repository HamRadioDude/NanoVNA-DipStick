#include <float.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t freq_t;
#include "../vna_modules/dt_starter.c"

_Static_assert(sizeof(float) == 4 && FLT_RADIX == 2, "starter data needs IEEE-754 binary32 floats");
_Static_assert(sizeof(dt_starter_t) == 1236, "unexpected host starter record layout");
_Static_assert(sizeof(dt_starters) / sizeof(dt_starters[0]) == DT_STARTER_FILE_RECORDS,
               "update the starter asset record count");

static uint32_t crc32(const uint8_t *data, size_t size) {
  uint32_t crc = 0xffffffffu;
  while (size--) {
    crc ^= *data++;
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1));
  }
  return crc ^ 0xffffffffu;
}

static void put16(uint8_t *p, uint16_t value) {
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *p, uint32_t value) {
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
  p[2] = (uint8_t)(value >> 16);
  p[3] = (uint8_t)(value >> 24);
}

int main(int argc, char **argv) {
  const uint32_t endian = 1;
  if (argc != 2 || *(const uint8_t *)&endian != 1) {
    fprintf(stderr, "usage: %s output-file (little-endian host required)\n", argv[0]);
    return 2;
  }

  uint8_t header[DT_STARTER_FILE_HEADER_SIZE] = {'D', 'T', 'S', '1'};
  put16(header + 4, 1);
  put16(header + 6, DT_STARTER_FILE_RECORDS);
  put16(header + 8, sizeof(dt_starter_t));
  put16(header + 10, 0);
  put32(header + 12, crc32((const uint8_t *)dt_starters, sizeof dt_starters));

  FILE *file = fopen(argv[1], "wb");
  if (!file) { perror(argv[1]); return 1; }
  int ok = fwrite(header, 1, sizeof header, file) == sizeof header &&
           fwrite(dt_starters, 1, sizeof dt_starters, file) == sizeof dt_starters;
  if (fclose(file) != 0) ok = 0;
  if (!ok) { fprintf(stderr, "could not write complete starter bundle\n"); return 1; }
  return 0;
}