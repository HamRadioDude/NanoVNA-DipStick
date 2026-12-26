#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "dt_gfx.h"
#include "dt_fonts.h"

#define TEST_GLYPH_COUNT 64
#define TEST_GLYPH_BYTES 40

static dt_glyph_t test_glyphs[TEST_GLYPH_COUNT];
static dt_font_t test_font = {
  test_glyphs, NULL, 32, 95, 10, 10, 0,
  TEST_GLYPH_COUNT * TEST_GLYPH_BYTES, 1, NULL, 0, 0
};
static uint32_t gfx_memory[8192];
static uint16_t pixel_buffer[DT_DW * 6];
static unsigned asset_reads;
static unsigned rendered_pixels;

bool dt_font_asset_read(uint8_t asset, uint16_t offset, uint8_t *buffer, uint16_t length) {
  assert(asset == 1);
  assert((uint32_t)offset + length <= test_font.bits_size);
  memset(buffer, 0xff, length);
  asset_reads++;
  return true;
}

static void discard_band(int y, int h, const uint16_t *pixels) {
  (void)y;
  for (int i = 0; i < DT_DW * h; i++)
    if (pixels[i]) rendered_pixels++;
}

int main(void) {
  static const char *const rows[] = {
    " !\"#$%&'()*+,-./",
    "0123456789:;<=>?",
    "@ABCDEFGHIJKLMNO",
    "PQRSTUVWXYZ[\\]^_"
  };

  for (unsigned i = 0; i < TEST_GLYPH_COUNT; i++) {
    test_glyphs[i] = (dt_glyph_t){i * TEST_GLYPH_BYTES, 8, 10, 0, 0, 8};
  }

  assert(dt_font_small.bits == NULL && dt_font_small.fallback == &dt_font_body);
  assert(dt_font_small.fallback_num == 11 && dt_font_small.fallback_den == 13);
  assert(dt_font_smallb.bits == NULL && dt_font_smallb.fallback == &dt_font_body);
  assert(dt_font_smallb.fallback_num == 11 && dt_font_smallb.fallback_den == 13);
  assert(dt_font_huge.fallback == &dt_font_body);
  assert(dt_font_huge.fallback_num == 70 && dt_font_huge.fallback_den == 13);
  assert(dt_font_title.fallback == &dt_font_body);
  assert(dt_font_title.fallback_num == 28 && dt_font_title.fallback_den == 13);
  assert(dt_font_big.fallback == &dt_font_body);
  assert(dt_font_big.fallback_num == 20 && dt_font_big.fallback_den == 13);
  assert(dt_font_bodyb.fallback == &dt_font_body);
  assert(dt_font_bodyb.fallback_num == 13 && dt_font_bodyb.fallback_den == 13);
  dt_font_bodyb.sd_asset = 0;

  dt_gfx_set_memory(gfx_memory, sizeof gfx_memory);
  dt_gfx_begin(0);
  dt_text(0, 0, &dt_font_small, 0xffff, DT_LEFT, "Small fallback");
  dt_text(0, 18, &dt_font_smallb, 0xffff, DT_LEFT, "Bold fallback");
  dt_text(0, 36, &dt_font_bodyb, 0xffff, DT_LEFT, "Body fallback");
  dt_gfx_render(0, 54, pixel_buffer, sizeof pixel_buffer / sizeof pixel_buffer[0], discard_band);
  assert(!dt_gfx_overflow());
  assert(rendered_pixels > 0);
  assert(asset_reads == 0);

  dt_gfx_begin(0);
  for (unsigned i = 0; i < sizeof rows / sizeof rows[0]; i++)
    dt_text(0, i * 12, &test_font, 0xffff, DT_LEFT, rows[i]);
  dt_gfx_render(0, 48, pixel_buffer, sizeof pixel_buffer / sizeof pixel_buffer[0], discard_band);

  assert(!dt_gfx_overflow());
  assert(asset_reads == TEST_GLYPH_COUNT);
  dt_gfx_begin(0);
  dt_text(0, 0, &test_font, 0xffff, DT_LEFT, rows[3]);
  dt_gfx_render(0, 12, pixel_buffer, sizeof pixel_buffer / sizeof pixel_buffer[0], discard_band);
  assert(asset_reads == TEST_GLYPH_COUNT);
  puts("font fallback renders from body; 64 SD glyphs are loaded once and reused");
  return 0;
}