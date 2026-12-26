/* Build the SD-card font files from the same generated tables used by firmware. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../vna_modules/dt_fonts.h"

typedef struct {
  const dt_font_t *font;
  const char *name;
  uint8_t id;
} font_asset_t;

static const font_asset_t assets[] = {
  {&dt_font_huge, "HUGE.FNT", DT_FONT_ASSET_HUGE},
  {&dt_font_title, "TITLE.FNT", DT_FONT_ASSET_TITLE},
  {&dt_font_big, "BIG.FNT", DT_FONT_ASSET_BIG},
  {&dt_font_bodyb, "BODYB.FNT", DT_FONT_ASSET_BODYB},
};

static uint32_t crc32(const uint8_t *data, uint32_t size) {
  uint32_t crc = 0xffffffffu;
  while (size--) {
    crc ^= *data++;
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return crc ^ 0xffffffffu;
}

static uint32_t bitmap_size(const dt_font_t *font) {
  uint32_t total = 0;
  unsigned count = (unsigned)font->last - font->first + 1u;
  for (unsigned i = 0; i < count; i++) {
    const dt_glyph_t *g = &font->g[i];
    if (!g->w || !g->h) continue;
    uint32_t length = ((uint32_t)g->w * g->h + 1u) / 2u;
    if (font->rle) {
      uint32_t pixels = 0;
      length = 0;
      while (pixels < (uint32_t)g->w * g->h) {
        uint8_t run = font->bits[g->off + length++];
        pixels += (run & 15u) + 1u;
        if (pixels > (uint32_t)g->w * g->h) return 0;
      }
    }
    uint32_t end = (uint32_t)g->off + length;
    if (end > total) total = end;
  }
  return total;
}

static void put_u32(uint8_t *p, uint32_t value) {
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
  p[2] = (uint8_t)(value >> 16);
  p[3] = (uint8_t)(value >> 24);
}

static int write_asset(const char *directory, const font_asset_t *asset) {
  char path[256];
  uint8_t header[20] = {'D', 'T', 'F', '1'};
  uint32_t size = bitmap_size(asset->font);
  if (!size || size > UINT16_MAX) return 0;
  header[4] = asset->id;
  header[5] = asset->font->first;
  header[6] = asset->font->last;
  header[7] = asset->font->height;
  header[8] = asset->font->ascent;
  header[9] = asset->font->rle;
  put_u32(&header[12], size);
  put_u32(&header[16], crc32(asset->font->bits, size));
  if (snprintf(path, sizeof path, "%s/%s", directory, asset->name) >= (int)sizeof path) return 0;

  FILE *file = fopen(path, "wb");
  if (!file) return 0;
  size_t header_written = fwrite(header, 1, sizeof header, file);
  size_t data_written = fwrite(asset->font->bits, 1, size, file);
  int close_result = fclose(file);
  if (header_written != sizeof header || data_written != size || close_result != 0) return 0;
  printf("%s: %lu bytes (including header)\n", path, (unsigned long)(size + sizeof header));
  return 1;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <output-directory>\n", argv[0]);
    return 2;
  }
  for (unsigned i = 0; i < sizeof assets / sizeof assets[0]; i++) {
    if (!write_asset(argv[1], &assets[i])) {
      fprintf(stderr, "Could not write %s\n", assets[i].name);
      return 1;
    }
  }
  return 0;
}