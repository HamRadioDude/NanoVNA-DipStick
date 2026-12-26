#pragma once
#include "dt_fonts.h"

const dt_font_t *dt_font_source(const dt_font_t *font);
const uint8_t *dt_font_glyph_bitmap(const dt_font_t *font, const dt_glyph_t *glyph);