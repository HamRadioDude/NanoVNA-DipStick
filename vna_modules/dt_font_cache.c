#include <string.h>
#include "dt_font_cache.h"
#ifdef SD_ASSETS
#include "dt_font_assets.h"
#endif

#if defined(SD_ASSETS) && defined(__DT_PART_B__)
#define DT_FONT_CACHE_CODE __attribute__((section(".text.dt_partb"), noinline))
#else
#define DT_FONT_CACHE_CODE
#endif

#ifdef SD_ASSETS
#ifdef DTAPI
#define DT_FONT_CACHE_BYTES 1024
#define DT_FONT_CACHE_ENTRIES 32
#else
#define DT_FONT_CACHE_BYTES 2048
#define DT_FONT_CACHE_ENTRIES 64
#endif
#define DT_FONT_GLYPH_BYTES 512

typedef struct { uint16_t off, len, cache_off; uint8_t asset; uint32_t last_used; } dt_font_cache_entry_t;
static uint8_t font_cache[DT_FONT_CACHE_BYTES];
static uint8_t font_glyph_scratch[DT_FONT_GLYPH_BYTES];
static dt_font_cache_entry_t font_cache_entries[DT_FONT_CACHE_ENTRIES];
static uint16_t font_cache_used;
static uint8_t font_cache_count;
static uint32_t font_cache_clock;

static uint16_t DT_FONT_CACHE_CODE glyph_data_size(const dt_font_t *font, const dt_glyph_t *glyph) {
  unsigned index = (unsigned)(glyph - font->g);
  unsigned count = (unsigned)font->last - font->first + 1u;
  uint32_t end = font->bits_size;
  for (unsigned i = index + 1; i < count; i++) {
    const dt_glyph_t *next = &font->g[i];
    if (next->w && next->h && next->off > glyph->off) { end = next->off; break; }
  }
  if (end <= glyph->off || end - glyph->off > DT_FONT_GLYPH_BYTES) return 0;
  return (uint16_t)(end - glyph->off);
}

static bool DT_FONT_CACHE_CODE glyph_bitmap_valid(const dt_font_t *font, const dt_glyph_t *glyph,
                                                   const uint8_t *data, uint16_t size) {
  uint32_t pixels = (uint32_t)glyph->w * glyph->h;
  if (!font->rle) return size == (pixels + 1u) / 2u;
  uint32_t decoded = 0;
  for (unsigned i = 0; i < size && decoded < pixels; i++) {
    decoded += (data[i] & 15u) + 1u;
    if (decoded > pixels) return false;
  }
  return decoded == pixels;
}

static uint32_t DT_FONT_CACHE_CODE cache_touch(void) {
  if (font_cache_clock == UINT32_MAX) {
    for (unsigned i = 0; i < font_cache_count; i++) font_cache_entries[i].last_used = 0;
    font_cache_clock = 0;
  }
  return ++font_cache_clock;
}

static void DT_FONT_CACHE_CODE cache_evict(unsigned index) {
  uint16_t off = font_cache_entries[index].cache_off;
  uint16_t len = font_cache_entries[index].len;
  uint16_t tail = font_cache_used - off - len;
  memmove(&font_cache[off], &font_cache[off + len], tail);
  font_cache_used -= len;
  for (unsigned i = 0; i < font_cache_count; i++)
    if (i != index && font_cache_entries[i].cache_off > off)
      font_cache_entries[i].cache_off -= len;
  for (unsigned i = index; i + 1 < font_cache_count; i++)
    font_cache_entries[i] = font_cache_entries[i + 1];
  font_cache_count--;
}

static void DT_FONT_CACHE_CODE cache_make_room(uint16_t size) {
  while (font_cache_count == DT_FONT_CACHE_ENTRIES ||
         (uint32_t)font_cache_used + size > DT_FONT_CACHE_BYTES) {
    unsigned oldest = 0;
    for (unsigned i = 1; i < font_cache_count; i++)
      if (font_cache_entries[i].last_used < font_cache_entries[oldest].last_used) oldest = i;
    cache_evict(oldest);
  }
}

static const uint8_t *DT_FONT_CACHE_CODE cached_bitmap(const dt_font_t *font, const dt_glyph_t *glyph) {
  uint16_t size = glyph_data_size(font, glyph);
  if (!size) return NULL;
  for (unsigned i = 0; i < font_cache_count; i++) {
    dt_font_cache_entry_t *entry = &font_cache_entries[i];
    if (entry->asset == font->sd_asset && entry->off == glyph->off && entry->len == size) {
      entry->last_used = cache_touch();
      return &font_cache[entry->cache_off];
    }
  }

  bool cache = size <= DT_FONT_CACHE_BYTES && DT_FONT_CACHE_ENTRIES > 0;
  if (cache) cache_make_room(size);
  uint8_t *data = cache ? &font_cache[font_cache_used] : font_glyph_scratch;
  if (!dt_font_asset_read(font->sd_asset, glyph->off, data, size) ||
      !glyph_bitmap_valid(font, glyph, data, size)) return NULL;
  if (cache) {
    dt_font_cache_entry_t *entry = &font_cache_entries[font_cache_count++];
    entry->asset = font->sd_asset;
    entry->off = glyph->off;
    entry->len = size;
    entry->cache_off = font_cache_used;
    entry->last_used = cache_touch();
    font_cache_used += size;
  }
  return data;
}
#endif

const dt_font_t *DT_FONT_CACHE_CODE dt_font_source(const dt_font_t *font) {
#ifdef SD_ASSETS
  if (font->sd_asset && font->bits_size) return font;
#endif
  return font->fallback ? font->fallback : font;
}

const uint8_t *DT_FONT_CACHE_CODE dt_font_glyph_bitmap(const dt_font_t *font, const dt_glyph_t *glyph) {
#ifdef SD_ASSETS
  if (font->sd_asset && font->bits_size) return cached_bitmap(font, glyph);
#endif
  return font->bits ? &font->bits[glyph->off] : NULL;
}