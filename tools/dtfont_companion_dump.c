#include <stdint.h>
#include <stdio.h>
#include "../vna_modules/dt_fonts.h"

typedef struct {
  const char *name;
  const dt_font_t *font;
} companion_font_t;

static const companion_font_t fonts[] = {
  {"dt_font_huge", &dt_font_huge},
  {"dt_font_title", &dt_font_title},
  {"dt_font_big", &dt_font_big},
  {"dt_font_body", &dt_font_body},
  {"dt_font_bodyb", &dt_font_bodyb},
  {"dt_font_small", &dt_font_small},
  {"dt_font_smallb", &dt_font_smallb},
  {"dt_font_star16", &dt_font_star16},
  {"dt_font_star24", &dt_font_star24},
};

static int write_glyph_pixels(const dt_font_t *font, const dt_glyph_t *glyph) {
  static const char hex[] = "0123456789abcdef";
  uint32_t count = (uint32_t)glyph->w * glyph->h;
  uint32_t pos = 0;
  if (!count) return 1;
  if (!font->bits) return 0;
  if (font->rle) {
    uint32_t src = glyph->off;
    while (pos < count) {
      uint8_t run = font->bits[src++];
      uint32_t length = (run & 15u) + 1u;
      if (pos + length > count) return 0;
      for (uint32_t i = 0; i < length; i++) putchar(hex[run >> 4]);
      pos += length;
    }
  } else {
    for (pos = 0; pos < count; pos++) {
      uint8_t packed = font->bits[glyph->off + (pos >> 1)];
      putchar(hex[(pos & 1u) ? packed & 15u : packed >> 4]);
    }
  }
  return !ferror(stdout);
}

int main(void) {
  printf("{\"format\":\"dipstick-bitmap-font-dump-v1\",\"fonts\":[");
  for (unsigned f = 0; f < sizeof fonts / sizeof fonts[0]; f++) {
    const dt_font_t *font = fonts[f].font;
    if (f) putchar(',');
    printf("{\"name\":\"%s\",\"first\":%u,\"last\":%u,\"height\":%u,\"ascent\":%u,\"rle\":%u,\"glyphs\":[",
           fonts[f].name, font->first, font->last, font->height, font->ascent, font->rle);
    for (unsigned code = font->first; code <= font->last; code++) {
      const dt_glyph_t *glyph = &font->g[code - font->first];
      if (code != font->first) putchar(',');
      printf("{\"code\":%u,\"width\":%u,\"height\":%u,\"xOffset\":%d,\"yOffset\":%d,\"advance\":%u,\"pixels\":\"",
             code, glyph->w, glyph->h, glyph->xo, glyph->yo, glyph->adv);
      if (!write_glyph_pixels(font, glyph)) {
        fprintf(stderr, "Invalid bitmap in %s glyph 0x%02x\n", fonts[f].name, code);
        return 1;
      }
      printf("\"}");
    }
    printf("]}");
  }
  puts("]}");
  return ferror(stdout) ? 1 : 0;
}