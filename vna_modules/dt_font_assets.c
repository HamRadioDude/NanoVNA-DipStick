#include <string.h>
#include "nanovna.h"
#include "dt_fonts.h"
#include "dt_font_assets.h"
#include "sd_manager.h"

#define DT_FONT_FILE_HEADER_SIZE 20u
#define DT_FONT_GLYPH_MAX_BYTES 512u

#if defined(__DT_PART_B__)
#define DT_FONT_CODE __attribute__((section(".text.dt_partb"), noinline))
#else
#define DT_FONT_CODE
#endif

typedef struct {
  dt_font_t *font;
  const char *path;
  uint8_t id;
} dt_font_asset_t;

static dt_font_asset_t assets[] = {
  {&dt_font_huge, "DIPSTICK/FONTS/HUGE.FNT", DT_FONT_ASSET_HUGE},
  {&dt_font_title, "DIPSTICK/FONTS/TITLE.FNT", DT_FONT_ASSET_TITLE},
  {&dt_font_big, "DIPSTICK/FONTS/BIG.FNT", DT_FONT_ASSET_BIG},
  {&dt_font_bodyb, "DIPSTICK/FONTS/BODYB.FNT", DT_FONT_ASSET_BODYB},
};

static uint32_t DT_FONT_CODE get_u32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t DT_FONT_CODE crc32_update(uint32_t crc, const uint8_t *data, UINT size) {
  while (size--) {
    crc ^= *data++;
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return crc;
}

static bool DT_FONT_CODE read_at(const dt_font_asset_t *asset, FSIZE_t offset, void *buffer,
                                 UINT length, FSIZE_t expected_size) {
  UINT read = 0;
  FSIZE_t file_size = 0;
  return sd_manager_read(asset->path, offset, buffer, length, &read, &file_size) == FR_OK &&
         read == length && file_size == expected_size;
}

static bool DT_FONT_CODE font_metadata_valid(const dt_font_t *font, uint32_t data_size) {
  unsigned count = (unsigned)font->last - font->first + 1u;
  for (unsigned i = 0; i < count; i++) {
    const dt_glyph_t *g = &font->g[i];
    if (!g->w && !g->h) continue;
    if (!g->w || !g->h || g->off >= data_size) return false;
    uint32_t end = data_size;
    for (unsigned j = i + 1; j < count; j++) {
      const dt_glyph_t *next = &font->g[j];
      if (next->w && next->h && next->off > g->off) { end = next->off; break; }
    }
    if (end <= g->off || end - g->off > DT_FONT_GLYPH_MAX_BYTES) return false;
    if (!font->rle && end - g->off != ((uint32_t)g->w * g->h + 1u) / 2u) return false;
  }
  return true;
}

static bool DT_FONT_CODE validate_asset(const dt_font_asset_t *asset) {
  uint8_t header[DT_FONT_FILE_HEADER_SIZE];
  uint8_t buffer[128];
  FSIZE_t expected_file_size = DT_FONT_FILE_HEADER_SIZE + asset->font->bits_size;
  if (!read_at(asset, 0, header, sizeof header, expected_file_size)) return false;
  uint32_t data_size = get_u32(&header[12]);
  if (memcmp(header, "DTF1", 4) || header[4] != asset->id ||
      header[5] != asset->font->first || header[6] != asset->font->last ||
      header[7] != asset->font->height || header[8] != asset->font->ascent ||
      header[9] != asset->font->rle || header[10] || header[11] ||
      data_size != asset->font->bits_size || expected_file_size != DT_FONT_FILE_HEADER_SIZE + data_size ||
      !font_metadata_valid(asset->font, data_size)) return false;

  uint32_t crc = 0xffffffffu;
  FSIZE_t offset = DT_FONT_FILE_HEADER_SIZE;
  while (offset < expected_file_size) {
    UINT chunk = expected_file_size - offset > sizeof buffer ? sizeof buffer : (UINT)(expected_file_size - offset);
    if (!read_at(asset, offset, buffer, chunk, expected_file_size)) return false;
    crc = crc32_update(crc, buffer, chunk);
    offset += chunk;
  }
  return (crc ^ 0xffffffffu) == get_u32(&header[16]);
}

static dt_font_asset_t *DT_FONT_CODE find_asset(uint8_t id) {
  for (unsigned i = 0; i < sizeof assets / sizeof assets[0]; i++)
    if (assets[i].id == id) return &assets[i];
  return NULL;
}

void DT_FONT_CODE dt_font_assets_init(void) {
  sd_manager_init(fs_volume, fs_file);
  for (unsigned i = 0; i < sizeof assets / sizeof assets[0]; i++) {
    dt_font_asset_t *asset = &assets[i];
    asset->font->sd_asset = asset->id;
    if (!validate_asset(asset)) asset->font->sd_asset = 0;
  }
}

bool DT_FONT_CODE dt_font_asset_read(uint8_t id, uint16_t offset, uint8_t *buffer, uint16_t length) {
  dt_font_asset_t *asset = find_asset(id);
  if (!asset || !buffer || !length || !asset->font->bits_size ||
      !asset->font->sd_asset || (uint32_t)offset + length > asset->font->bits_size) return false;
  bool valid = read_at(asset, DT_FONT_FILE_HEADER_SIZE + offset, buffer, length,
                       DT_FONT_FILE_HEADER_SIZE + asset->font->bits_size);
  if (!valid) asset->font->sd_asset = 0;
  return valid;
}