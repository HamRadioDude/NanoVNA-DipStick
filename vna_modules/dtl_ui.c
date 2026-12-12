/*
 * DipStick Lite: the 2.8" NanoVNA-H (STM32F072, 16 KB RAM, 320x240).
 *
 * Portrait (ports on top, like the H4), drawn straight to the screen with the
 * stock LCD fills and DipStick smooth fonts: the H has no RAM to spare for the
 * H4's display list. Uses H4 themes (defaulting to DAY white), H4 UI icons and
 * graphics (PORT 1/2 calibration diagram, trim/key triangles, wizard badges,
 * backspace arrow, DT logo & QR codes), and (in SMITH=1 builds) Smith and
 * R + jX charts alongside SWR Chart.
 *
 * Included from ui.c, so it uses ui.c's button and touch helpers.
 * GPL v3 or later, like the rest of the firmware.
 */

// Settings kept in the config's spare bytes (same places as the H4 build)
#define L_CFG_PACK   config._reserved[0]   // low nibble: Cable Check coax (0..8); high nibble: theme (0..4, 0 = DAY)
#define L_CFG_FLAGS  config._reserved[1]
#define L_CFG_BAND   config._reserved[2]   // last band used + 1 (0 = none); bit5 power-on menu; bit7 ITU with FLAGS 0x04
#define L_FLAG_ROT_ALT 0x01                // the other portrait orientation
#define L_FLAG_JOG_REV 0x02                // jog direction reversed
#define L_FLAG_ITU0    0x04                // ITU region bit 0 (shared with H4)
#define L_FLAG_METRES  0x20
#define L_BAND_ITU1    0x80
#define L_BAND_PWR_MENU 0x20               // power on to the menu, not the last band (free on Lite: the H4 keeps custom VF bits here)

// Glyphs outside ASCII in dt_font_big / dt_font_smallb
#ifndef OHM
#define OHM    "\x7f"
#define MDOT   "\x80"
#define MINUS  "\x81"
#define NDASH  "\x83"
#endif

// Portrait: the panel is turned a quarter turn (MADCTL), so the screen is
// LCD_HEIGHT wide and LCD_WIDTH tall. Same rotation values as the H4 build.
void lcd_set_rotation(uint8_t r);
#define L_ROT_PORTRAIT      3
#define L_ROT_PORTRAIT_ALT  1
#define L_W        LCD_HEIGHT              // 240
#define L_H        LCD_WIDTH               // 320
#define L_BAR_H    20                      // H4-style status bar (with 1px bottom border)
#define L_KEYS_Y   282                     // soft keys (with 1px accent top rule)
#define L_KEYS_H   (L_H - L_KEYS_Y)        // 38
#define L_ROW_H    26                      // list rows (fits all 10 menu/settings items on one screen)
#define L_ROWS     ((L_KEYS_Y - L_BAR_H) / L_ROW_H)

// Soft-key icon sentinels (drawn as triangles instead of text, like H4)
#define L_KEY_DOWN "\x01"
#define L_KEY_UP   "\x02"

//------------------------------------------------------------------------------
// H4 Themes (same palettes as dt_screens.c; DAY white is index 0 = default)
//------------------------------------------------------------------------------
typedef struct {
  const char *name;
  pixel_t bg, panel, text, strong, muted, border, rule, accent, accent_text,
          on_accent, good, warn, trace_color, band_fill, two_line, star_on;
} l_theme_t;

#define L_THEME_COUNT 5
static const l_theme_t l_themes[L_THEME_COUNT] = {
  { "DAY",
    RGB565(255,255,255), RGB565(241,238,228), RGB565(26,26,26),    RGB565(0,0,0),
    RGB565(94,94,94),    RGB565(138,138,138), RGB565(214,210,198), RGB565(20,70,184),
    RGB565(20,70,184),   RGB565(255,255,255), RGB565(11,122,59),   RGB565(184,80,0),
    RGB565(20,70,184),   RGB565(227,234,248), RGB565(74,154,108),  RGB565(230,165,0) },
  { "DT",
    RGB565(0,0,0),       RGB565(26,26,26),    RGB565(232,232,232), RGB565(255,255,255),
    RGB565(140,140,140), RGB565(90,90,90),    RGB565(38,38,38),    RGB565(255,208,0),
    RGB565(255,208,0),   RGB565(0,0,0),       RGB565(46,224,127),  RGB565(255,158,27),
    RGB565(255,208,0),   RGB565(23,21,10),    RGB565(47,122,85),   RGB565(255,208,0) },
  { "NIGHT",
    RGB565(0,0,0),       RGB565(22,4,4),      RGB565(200,70,58),   RGB565(255,90,74),
    RGB565(122,42,34),   RGB565(74,20,16),    RGB565(34,8,6),      RGB565(200,40,28),
    RGB565(255,106,85),  RGB565(0,0,0),       RGB565(255,138,112), RGB565(255,106,85),
    RGB565(255,90,74),   RGB565(20,3,2),      RGB565(90,26,20),    RGB565(255,208,0) },
  { "PHOSPHOR",
    RGB565(2,10,4),      RGB565(10,31,15),    RGB565(108,240,140), RGB565(184,255,200),
    RGB565(47,122,69),   RGB565(31,90,48),    RGB565(14,42,22),    RGB565(51,255,102),
    RGB565(51,255,102),  RGB565(2,16,6),      RGB565(184,255,200), RGB565(51,255,102),
    RGB565(51,255,102),  RGB565(6,24,11),     RGB565(31,90,48),    RGB565(255,208,0) },
  { "CB SAFE",
    RGB565(0,0,0),       RGB565(20,26,36),    RGB565(232,232,232), RGB565(255,255,255),
    RGB565(140,148,158), RGB565(86,96,108),   RGB565(35,42,51),    RGB565(255,158,27),
    RGB565(255,179,71),  RGB565(0,0,0),       RGB565(77,163,255),  RGB565(255,158,27),
    RGB565(255,158,27),  RGB565(26,20,10),    RGB565(44,92,140),   RGB565(255,208,0) },
};
#define L_BAT_LOW_BG RGB565(210, 36, 36)
#define L_BAT_LOW_FG RGB565(255, 255, 255)
#define L_QR_WHITE   RGB565(255, 255, 255)
#define L_QR_BLACK   RGB565(0, 0, 0)

#define L_THEME_IDX  ((L_CFG_PACK >> 4) % L_THEME_COUNT)
static const l_theme_t *T = &l_themes[0];
// Compatibility aliases for simulator tests referencing C_BG / C_TEXT
#define C_BG   (T->bg)
#define C_TEXT (T->text)

enum { LV_MENU, LV_CHECK, LV_BANDS, LV_TUNE, LV_CHART, LV_CABLE, LV_COAX, LV_CAL_SETUP, LV_CAL_STEP, LV_CAL_DONE, LV_ABOUT, LV_HF, LV_SMITH, LV_RX, LV_KEYPAD, LV_SETTINGS };
// PC link: USB or the board's serial pins, the stock CONNECTION setting. A unit
// that had it on SERIAL before DipStick went in answers nothing over USB, and
// the stock menu that changes it is gone (issue #20), so the menu lists it.
#ifdef DT_LITE_SMITH   // Smith + R + jX charts, in the flash freed by leaving SD card support out
#define LM_SMITH_E LM_SMITH, LM_RX,
#define LM_SMITH_S "Smith Chart", "R + jX Chart",
#else
#define LM_SMITH (-1)
#define LM_RX    (-1)
#define LM_SMITH_E
#define LM_SMITH_S
#endif
// One table for both lists: the main menu is the entries up to Settings, and
// the Settings list is the ones after it (LM_THEME on), as on the H4 (issue #97)
enum { LM_CHECK, LM_TUNE, LM_CHART, LM_SMITH_E LM_HF, LM_CABLE, LM_COAX, LM_CAL, LM_SET, LM_THEME, LM_GEN, LM_ROT, LM_JOG, LM_PWR, LM_ITU, LM_LINK, LM_TOUCH, LM_DFU, LM_ABOUT, LM_COUNT };
#define LM_MAIN_N  LM_THEME                // entries on the main menu
#define LM_SET_N   (LM_COUNT - LM_THEME)   // entries under Settings
static const char *const l_menu[LM_COUNT] = {
  "Antenna Check", "Tune Mode", "SWR Chart", LM_SMITH_S "HF Overview", "Cable Check", "Coax Test", "Calibrate", "Settings",
  "Theme", "Generator", "Screen", "Jog", "Power on", "ITU region", "PC link", "Touch cal", "Firmware", "About"
};

// ITU region, coded as on the H4: 0 or 1 = Region 2, 2 = Region 1, 3 = Region 3
static int l_itu_load(void) {
  int c = ((L_CFG_FLAGS & L_FLAG_ITU0) ? 1 : 0) | ((L_CFG_BAND & L_BAND_ITU1) ? 2 : 0);
  return c == 2 ? DT_ITU_R1 : c == 3 ? DT_ITU_R3 : DT_ITU_R2;
}
static void l_itu_store(int r) {
  L_CFG_FLAGS &= (uint8_t)~L_FLAG_ITU0;
  L_CFG_BAND &= (uint8_t)~L_BAND_ITU1;
  if (r == DT_ITU_R1) L_CFG_BAND |= L_BAND_ITU1;
  else if (r == DT_ITU_R3) { L_CFG_BAND |= L_BAND_ITU1; L_CFG_FLAGS |= L_FLAG_ITU0; }
}

typedef struct { const char *name; freq_t lo, hi; uint8_t slot; } l_calrange_t;
static const l_calrange_t l_cal_ranges[] = {
  {"HF ALL",       1500000,   31000000, 0},
  {"VHF/UHF",     45000000,  475000000, 1},
  {"LoRa/33cm",  800000000, 1000000000, 2},
};
#define L_CAL_PRESETS 3
static const uint8_t l_cal_type[3] = {CAL_OPEN, CAL_SHORT, CAL_LOAD};
static const char *const l_cal_part[3] = {"OPEN", "SHORT", "LOAD"};

static const struct { const char *name; float vf; } l_coax[] = {
  {"RG-58", 0.66f}, {"RG-8X", 0.78f}, {"RG-213", 0.66f}, {"LMR-240", 0.84f}, {"LMR-400", 0.85f},
  {"RG-174", 0.66f}, {"RG-316", 0.69f}, {"RG-6", 0.85f}, {"RG-59", 0.66f},
};
#define L_COAX_COUNT ((int)(sizeof l_coax / sizeof l_coax[0]))
#define L_CFG_COAX   ((L_CFG_PACK & 0x0F) % L_COAX_COUNT)
static void l_set_coax(int c)  { L_CFG_PACK = (uint8_t)((L_CFG_PACK & 0xF0) | ((c) & 0x0F)); }
static void l_set_theme(int t) { L_CFG_PACK = (uint8_t)((L_CFG_PACK & 0x0F) | (((t) & 0x0F) << 4)); }

#define L_KP_LEN   9                       // digits and one point in the number pad
static const freq_t l_tune_steps[] = {1000, 10000, 100000, 1000000};
#define L_TUNE_STEPS 4

static struct {
  bool active, dirty, have, live;       // dirty: draw it all; live: only what a sweep changed
  uint8_t mode, dfu_armed;
  uint8_t view, sel, top;
  uint8_t cal_range, cal_step, cal_warn, cal_bad;
  uint8_t tune_step, cab_done, about_taps, hf_ok;
  // Coax Test: step 0 length, 1 open, 2 short, 3 results
  uint8_t cx_step, cx_lstep, cx_err;
  int16_t cx_len10;                      // real length in tenths of a foot or metre, 0 = not given
  float cx_z0;
  dt_cable_t cx;
  int16_t marker;                        // SWR / Smith / R+jX chart marker point
  freq_t tune_f;
  float tune_swr, tune_r, tune_x, tune_best;
  dt_result_t res;
  dt_cable_t cab;
  // Number pad (issue #68): the TARGET in Antenna Check, or the frequency in Tune Mode
  char kp[L_KP_LEN + 1];
  uint8_t kp_target;                     // 1: opened from Antenna Check, to type the TARGET
  const char *kp_err;
} L;

bool dt_ui_active(void) { return L.active; }
// Wait until nothing touches the screen
static void l_touch_wait_up(void) { while (touch_check() != EVT_TOUCH_NONE) chThdSleepMilliseconds(10); }
// After a tap has been handled. A console command waiting for this thread ends the wait: with a
// touch sent over USB, the `release` that lifts it may be queued behind that command (issue #93).
// It also gives up after 2 seconds, so a panel that reads pressed for good cannot freeze the
// screen (suggested by Specter242, pull request #37). A touch that is still down does nothing.
static void l_touch_wait_up_or_cmd(void) {
  for (int t = 0; t < 200 && touch_check() != EVT_TOUCH_NONE && !dt_console_waiting(); t++) chThdSleepMilliseconds(10);
}

static void l_rotate(void) { lcd_set_rotation((L_CFG_FLAGS & L_FLAG_ROT_ALT) ? L_ROT_PORTRAIT_ALT : L_ROT_PORTRAIT); }

#include "dt_fonts.h"
#include "dt_qr.h"

//------------------------------------------------------------------------------
// Drawing helpers. Text uses the H4's smooth fonts (Atkinson Hyperlegible, see
// dt_fonts.h): smallb for size 1, big for 2 to 4, huge digits for size 5.
// There's no screen buffer on the H, so each string is drawn on its own
// background into the stock spi_buffer a few rows at a time and sent to the
// screen: no extra RAM, and it paints its own background (no flicker).
//------------------------------------------------------------------------------
#define L_NOINLINE __attribute__((noinline))
L_NOINLINE static void l_fill(int x, int y, int w, int h, pixel_t c) {
  if (w <= 0 || h <= 0) return;
  background_color = c;
  lcd_fill(x, y, w, h);
}
L_NOINLINE static void l_frame(int x, int y, int w, int h, int t, pixel_t c) {
  l_fill(x, y, w, t, c);
  l_fill(x, y + h - t, w, t, c);
  l_fill(x, y + t, t, h - 2 * t, c);
  l_fill(x + w - t, y + t, t, h - 2 * t, c);
}
L_NOINLINE static void l_fr1(int x, int y, int w, int h) { l_frame(x, y, w, h, 1, T->border); }
L_NOINLINE static void l_hline(int y, pixel_t c) { l_fill(0, y, L_W, 1, c); }
L_NOINLINE static void l_hero(int h) {
  l_fill(0, L_BAR_H, L_W, h - 1, T->panel);
  l_fill(0, L_BAR_H, 4, h - 1, T->accent);
  l_hline(L_BAR_H + h - 1, T->border);
}

// H4 vector icons (pure l_fill scanlines: 0 extra RAM)
// dir: 0 down, 1 up, 2 right, 3 left
L_NOINLINE static void l_tri(int cx, int cy, int s, int dir, pixel_t c) {
  int span = s + 1, d = s ? s : 1;
  if (dir < 2) {
    int y0 = cy - span / 2;
    for (int r = 0; r < span; r++) {
      int hw = (dir ? r : s - r) * s / d;
      l_fill(cx - hw, y0 + r, hw * 2 + 1, 1, c);
    }
  } else {
    int x0 = cx - span / 2, x1 = cx + span / 2;
    for (int r = -s; r <= s; r++) {
      int ar = r < 0 ? -r : r;
      int len = span - ar * span / d;
      if (len < 1) len = 1;
      l_fill(dir == 2 ? x0 : x1 - len + 1, cy + r, len, 1, c);
    }
  }
}
#define l_tri_down(cx, cy, s, c)  l_tri((cx), (cy), (s), 0, (c))
#define l_tri_up(cx, cy, s, c)    l_tri((cx), (cy), (s), 1, (c))
#define l_tri_right(cx, cy, s, c) l_tri((cx), (cy), (s), 2, (c))
#define l_tri_left(cx, cy, s, c)  l_tri((cx), (cy), (s), 3, (c))
L_NOINLINE static void l_check(int x, int y, int s, int t, pixel_t c) {
  int mx = x + s / 3, my = y + s - s / 5;
  int n1 = mx - x, y0 = y + s / 2;
  for (int i = 0; i <= n1; i++)
    l_fill(x + i, y0 + (my - y0) * i / (n1 ? n1 : 1), t, t, c);
  int n2 = (x + s) - mx;
  for (int i = 0; i <= n2; i++)
    l_fill(mx + i, my - (my - y) * i / (n2 ? n2 : 1), t, t, c);
}
L_NOINLINE static void l_warn_icon(int cx, int y, int h, pixel_t fg, pixel_t bg) {
  for (int r = 0; r < h; r++) {
    int hw = r * (h / 2 + 2) / (h > 1 ? h - 1 : 1);
    l_fill(cx - hw, y + r, hw * 2 + 1, 1, fg);
  }
  l_fill(cx - 1, y + h / 3, 2, h / 3 + 1, bg);
  l_fill(cx - 1, y + h - 4, 2, 2, bg);
}
L_NOINLINE static void l_info_icon(int x, int y, pixel_t c) {
  l_frame(x, y, 16, 16, 1, c);
  l_fill(x + 7, y + 3, 2, 2, c);
  l_fill(x + 7, y + 7, 2, 6, c);
}
static void l_bs_icon(int cx, int cy, pixel_t c) {
  l_tri_left(cx - 5, cy, 7, c);
  l_fill(cx - 1, cy - 3, 12, 7, c);
}

static const dt_glyph_t *l_glyph(const dt_font_t *f, uint8_t ch) {
  if (ch < f->first || ch > f->last) return NULL;
  return &f->g[ch - f->first];
}
// The rows a font's printable characters use: y in l_text is the top of these,
// so a size keeps about the height the stock font had (12, 20, 50 px)
typedef struct { int8_t top, h; } l_box_t;
static l_box_t l_font_box(const dt_font_t *f) {
  static const dt_font_t *cf[3];                 // worked out once per font
  static l_box_t cb[3];
  for (int i = 0; i < 3; i++) if (cf[i] == f) return cb[i];
  int top = 127, bot = -127;
  for (int ch = 0x21; ch <= 0x7e && ch <= f->last; ch++) {
    const dt_glyph_t *g = l_glyph(f, ch);
    if (!g || !g->w) continue;
    if (g->yo < top) top = g->yo;
    if (g->yo + g->h > bot) bot = g->yo + g->h;
  }
  l_box_t r = {(int8_t)top, (int8_t)(bot - top)};
  for (int i = 0; i < 3; i++) if (!cf[i]) { cf[i] = f; cb[i] = r; break; }
  return r;
}
// A string ends at '\0' or '\n' (l_lines draws one line per '\n')
#define L_END(c) ((c) == 0 || (c) == '\n')
static const dt_font_t *l_font(int size, const char *s) {
  if (size < 2) return &dt_font_smallb;        // bold: thin 11px text is hard to read on the 2.8" screen
  if (size < 5) return &dt_font_big;
  for (const char *p = s; !L_END(*p); p++) {     // huge has digits, '.', '-', H, I only
    const dt_glyph_t *g = l_glyph(&dt_font_huge, (uint8_t)*p);
    if (*p != ' ' && (!g || !g->w)) return &dt_font_big;
  }
  return &dt_font_huge;
}
static int l_font_h(int size) {
  static int8_t h[3];
  int i = size < 2 ? 0 : size < 5 ? 1 : 2;
  if (!h[i]) h[i] = l_font_box(i == 0 ? &dt_font_smallb : i == 1 ? &dt_font_big : &dt_font_huge).h;
  return h[i];
}
static int l_width_f(const dt_font_t *f, const char *s) {
  int w = 0;
  for (; !L_END(*s); s++) { const dt_glyph_t *g = l_glyph(f, (uint8_t)*s); if (g) w += g->adv; }
  return w;
}
#ifndef L_COUNT
#define L_COUNT(n) do {} while (0)          // the simulator counts decoded pixels here
#endif
#define L_SWAP(v) ((uint16_t)(((v) >> 8) | ((v) << 8)))
#define L_RLE_KEEP 16                         // run-length decoders kept between strips
// Text at x (align: 0 left, 1 centre, 2 right), y = top of the letters
DT_HOT static int l_text(int x, int y, int align, int size, pixel_t fg, pixel_t bg, const char *s) {
  const dt_font_t *f = l_font(size, s);
  l_box_t bx = l_font_box(f);
  int w = l_width_f(f, s);
  if (align == 1) x -= w / 2; else if (align == 2) x -= w;
  if (w <= 0) return 0;
  if (x < 0) x = 0;
  if (x + w > L_W) w = L_W - x;
  // 16 shades from the background to the text colour (kept for the last pair:
  // most text on a screen shares its colours)
  static pixel_t ramp[16], r_fg = 1, r_bg = 1;
  if (fg != r_fg || bg != r_bg) {
    uint16_t F = L_SWAP(fg), B = L_SWAP(bg);
    for (int a = 0; a < 16; a++) {
      int r = ((F >> 11) * a + (B >> 11) * (15 - a) + 7) / 15;
      int g = (((F >> 5) & 63) * a + ((B >> 5) & 63) * (15 - a) + 7) / 15;
      int b = ((F & 31) * a + (B & 31) * (15 - a) + 7) / 15;
      ramp[a] = L_SWAP((uint16_t)(r << 11 | g << 5 | b));
    }
    r_fg = fg; r_bg = bg;
  }
  // Run-length fonts can't jump to a row: each character's decoder (byte,
  // pixel) carries on from where the last strip stopped
  uint16_t rle_i[L_RLE_KEEP], rle_pos[L_RLE_KEEP];
  if (f->rle) for (int k = 0; k < L_RLE_KEEP; k++) rle_i[k] = rle_pos[k] = 0;
  int rows = SPI_BUFFER_SIZE / w;
  for (int r0 = 0; r0 < bx.h; r0 += rows) {
    int rh = bx.h - r0 < rows ? bx.h - r0 : rows;
    pixel_t *buf = spi_buffer;
    for (int i = 0; i < w * rh; i++) buf[i] = bg;
    int gx = 0, k = 0;
    for (const char *p = s; !L_END(*p); p++, k++) {
      const dt_glyph_t *g = l_glyph(f, (uint8_t)*p);
      if (!g) continue;
      // glyph rows that fall in this strip: strip row r is glyph row (bx.top + r0 + r - yo)
      int gr0 = bx.top + r0 - g->yo, gr1 = gr0 + rh;
      if (gr0 < 0) gr0 = 0;
      if (gr1 > g->h) gr1 = g->h;
      if (g->w && gr0 < gr1) {
        const uint8_t *d = f->bits + g->off;
        int ox = gx + g->xo, oy = g->yo - bx.top - r0, gw = g->w;
        if (!f->rle) {
          // 2 pixels a byte: start straight at the first row in the strip
          for (int row = gr0; row < gr1; row++) {
            if ((unsigned)(oy + row) >= (unsigned)rh) continue;
            pixel_t *line = buf + (oy + row) * w + ox;
            int pos = row * gw;
            L_COUNT(gw);
            for (int col = 0; col < gw; col++, pos++) {
              int a = (pos & 1) ? (d[pos >> 1] & 15) : (d[pos >> 1] >> 4);
              if (a && (unsigned)(ox + col) < (unsigned)w) line[col] = ramp[a];
            }
          }
        } else {
          // Runs: byte = shade << 4 | (length - 1). Walk them in order, keeping
          // row and column as we go (the H's chip has no divide instruction)
          bool keep = k < L_RLE_KEEP;
          int i = keep ? rle_i[k] : 0, pos = keep ? rle_pos[k] : 0, end = gr1 * gw;
          int row = pos / gw, col = pos - row * gw, si = -1, sp = 0;
          pixel_t *line = buf + (oy + row) * w + ox;
          while (pos < end) {
            uint8_t v = d[i];
            int a = v >> 4, n = (v & 15) + 1;
            if (pos + n > end) { si = i; sp = pos; }   // runs on into the next strip: start there again
            i++; pos += n;
            L_COUNT(n);
            while (n--) {
              if (a && row >= gr0 && (unsigned)(ox + col) < (unsigned)w && (unsigned)(oy + row) < (unsigned)rh)
                line[col] = ramp[a];
              if (++col == gw) { col = 0; row++; line += w; }
            }
          }
          if (keep) { rle_i[k] = si >= 0 ? si : i; rle_pos[k] = si >= 0 ? sp : pos; }
        }
      }
      gx += g->adv;
    }
    lcd_bulk(x, y + r0, w, rh);
  }
  return w;
}
// Compact 4-register-argument drawing helpers (zero stack pushes on Cortex-M0)
L_NOINLINE static void l_bg(int x, int y, int w, int h) { l_fill(x, y, w, h, T->bg); }
L_NOINLINE static void l_fp(int x, int y, int w, int h) { l_fill(x, y, w, h, T->panel); }
L_NOINLINE static void l_fa(int x, int y, int w, int h) { l_fill(x, y, w, h, T->accent); }
L_NOINLINE static void l_clr(void) { l_bg(0, L_BAR_H, L_W, L_KEYS_Y - L_BAR_H); }
L_NOINLINE static int  l_t1(int x, int y, pixel_t fg, const char *s)  { return l_text(x, y, 0, 1, fg, T->bg, s); }
L_NOINLINE static void l_t2(int x, int y, pixel_t fg, const char *s)  { l_text(x, y, 0, 2, fg, T->bg, s); }
L_NOINLINE static void l_tr1(int x, int y, pixel_t fg, const char *s) { l_text(x, y, 2, 1, fg, T->bg, s); }
L_NOINLINE static void l_tc1(int x, int y, pixel_t fg, const char *s) { l_text(x, y, 1, 1, fg, T->bg, s); }
L_NOINLINE static void l_tp1(int x, int y, pixel_t fg, const char *s) { l_text(x, y, 0, 1, fg, T->panel, s); }
L_NOINLINE static void l_tp2(int x, int y, pixel_t fg, const char *s) { l_text(x, y, 0, 2, fg, T->panel, s); }
// Lines of small text, one per '\n', each step pixels below the last
L_NOINLINE static void l_lines(int x, int y, pixel_t fg, int step, const char *s) {
  for (;;) {
    l_t1(x, y, fg, s);
    while (!L_END(*s)) s++;
    if (!*s++) return;
    y += step;
  }
}
// True while redrawing after a sweep: the screen is not cleared first, values are
// redrawn in place (text paints its own background), so nothing blinks
static bool l_live;
// Text in a fixed-width field: the text, then the rest of the field cleared,
// so a shorter new value leaves nothing of the old one behind
L_NOINLINE static void l_textf(int x, int y, int align, int size, pixel_t fg, pixel_t bg, int fw, const char *s) {
  int w = l_text(x, y, align, size, fg, bg, s), h = l_font_h(size);
  if (w >= fw) return;
  int x0 = align == 1 ? x - fw / 2 : align == 2 ? x - fw : x;
  int tx = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
  if (tx > x0) l_fill(x0, y, tx - x0, h, bg);
  if (tx + w < x0 + fw) l_fill(tx + w, y, x0 + fw - tx - w, h, bg);
}
#define L_XY(x, y)            (((uint32_t)(uint16_t)(x) << 16) | (uint16_t)(y))
#define L_TF(al, sz, fw, pnl) (((uint32_t)(fw) << 7) | ((pnl) ? 64u : 0u) | ((uint32_t)(sz) << 2) | (uint32_t)(al))
L_NOINLINE static void l_tf4(uint32_t xy, uint32_t spec, pixel_t fg, const char *s) {
  l_textf((int)(xy >> 16), (int)(xy & 0xFFFF), (int)(spec & 3), (int)((spec >> 2) & 7),
          fg, (spec & 64) ? T->panel : T->bg, (int)(spec >> 7), s);
}

L_NOINLINE static void l_fmt_mhz(char *b, int n, freq_t f) { plot_printf(b, n, "%.3f MHz", (float)f / 1e6f); }
L_NOINLINE static void l_fmt_swr(char *b, int n, float v) {
  if (v > 0 && v < 9.995f) plot_printf(b, n, "%.2f", v); else strcpy(b, "HI");
}
L_NOINLINE static void l_fmt_z(char *b, int n, const char *pfx, float r, float x) {
  plot_printf(b, n, "%s%.1f %s j%.1f " OHM, pfx, r, x < 0 ? MINUS : "+", x < 0 ? -x : x);
}
L_NOINLINE static void l_fmt_rl(char *b, int n, const char *pfx, float v) {
  if (v > 1.0005f && v < 99.0f) {
    float g = (v - 1.0f) / (v + 1.0f);
    plot_printf(b, n, "%s%.1f dB", pfx, -2.0f * vna_log10f_x_10(g));
  } else strcpy(b, *pfx ? "" : "-");
}

// Calibration PORT 1 big arrow + PORT 2 SMA connector diagram (H4 style, top 64 px)
static void l_port_arrow(void) {
  l_bg(0, 0, L_W, 64);
  // PORT 2 SMA connector silhouette (top left)
  l_fill(36, 0, 14, 7, T->border);
  l_fill(39, 7, 8, 4, T->border);
  l_tc1(43, 16, T->muted, "PORT 2");
  l_tc1(43, 29, T->muted, "not used");
  // PORT 1 big upward arrow pointing at top-right SMA port
  for (int r = 0; r <= 22; r++) {
    int hw = r * 18 / 22;
    l_fa(210 - hw, 2 + r, hw * 2 + 1, 1);
  }
  l_fa(202, 24, 16, 35);
  l_text(186, 18, 2, 2, T->accent_text, T->bg, "PORT 1");
  l_tr1(186, 40, T->muted, "S11 " MDOT " top right");
}

// Battery, at the right end of the status bar: percent from the cell voltage, on the
// same scale as the H4 build (3.2 V = 0 %, 4.1 V = 100 %), white on red at 10 % or
// less. Nothing is drawn on boards that cannot measure it (older NanoVNA-H boards
// without diode D2: adc_vbat_read() gives -1). The reading is cached for 5 s.
static int16_t l_bat_pct = -1;               // percent in the title bar now (-1: none)
static int     l_bat_w;                      // width kept for it (0: none)
static void l_battery(void) {
  int v = adc_vbat_read(), p = -1;
  if (v > 0) { p = (v - 3200) * 100 / 900; if (p < 0) p = 0; if (p > 100) p = 100; }
  if (l_live && p == l_bat_pct) return;      // after a sweep: redraw only when it changed
  l_bat_pct = p;
  l_bat_w = p < 0 ? 0 : l_width_f(&dt_font_smallb, "100%");
  if (p < 0) return;
  char b[6];
  plot_printf(b, sizeof b, "%d%c", p, '%');
  int cell_w = l_bat_w + 8;
  int cx = L_W - cell_w;
  bool low = p <= 10;
  pixel_t bg = low ? L_BAT_LOW_BG : T->bg;
  pixel_t fg = low ? L_BAT_LOW_FG : T->text;
  l_fill(cx - 1, 0, 1, L_BAR_H - 1, T->border);
  l_fill(cx, 0, cell_w, L_BAR_H - 1, bg);
  l_textf(L_W - 4, 5, 2, 1, fg, bg, l_bat_w, b);
}

// H4-style status bar: DT accent badge, title on bg, right-side bordered cells
L_NOINLINE static void l_title_c(const char *t, const char *right, pixel_t rc) {
  if (!l_live) {
    l_bg(0, 0, L_W, L_BAR_H - 1);
    l_fa(0, 0, 24, L_BAR_H - 1);
    l_text(12, 5, 1, 1, T->on_accent, T->accent, "DT");
    int tw = l_t1(28, 5, T->accent_text, t);
    l_fill(28 + tw + 5, 0, 1, L_BAR_H - 1, T->border);
    l_hline(L_BAR_H - 1, T->border);
  }
  l_battery();
  if (!l_live && right) {
    int r = L_W - (l_bat_w ? l_bat_w + 9 : 0);
    int rw = l_width_f(&dt_font_smallb, right);
    int rx = r - rw - 8;
    l_fill(rx - 1, 0, 1, L_BAR_H - 1, T->border);
    l_tr1(r - 4, 5, rc, right);
  }
}
L_NOINLINE static void l_title(const char *t, const char *right) { l_title_c(t, right, T->text); }
L_NOINLINE static void l_title0(const char *t) { l_title_c(t, NULL, T->text); }

#ifndef L_KEYS_HOOK
#define L_KEYS_HOOK(k) do {} while (0)      // the simulator notes the key labels here
#endif
// The four soft keys (H4 style: accent top rule, framed panel buttons, accent main key,
// and triangle arrow icons for L_KEY_DOWN / L_KEY_UP).
L_NOINLINE static void l_keys5(const char *a, const char *b, const char *c, const char *d, bool main) {
  const char *k[4] = {a, b, c, d};
  L_KEYS_HOOK(k);
  if (l_live) return;
  int w = L_W / 4;
  l_hline(L_KEYS_Y, T->accent);
  l_bg(0, L_KEYS_Y + 1, L_W, L_KEYS_H - 1);
  for (int i = 0; i < 4; i++) {
    if (!k[i]) continue;
    bool acc = main && i == 3;
    int bx = i * w + 2, by = L_KEYS_Y + 4, bw = w - 4, bh = L_KEYS_H - 7;
    pixel_t bg = acc ? T->accent : T->panel;
    pixel_t fg = acc ? T->on_accent : T->accent_text;
    l_fill(bx, by, bw, bh, bg);
    if (!acc) l_fr1(bx, by, bw, bh);
    if (k[i][0] == L_KEY_DOWN[0])    l_tri_down(bx + bw / 2, by + bh / 2, 7, fg);
    else if (k[i][0] == L_KEY_UP[0]) l_tri_up(bx + bw / 2, by + bh / 2, 7, fg);
    else l_text(bx + bw / 2, by + (bh - l_font_h(1)) / 2, 1, 1, fg, bg, k[i]);
  }
}
L_NOINLINE static void l_keys_m(const char *b, const char *c, const char *d) { l_keys5("MENU", b, c, d, true); }
#define l_keys(a, b, c, d)       l_keys5(a, b, c, d, true)
#define l_keys_plain(a, b, c, d) l_keys5(a, b, c, d, false)

// "Measuring..." where the soft keys are, while a blocking sweep runs
static void l_busy(void) {
  T = &l_themes[L_THEME_IDX];
  l_hline(L_KEYS_Y, T->accent);
  l_bg(0, L_KEYS_Y + 1, L_W, L_KEYS_H - 1);
  l_tc1(L_W / 2, L_KEYS_Y + 14, T->accent_text, "Measuring...");
}

static bool l_cal_ok(void) { return (cal_status & CALSTAT_APPLY) != 0; }
static bool l_any_cal(void) { return dt_any_cal_slot() >= 0; }

static int l_stars(float swr) {
  if (!(swr < 3.005f)) return 0;
  return swr < 1.205f ? 5 : swr < 1.505f ? 4 : swr < 2.005f ? 3 : swr < 2.505f ? 2 : 1;
}
// Five rating squares on a given background (gold on DAY white theme, yellow on dark themes)
L_NOINLINE static void l_draw_stars_bg(int x, int y, int n, pixel_t bg) {
  pixel_t off = T->border;
  for (int i = 0; i < 5; i++) {
    l_fill(x + i * 14, y, 10, 10, i < n ? T->star_on : off);
    if (i < 4) l_fill(x + i * 14 + 10, y, 4, 10, bg);
  }
}

//------------------------------------------------------------------------------
// Bands and sweeps
//------------------------------------------------------------------------------
static void l_go(uint8_t v, uint8_t sel) {
  // A list opens on the page UP/DOWN would show
  L.view = v; L.sel = sel; L.top = sel - sel % L_ROWS; L.dirty = true; L.about_taps = 0; L.dfu_armed = 0;
}

static void l_open_band(int b) {
  dt_enter();
  dt_select_band(b);
  if ((L_CFG_BAND & 0x1F) != b + 1) {
    L_CFG_BAND = (uint8_t)((L_CFG_BAND & ~0x1F) | ((b + 1) & 0x1F));
    config_save();
  }
  L.have = false;
  L.marker = sweep_points / 2;
}

static void l_band_step(int dir) {
  int b = dt_band + dir;
  if (b < 0) b = DT_BAND_COUNT - 1;
  if (b >= DT_BAND_COUNT) b = 0;
  l_open_band(b);
  L.dirty = true;
}

static void l_tune_apply(void) {
  dt_tune_set(L.tune_f);
  L.tune_best = 0;
  L.live = true;
}

static void l_tune_open(void) {
  freq_t f = dt_band >= 0 ? (dt_target_freq ? dt_target_freq : dt_band_center(dt_band)) : 14200000;
  if (L.have && (L.res.flags & 0x80) && !(L.res.flags & 0x40) && L.res.f_dip >= frequency0 && L.res.f_dip <= frequency1) f = L.res.f_dip;
  L.tune_step = f >= 100000000 ? 2 : 1;
  freq_t st = l_tune_steps[L.tune_step];
  L.tune_f = (f + st / 2) / st * st;
  dt_enter();
  dt_tune_reset();
  l_tune_apply();
  l_go(LV_TUNE, 0);
}

static void l_tune_leave(void) {
  set_sweep_points(SWEEP_POINTS_MAX);
  if (dt_band >= 0) dt_select_band(dt_band);
}

//------------------------------------------------------------------------------
// Number pad (issue #68): type the TARGET in Antenna Check, or the frequency in
// Tune Mode, then kHz or MHz. As on the H4.
//------------------------------------------------------------------------------
#define L_KP_Y     92                            // top of the 3 x 4 pad
#define L_KP_ROW_H ((L_KEYS_Y - L_KP_Y) / 4)
static const char l_kp_keys[12] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '.', '0', '<'};

static void l_kp_open(uint8_t target) {
  L.kp[0] = 0; L.kp_err = NULL; L.kp_target = target;
  l_go(LV_KEYPAD, 0);
}
static void l_kp_press(char c) {
  int n = strlen(L.kp);
  L.kp_err = NULL;
  if (c == '<') { if (n) L.kp[n - 1] = 0; }
  else if (n < L_KP_LEN && (c != '.' || !strchr(L.kp, '.'))) { L.kp[n] = c; L.kp[n + 1] = 0; }
  L.live = true;
}
// The typed text times unit (1000 or 1000000) in Hz; all ones when it is too big for a frequency
static freq_t l_kp_value(uint32_t unit) {
  uint32_t whole = 0, frac = 0, scale = unit, top = 0xFFFFFFFFu / unit;
  bool point = false;
  for (const char *p = L.kp; *p; p++) {
    if (*p == '.') { point = true; continue; }
    uint32_t d = (uint32_t)(*p - '0');
    if (point) { scale /= 10; frac += d * scale; }
    else if ((whole = whole * 10 + d) >= top) return 0xFFFFFFFFu;
  }
  return whole * unit + frac;
}
static void l_kp_enter(uint32_t unit) {
  uint8_t back = L.kp_target ? LV_CHECK : LV_TUNE;
  if (!L.kp[0]) { l_go(back, 0); return; }       // nothing typed: back unchanged
  freq_t f = l_kp_value(unit);
  if (L.kp_target) {                             // the TARGET: anywhere in the sweep on screen
    if (f < frequency0 || f > frequency1) { L.kp_err = "Outside this band's sweep"; L.live = true; return; }
    dt_target_freq = f;
    l_go(back, 0);
    return;
  }
  if (f < 10000 || f > FREQUENCY_MAX) { L.kp_err = f < 10000 ? "Too low: 10 kHz or more" : "Too high for this unit"; L.live = true; return; }
  L.tune_f = f;
  while (L.tune_step > 0 && l_tune_steps[L.tune_step] > f / 10) L.tune_step--;   // a step that fits
  l_go(back, 0);
  l_tune_apply();
}

//------------------------------------------------------------------------------
// HF Overview: one sweep over the HF ALL calibration range, with the best SWR in
// each HF band. For multiband antennas (EFHW, fan dipole, random wire): see every
// band at once, then CHECK opens one in Antenna Check to trim it. The HF bands are dt_bands[0..9].
//------------------------------------------------------------------------------
#define L_HF_LO    1500000
#define L_HF_HI   31000000
#define L_HF_BANDS 10
static void l_hf_open(void) {
  int s = dt_cal_slot_for(L_HF_LO, L_HF_HI);
  L.hf_ok = s >= 0;
  L.have = false;
  if (L.hf_ok) {
    load_properties(s);
    set_sweep_points(SWEEP_POINTS_MAX);
    set_sweep_frequency(ST_START, L_HF_LO);
    set_sweep_frequency(ST_STOP, L_HF_HI);
    dt_enter();
  }
  L.marker = sweep_points / 2;
  l_go(LV_HF, 0);
}
// Lowest SWR inside band b. The 60, 30, 17 and 12 m bands are narrower than one
// sweep step (about 295 kHz): for those, the curve between the two points around
// the band centre.
static float l_hf_best(int b) {
  freq_t lo = dt_band_lo(b), hi = dt_band_hi(b);
  int n = sweep_points;
  float best = INFINITY;
  bool in = false;
  for (int i = 0; i < n; i++) {
    freq_t f = getFrequency(i);
    if (f >= lo && f <= hi) { float v = dt_swr_point(i); in = true; if (v < best) best = v; }
  }
  if (in || n < 2 || frequency1 <= frequency0) return best;
  float pos = (float)(lo / 2 + hi / 2 - frequency0) * (n - 1) / (float)(frequency1 - frequency0);
  int i = (int)pos;
  float a = dt_swr_point(i), c = dt_swr_point(i + 1);
  if (!(a < 1e6f && c < 1e6f)) return INFINITY;            // either side off the scale: HIGH
  return a + (c - a) * (pos - i);
}
// The HF band at f, or the nearest one
static int l_hf_band_at(freq_t f) {
  int best = 0; freq_t bd = 0xFFFFFFFFU;
  for (int b = 0; b < L_HF_BANDS; b++) {
    freq_t lo = dt_band_lo(b), hi = dt_band_hi(b);
    if (f >= lo && f <= hi) return b;
    freq_t d = f < lo ? lo - f : f - hi;
    if (d < bd) { bd = d; best = b; }
  }
  return best;
}
static void l_hf_zoom(void) {
  if (!L.hf_ok) { l_go(LV_CAL_SETUP, 0); return; }
  l_open_band(l_hf_band_at(getFrequency(L.marker)));
  l_go(LV_CHECK, 0);
}

//------------------------------------------------------------------------------
// Calibration wizard (same part checks as the H4)
//------------------------------------------------------------------------------
static uint8_t l_cal_check(uint8_t step) {
  int n = sweep_points, v_load = 0, v_open = 0, v_short = 0, v_openload = 0;
  if (step == 0) return 0;
  for (int i = 0; i < n; i++) {
    const float *o = cal_data[CAL_OPEN][i], *s = cal_data[CAL_SHORT][i], *l = cal_data[CAL_LOAD][i];
    float span2 = (o[0] - s[0]) * (o[0] - s[0]) + (o[1] - s[1]) * (o[1] - s[1]);
    if (step == 1) {
      float sum2 = (o[0] + s[0]) * (o[0] + s[0]) + (o[1] + s[1]) * (o[1] + s[1]);
      if (sum2 <= 0.81f * span2) continue;                             // |o + s| <= 0.9 |o - s|: not clearly wrong
      float mo2 = o[0] * o[0] + o[1] * o[1], ms2 = s[0] * s[0] + s[1] * s[1];
      if (s[0] * o[0] + s[1] * o[1] > 0 && mo2 < 4 * ms2 && ms2 < 4 * mo2) v_open++;   // the same part twice
      else if (ms2 < mo2) v_load++;                                    // this step read far smaller: a load
      else v_openload++;                                               // the OPEN step read far smaller
    } else {
      float dopen = (l[0] - o[0]) * (l[0] - o[0]) + (l[1] - o[1]) * (l[1] - o[1]);
      float dshort = (l[0] - s[0]) * (l[0] - s[0]) + (l[1] - s[1]) * (l[1] - s[1]);
      if (dopen < dshort) {                                            // within a quarter of the way: that part again
        if (dopen < 0.0625f * span2) {
          float sum2 = (o[0] + s[0]) * (o[0] + s[0]) + (o[1] + s[1]) * (o[1] + s[1]);
          if (sum2 <= 0.16f * span2) v_open++;                         // OPEN and SHORT were a clear pair: this is the OPEN again
          else v_openload++;                                           // not clear which of the two was wrong
        }
      }
      else if (dshort < 0.0625f * span2) v_short++;
    }
  }
  int half = n / 2;
  if (step == 2 && v_open + v_openload > half) return v_openload > v_open ? 4 : 1;
  if (v_openload > half) return 4;
  if (v_load > half) return 3;
  if (v_open > half) return 1;
  if (v_short > half) return 2;
  return 0;
}

static void l_render(void);

static void l_cal_begin(uint8_t r) {
  L.cal_range = r;
  set_sweep_points(SWEEP_POINTS_MAX);
  set_sweep_frequency(ST_START, l_cal_ranges[r].lo);
  set_sweep_frequency(ST_STOP, l_cal_ranges[r].hi);
  cal_status = 0;
  L.cal_step = L.cal_warn = 0;
  l_go(LV_CAL_STEP, 0);
}

static void l_cal_advance(void) {
  L.cal_warn = 0;
  if (L.cal_step < 2) { L.cal_step++; L.dirty = true; return; }
  cal_done();
  dt_cal_repair();
  uint8_t slot = l_cal_ranges[L.cal_range].slot;
  current_props._reserved = 0;
  L.cal_bad = caldata_save(slot) != 0 || !caldata_verify(slot);
  l_go(LV_CAL_DONE, 0);
}

static void l_cal_measure(void) {
  l_busy();
  cal_collect(l_cal_type[L.cal_step]);
  L.cal_warn = l_cal_check(L.cal_step);
  if (!L.cal_warn) l_cal_advance();
  L.dirty = true;
}

//------------------------------------------------------------------------------
// Cable Check: length and far end, from the HF (or VHF) calibration sweep
//------------------------------------------------------------------------------
static void l_cable_measure(void) {
  l_busy();
  int s = dt_cal_slot_for(3000000, 28000000);
  if (s < 0) s = dt_cal_slot_for(50000000, 200000000);
  L.cab.flags = 0;
  if (s >= 0) {
    load_properties(s);
    dt_sweep_now(cal_frequency0, cal_frequency1, SWEEP_POINTS_MAX);
    dt_cable_analyze(&L.cab, cal_frequency0, cal_frequency1);
  }
  L.cab_done = 1;
  if (dt_band >= 0) dt_select_band(dt_band);
  L.dirty = true;
}

//------------------------------------------------------------------------------
// Coax Test: velocity factor from a known length, impedance from open and short
//------------------------------------------------------------------------------
#define L_CX_NOCAL   1
#define L_CX_LOADED  2
#define L_CX_LONG    3
#define L_CX_NOSHORT 4
#define L_CX_SHORTED 5
static const int16_t l_cx_steps[3] = {1, 10, 100};   // 0.1, 1, 10 ft or m

static void l_cx_restore(void) {
  if (dt_band >= 0) dt_select_band(dt_band);
  else { int sl = dt_any_cal_slot(); if (sl >= 0) load_properties(sl); }
}
static void l_cx_open(void) {
  l_busy();
  L.cx_err = 0;
  if (dt_coaxtest_open(&L.cx) < 0) L.cx_err = L_CX_NOCAL;
  else if (!(L.cx.flags & DT_CABLE_VALID)) L.cx_err = L_CX_NOCAL;
  else if (L.cx.flags & DT_CABLE_LOADED) L.cx_err = L_CX_LOADED;
  else if (L.cx.flags & DT_CABLE_ALIAS) L.cx_err = L_CX_LONG;
  else if (L.cx.flags & DT_CABLE_SHORT) L.cx_err = L_CX_SHORTED;
  else L.cx_step = 2;
  l_cx_restore();
  L.dirty = true;
}
static void l_cx_short(void) {
  l_busy();
  dt_cable_t c;
  float z = dt_coaxtest_z0(&c);
  L.cx_err = 0;
  if (z < 0) L.cx_err = L_CX_NOSHORT;
  else { L.cx_z0 = z; L.cx_step = 3; }
  l_cx_restore();
  L.dirty = true;
}
// Real length in metres, 0 if not given
static float l_cx_len_m(void) {
  float v = L.cx_len10 / 10.0f;
  return (L_CFG_FLAGS & L_FLAG_METRES) ? v : v / 3.28084f;
}

//------------------------------------------------------------------------------
// Screens
//------------------------------------------------------------------------------
static void l_list(const char *title, const char *right, pixel_t rc, bool numbered, int n,
                   const char *(*label)(int), const char *(*value)(int)) {
  if (L.sel < L.top) L.top = L.sel;
  if (L.sel >= L.top + L_ROWS) L.top = L.sel - L_ROWS + 1;
  l_title_c(title, right, rc);
  int fh2 = l_font_h(2), fh1 = l_font_h(1);
  for (int r = 0; r < L_ROWS; r++) {
    int i = L.top + r, y = L_BAR_H + r * L_ROW_H;
    bool on = i == L.sel && i < n;
    pixel_t bg = on ? T->panel : T->bg;
    l_fill(0, y, L_W, L_ROW_H, bg);
    if (i >= n) continue;
    if (on) l_fa(0, y, 4, L_ROW_H - 1);
    else    l_fill(0, y + L_ROW_H - 1, L_W, 1, T->rule);
    int lx = 10;
    if (numbered) {
      int num = i + 1;
      char nb[3] = {(char)('0' + num / 10), (char)('0' + num % 10), 0};
      l_text(lx, y + (L_ROW_H - fh1) / 2, 0, 1, T->muted, bg, nb);
      lx += 18;
    }
    l_text(lx, y + (L_ROW_H - fh2) / 2, 0, 2, on ? T->accent_text : T->text, bg, label(i));
    int rx = L_W - 8;
    if (on) { l_tri_right(L_W - 10, y + L_ROW_H / 2, 4, T->accent_text); rx = L_W - 18; }
    if (value) {
      const char *v = value(i);
      if (v) {
        pixel_t vc = !strcmp(v, "OK") ? T->good : !strcmp(v, "NO CAL") ? T->warn : (on ? T->accent_text : T->muted);
        l_text(rx, y + (L_ROW_H - fh1) / 2, 2, 1, vc, bg, v);
      }
    }
  }
  // the strip between the last row and the keys: clear what the last screen left there
  l_bg(0, L_BAR_H + L_ROWS * L_ROW_H, L_W, L_KEYS_Y - L_BAR_H - L_ROWS * L_ROW_H);
}

static const char *l_menu_label(int i) { return l_menu[i]; }
static const char *l_menu_value(int i) {
  static const char *const gen[3] = {"Si5351", "MS5351", "SWC5351"};
  if ((i == LM_CHECK || i == LM_CHART || i == LM_SMITH || i == LM_RX) && dt_band >= 0) return dt_bands[dt_band].name;
  if (i == LM_TUNE) return "one freq";
  if (i == LM_HF)   return "HF";
  if (i == LM_CABLE) return l_coax[L_CFG_COAX].name;
  if (i == LM_COAX) return "Z0, VF";
  if (i == LM_CAL)  return l_any_cal() ? "OK" : "NO CAL";
  if (i == LM_THEME) return l_themes[L_THEME_IDX].name;
  if (i == LM_GEN) return gen[config._band_mode % 3];
  if (i == LM_ROT) return (L_CFG_FLAGS & L_FLAG_ROT_ALT) ? "turned" : "ports up";
  if (i == LM_JOG) return (L_CFG_FLAGS & L_FLAG_JOG_REV) ? "reversed" : "normal";
  if (i == LM_PWR) return (L_CFG_BAND & L_BAND_PWR_MENU) ? "menu" : "last band";
  if (i == LM_ITU) return dt_itu_name(dt_itu);
  if (i == LM_LINK) return VNA_MODE(VNA_MODE_CONNECTION) ? "serial port" : "USB";
  if (i == LM_TOUCH) return "landscape";
  if (i == LM_DFU) return L.dfu_armed ? "press again" : "DFU mode";
  return NULL;
}
static const char *l_set_label(int i) { return l_menu[LM_THEME + i]; }
static const char *l_set_value(int i) { return l_menu_value(LM_THEME + i); }
static const char *l_cal_value(int i) {
  static const char *const span[L_CAL_PRESETS] = {"1.5" NDASH "31 MHz", "45" NDASH "475 MHz", "800" NDASH "1000"};
  return span[i];
}
static const char *l_band_label(int i) { return dt_bands[i].name; }
static const char *l_band_value(int i) { return dt_band_cal_slot(i) >= 0 ? NULL : "NO CAL"; }
static const char *l_cal_label(int i) { return l_cal_ranges[i].name; }

// SWR verdict color (matches H4: green <= 1.5, text <= 2.0, warn > 2.0)
static pixel_t l_swr_color(float swr) { return swr <= 1.5f ? T->good : swr <= 2.0f ? T->text : T->warn; }
// A label on the left and a value on the right, small font, with optional bottom rule
L_NOINLINE static void l_row_r(int y, int rh, int lx, const char *label, const char *value, pixel_t vc, bool rule) {
  int ty = y + (rh - l_font_h(1)) / 2;
  int lw = l_t1(lx, ty, T->muted, label);
  l_textf(L_W - 8, ty, 2, 1, vc, T->bg, L_W - lx - 16 - lw, value);
  if (rule && !l_live) l_hline(y + rh - 1, T->rule);
}
L_NOINLINE static void l_row(int y, const char *label, const char *value, pixel_t vc) {
  l_row_r(y, 16, 8, label, value, vc, true);
}
L_NOINLINE static void l_rowt(int y, const char *label, const char *value) {
  l_row(y, label, value, T->text);
}

// Helper: map a frequency to a pixel x inside [gx, gx + gw - 1]
L_NOINLINE static int l_freq_x(int gx, int gw, freq_t f) {
  if (frequency1 <= frequency0 || f <= frequency0) return gx;
  if (f >= frequency1) return gx + gw - 1;
  return gx + (int)((float)(f - frequency0) / (float)(frequency1 - frequency0) * (float)(gw - 1));
}
L_NOINLINE static void l_band_span(int gx, int gw, int *bx0, int *bx1) {
  *bx0 = *bx1 = -1;
  if (dt_band >= 0 && frequency1 > frequency0) {
    *bx0 = l_freq_x(gx + 1, gw - 2, dt_band_lo(dt_band));
    *bx1 = l_freq_x(gx + 1, gw - 2, dt_band_hi(dt_band));
  }
}
#define L_CHART_X 20
#define L_CHART_W (L_W - L_CHART_X - 8)
L_NOINLINE static void l_swr_grid(int gy, int gh, int16_t *grid, pixel_t *gcol) {
  for (int k = 1; k <= 4; k++) {
    grid[k - 1] = gy + gh - 2 - (k - 1) * (gh - 3) / 3;
    gcol[k - 1] = k == 2 ? T->two_line : T->rule;
  }
  if (!l_live) {
    for (int k = 0; k < 4; k++) {
      char d[2] = {(char)('1' + k), 0};
      l_tr1(L_CHART_X - 4, grid[k] - 5, k == 1 ? T->two_line : T->muted, d);
    }
  }
}
L_NOINLINE static void l_mhz_axis(int gx, int y, int gw) {
  if (l_live || frequency1 <= frequency0) return;
  char b[16];
  plot_printf(b, sizeof b, "%.3f", (float)frequency0 / 1e6f);
  l_t1(gx, y, T->muted, b);
  l_tc1(gx + gw / 2, y, T->muted, "MHz");
  plot_printf(b, sizeof b, "%.3f", (float)frequency1 / 1e6f);
  l_tr1(gx + gw, y, T->muted, b);
}

// SWR curve across the sweep, 1:1 at the bottom to top:1 at the top, drawn strip by
// strip so live sweeps never flicker. Supports H4 band shading, dashed 2:1 line,
// vertical target/marker line, and dip line.
static void l_curve(int gx, int gy, int gw, int gh, float top, const int16_t *grid, const pixel_t *gcol, int ng,
                    int dash_y, int bx0, int bx1, int target_x, int mark) {
  int n = sweep_points, py = -1;
  if (n < 2) return;
  int span = gw - 2, den = n - 1, x = gx, xr = 0;
  for (int i = 0; i < n; i++) {
    int nx = x, nxr = xr + span;
    while (nxr >= den) { nxr -= den; nx++; }
    int xe = i + 1 < n ? nx : gx + gw;
    for (int col = x; col < xe; col++) {
      bool in_band = bx1 > bx0 && col >= bx0 && col <= bx1;
      l_fill(col, gy, 1, gh, in_band ? T->band_fill : T->bg);
      for (int k = 0; k < ng; k++) {
        if (grid[k] == dash_y) { if (((col - gx) & 7) < 4) l_fill(col, grid[k], 1, 1, gcol[k]); }
        else l_fill(col, grid[k], 1, 1, gcol[k]);
      }
      if (bx1 > bx0 && (col == bx0 || col == bx1)) l_fill(col, gy, 1, gh, T->accent);
      if (target_x == col) {
        for (int ty = gy; ty < gy + gh; ty += 5) l_fill(col, ty, 1, ty + 2 <= gy + gh ? 2 : gy + gh - ty, T->accent);
      }
      if (mark == col) l_fill(col, gy, 1, gh, T->strong);
    }
    float v = dt_swr_point(i);
    if (!(v < top)) v = top;
    if (v < 1.0f) v = 1.0f;
    int y = gy + gh - 2 - (int)((v - 1.0f) / (top - 1.0f) * (gh - 3));
    int y0 = py < 0 ? y : (py < y ? py : y), y1 = py < 0 ? y : (py > y ? py : y);
    int tw = xe - x;
    if (tw < 2) tw = 2;
    if (x + tw > gx + gw) tw = gx + gw - x;
    l_fill(x, y0, tw, y1 - y0 + 2, T->trace_color);
    py = y;
    x = nx; xr = nxr;
  }
}

// H4-style Marker Hero Card shared by SWR Chart, Smith Chart, R + jX Chart, HF Overview
static void l_chart_hero(int mk) {
  char b[36];
  if (!l_live) {
    l_hero(46);
    l_tp1(150, L_BAR_H + 10, T->muted, "SWR");
  }
  if (!L.have || sweep_points < 2) {
    l_tf4(L_XY(8, L_BAR_H + 4),       L_TF(0, 2, 138, 1), T->muted, "Sweeping...");
    l_tf4(L_XY(L_W - 8, L_BAR_H + 4), L_TF(2, 2, 54, 1),  T->muted, "-");
    l_tf4(L_XY(8, L_BAR_H + 29),      L_TF(0, 1, L_W - 16, 1), T->muted, "");
    return;
  }
  float gr, gi, r, x, v = dt_swr_point(mk);
  dt_point(mk, &gr, &gi, &r, &x);
  l_fmt_mhz(b, sizeof b, getFrequency(mk));
  l_tf4(L_XY(8, L_BAR_H + 4), L_TF(0, 2, 138, 1), T->strong, b);
  l_fmt_swr(b, sizeof b, v);
  l_tf4(L_XY(L_W - 8, L_BAR_H + 4), L_TF(2, 2, 54, 1), v < 9.995f ? l_swr_color(v) : T->warn, b);
  if (vna_isinff(r) || vna_isinff(x)) b[0] = 0;
  else l_fmt_z(b, sizeof b, "Z ", r, x);
  l_tf4(L_XY(8, L_BAR_H + 29), L_TF(0, 1, 148, 1), T->text, b);
  l_fmt_rl(b, sizeof b, "RL ", v);
  l_tf4(L_XY(L_W - 8, L_BAR_H + 29), L_TF(2, 1, 76, 1), T->muted, b);
}

static void l_check_screen(void) {
  char b[36];
  freq_t target = dt_target_freq ? dt_target_freq : get_sweep_frequency(ST_CENTER);
  bool ok = L.have && (L.res.flags & 0x80) && !(L.res.flags & 0x40);
  uint8_t mode = !L.have ? 0 : !ok ? 1 : 2;          // the layout changes with these: draw it all
  if (mode != L.mode) l_live = false;
  L.mode = mode;
  l_title("ANTENNA CHECK", dt_band >= 0 ? dt_bands[dt_band].name : NULL);
  if (!l_live) {
    l_clr();
    l_hero(72);
    l_tp1(10, L_BAR_H + 4, T->muted, "SWR AT TARGET");
  }
  float t_swr = 99, t_r = 0, t_x = 0;
  if (ok) dt_at_freq(target, &t_swr, &t_r, &t_x);
  // Hero readout: huge SWR in strong color, colored verdict and 5-square rating beside it
  if (mode == 0) l_tp2(10, L_BAR_H + 28, T->muted, "Sweeping...");
  else if (mode == 1) {
    l_tp2(10, L_BAR_H + 18, T->warn, "No load");
    l_tp1(10, L_BAR_H + 44, T->muted, "Check coax and connector.");
  } else {
    l_fmt_swr(b, sizeof b, t_swr);
    l_tf4(L_XY(8, L_BAR_H + 16), L_TF(0, 5, 150, 1), T->strong, b);
    bool flat = (L.res.flags & 0x20) != 0;
    const char *tag = flat ? "FLAT" : t_swr <= 1.5f ? "GOOD" : t_swr <= 2.0f ? "OK" : "HIGH";
    pixel_t tc = flat ? T->warn : l_swr_color(t_swr);
    l_tf4(L_XY(L_W - 8, L_BAR_H + 18), L_TF(2, 2, 72, 1), tc, tag);
    if (l_cal_ok() && !flat) l_draw_stars_bg(L_W - 74, L_BAR_H + 48, l_stars(t_swr), T->panel);
    else l_fp(L_W - 74, L_BAR_H + 48, 66, 10);
  }
  int y = L_BAR_H + 72;   // 92
  if (ok) {
    plot_printf(b, sizeof b, "%.2f at %.3f", L.res.swr, (float)L.res.f_dip / 1e6f);
    l_rowt(y, "BEST SWR", b); y += 16;
    l_fmt_z(b, sizeof b, "", t_r, t_x);
    l_rowt(y, "Z AT TARGET", b); y += 16;
  } else {
    if (!l_live) { l_row(y, "BEST SWR", "-", T->muted); l_row(y + 16, "Z AT TARGET", "-", T->muted); }
    y += 32;
  }
  // TARGET row with H4-style tappable accent frame box (y = 124..139)
  l_fmt_mhz(b, sizeof b, target);
  if (!l_live) {
    l_t1(8, y + 3, T->muted, "TARGET (TAP)");
    l_hline(y + 15, T->rule);
  }
  l_tf4(L_XY(228, 126), L_TF(2, 1, 80, 0), T->accent_text, b);
  l_frame(144, y, 88, 15, 1, T->accent);
  y += 16;
  // Indented MODE sub-row (y = 140..155)
  l_row_r(y, 16, 18, "MODE (TAP/PUSH)", dt_band >= 0 ? dt_mode_name(dt_mode) : "-", T->accent_text, true);
  y += 16;   // 156
  // Trim advice row with H4 icons (▼ SHORTEN, ▲ LENGTHEN, ✓ ON TARGET, ⚠ NOT CAL, [i] NO DIP)
  const char *sub = "";
  char subbuf[36];
  pixel_t ac = T->muted;
  int icon = 0;   // 0 none, -1 down, +1 up, 2 check, 3 warn, 4 info
  b[0] = 0;
  if (!l_cal_ok()) { strcpy(b, "NOT CALIBRATED"); sub = "Press CAL to calibrate."; ac = T->warn; icon = 3; }
  else if (ok && !(L.res.flags & 0x20)) {
    float ratio = (float)L.res.f_dip / (float)target;
    float pct = (ratio < 1.0f ? 1.0f - ratio : ratio - 1.0f) * 100.0f;
    if (L.res.flags & 0x01)      { strcpy(b, "SHORTEN"); icon = -1; }
    else if (L.res.flags & 0x02) { strcpy(b, "LENGTHEN"); icon = 1; }
    else if (pct < 0.3f)         { strcpy(b, "ON TARGET"); icon = 2; }
    else {
      plot_printf(b, sizeof b, "%s %.1f%%", ratio < 1.0f ? "SHORTEN" : "LENGTHEN", pct);
      icon = ratio < 1.0f ? -1 : 1;
    }
    ac = icon == 2 ? T->good : T->accent_text;
    if (L.res.flags & 0x03) sub = "dip is outside the sweep";
    else if (icon == -1 || icon == 1) {
      freq_t diff = L.res.f_dip > target ? L.res.f_dip - target : target - L.res.f_dip;
      if (diff >= 1000000) plot_printf(subbuf, sizeof subbuf, "dip %.2f MHz %s", diff / 1e6f, icon < 0 ? "below" : "above");
      else                 plot_printf(subbuf, sizeof subbuf, "dip %u kHz %s", (unsigned)(diff / 1000), icon < 0 ? "below" : "above");
      sub = subbuf;
    }
  } else if (ok) { strcpy(b, "NO DIP"); sub = "Dummy load, coax or broadband."; icon = 4; }
  l_bg(8, y + 2, 18, 22);
  if (icon == -1) l_tri_down(16, y + 12, 6, T->accent_text);
  else if (icon == 1) l_tri_up(16, y + 12, 6, T->accent_text);
  else if (icon == 2) l_check(10, y + 6, 12, 2, T->good);
  else if (icon == 3) l_warn_icon(16, y + 5, 14, T->warn, T->bg);
  else if (icon == 4) l_info_icon(9, y + 4, T->muted);
  l_tf4(L_XY(28, 158), L_TF(0, 2, L_W - 36, 0), ac, b);
  l_tf4(L_XY(28, 177), L_TF(0, 1, L_W - 36, 0), T->muted, sub);
  if (!l_live) l_hline(y + 35, T->border);
  // Framed mini SWR graph (1..4:1) with H4 band shading, dashed 2:1, dip & target lines
  int gx = 10, gy = 195, gw = L_W - 20, gh = 70;
  int y2 = gy + 1 + (gh - 2) * 2 / 3;
  const int16_t grid[1] = {(int16_t)y2};
  const pixel_t gcol[1] = {T->two_line};
  int bx0, bx1;
  l_band_span(gx, gw, &bx0, &bx1);
  if (L.have && sweep_points > 1) {
    int tx = (target >= frequency0 && target <= frequency1) ? l_freq_x(gx + 1, gw - 2, target) : -1;
    int dx = ok ? l_freq_x(gx + 1, gw - 2, L.res.f_dip) : -1;
    l_curve(gx + 1, gy + 1, gw - 2, gh - 2, 4.0f, grid, gcol, 1, y2, bx0, bx1, tx, dx);
  } else if (!l_live) {
    if (bx1 > bx0) l_fill(bx0, gy + 1, bx1 - bx0 + 1, gh - 2, T->band_fill);
    for (int col = gx + 1; col < gx + gw - 1; col++)
      if (((col - (gx + 1)) & 7) < 4) l_fill(col, y2, 1, 1, T->two_line);
  }
  l_fr1(gx, gy, gw, gh);
  {
    pixel_t lbg = (bx1 > bx0 && gx + 4 >= bx0 && gx + 4 <= bx1) ? T->band_fill : T->bg;
    l_text(gx + 4, y2 - 12, 0, 1, T->two_line, lbg, "2:1");
  }
  l_mhz_axis(gx, gy + gh + 3, gw);
  l_keys_m(L_KEY_DOWN, L_KEY_UP, l_cal_ok() ? "BANDS" : "CAL");
}

static void l_tune_screen(void) {
  char b[36];
  l_title0("TUNE MODE");
  if (!l_live) {
    l_clr();
    l_hero(72);
    l_tp1(10, L_BAR_H + 4, T->muted, "SWR");
  }
  bool ok = L.tune_swr > 0 && L.tune_swr < 9.995f;
  l_fmt_swr(b, sizeof b, L.tune_swr);
  l_tf4(L_XY(8, L_BAR_H + 16), L_TF(0, 5, 150, 1), T->strong, b);
  const char *tag = !ok ? "HIGH" : L.tune_swr <= 1.5f ? "GOOD" : L.tune_swr <= 2.0f ? "OK" : "HIGH";
  l_tf4(L_XY(L_W - 8, L_BAR_H + 8), L_TF(2, 2, 72, 1), ok ? l_swr_color(L.tune_swr) : T->warn, tag);
  b[0] = 0;
  if (L.tune_best > 0 && L.tune_best < 9.995f) plot_printf(b, sizeof b, "best %.2f", L.tune_best);
  l_tf4(L_XY(L_W - 8, L_BAR_H + 32), L_TF(2, 1, 76, 1), T->muted, b);
  l_draw_stars_bg(L_W - 74, L_BAR_H + 50, ok ? l_stars(L.tune_swr) : 0, T->panel);
  int y = L_BAR_H + 72;   // 92
  if (!l_live) {
    l_t1(8, y + 4, T->muted, "FREQUENCY (TAP TO TYPE)");
    l_frame(8, y + 18, L_W - 16, 26, 1, T->accent);
  }
  l_fmt_mhz(b, sizeof b, L.tune_f);
  l_tf4(L_XY(14, 114), L_TF(0, 2, L_W - 28, 0), T->accent_text, b);
  y += 48;   // 140
  plot_printf(b, sizeof b, "%u kHz", (unsigned)(l_tune_steps[L.tune_step] / 1000));
  l_rowt(y, "STEP", b); y += 16;
  l_fmt_z(b, sizeof b, "", L.tune_r, L.tune_x);
  l_rowt(y, "IMPEDANCE", b); y += 16;
  if (ok) l_fmt_rl(b, sizeof b, "", L.tune_swr); else strcpy(b, "-");
  l_rowt(y, "RETURN LOSS", b); y += 22;
  // SWR Meter: 1 to 3+, green to 1.5, accent to 2, warn above
  int mx = 8, my = y + 14, mw = L_W - 16, mh = 22;
  if (!l_live) l_t1(mx, y, T->muted, "SWR METER");
  float v = L.tune_swr > 0 ? L.tune_swr : 3.0f;
  if (!(v < 3.0f)) v = 3.0f;
  int w = (int)((v - 1.0f) / 2.0f * (mw - 2));
  if (w < 2) w = 2;
  if (w > mw - 2) w = mw - 2;
  pixel_t bc = v <= 1.5f ? T->good : v <= 2.0f ? T->accent : T->warn;
  l_bg(mx, my - 3, mw, 3);
  l_bg(mx, my + mh, mw, 3);
  l_fill(mx + 1, my + 1, w, mh - 2, bc);
  if (w < mw - 2) l_fp(mx + 1 + w, my + 1, mw - 2 - w, mh - 2);
  l_fr1(mx, my, mw, mh);
  if (L.tune_best > 0 && L.tune_best < 3.0f) {
    int bx = mx + 1 + (int)((L.tune_best - 1.0f) / 2.0f * (mw - 4));
    l_fill(bx, my - 3, 2, mh + 6, T->strong);
  }
  if (!l_live) {
    l_t1(mx, my + mh + 5, T->muted, "1");
    l_tc1(mx + mw / 4, my + mh + 5, T->muted, "1.5");
    l_tc1(mx + mw / 2, my + mh + 5, T->muted, "2");
    l_tr1(mx + mw, my + mh + 5, T->muted, "3+");
  }
  l_keys_plain("MENU", "STEP", "-", "+");
}

static void l_chart_screen(void) {
  l_title("SWR CHART", dt_band >= 0 ? dt_bands[dt_band].name : NULL);
  if (!l_live) l_clr();
  int n = sweep_points;
  if (L.marker < 0) L.marker = 0;
  if (L.marker >= n) L.marker = n - 1;
  l_chart_hero(L.marker);
  int gx = L_CHART_X, gy = 72, gw = L_CHART_W, gh = 188;
  int16_t grid[4]; pixel_t gcol[4];
  l_swr_grid(gy, gh, grid, gcol);
  l_mhz_axis(gx, gy + gh + 4, gw);
  int bx0, bx1;
  l_band_span(gx, gw, &bx0, &bx1);
  if (L.have && n > 1) {
    int mkx = gx + 1 + L.marker * (gw - 4) / (n - 1);
    l_curve(gx + 1, gy + 1, gw - 2, gh - 2, 4.0f, grid, gcol, 4, grid[1], bx0, bx1, -1, mkx);
  } else if (!l_live) {
    for (int k = 0; k < 4; k++) l_fill(gx + 1, grid[k], gw - 2, 1, gcol[k]);
  }
  l_fr1(gx, gy, gw, gh);
#ifdef DT_LITE_SMITH
  l_keys_m(L_KEY_DOWN, L_KEY_UP, "CHART");
#else
  l_keys_m(L_KEY_DOWN, L_KEY_UP, "BANDS");
#endif
}

#ifdef DT_LITE_SMITH
// One point of a circle outline, drawn only where it falls inside the chart
#define L_SM_CX (L_W / 2)
#define L_SM_CY 173
#define L_SM_R  96
static int16_t l_sm_box[4];                       // grid dots are drawn only inside this box (x0, y0, x1, y1)
static void l_sm_dot(int x, int y, pixel_t c) {
  int dx = x - L_SM_CX, dy = y - L_SM_CY;
  if (x < l_sm_box[0] || x > l_sm_box[2] || y < l_sm_box[1] || y > l_sm_box[3]) return;
  if (dx * dx + dy * dy <= L_SM_R * L_SM_R + L_SM_R) l_fill(x, y, 1, 1, c);
}
static void l_sm_grow(int x, int y) {              // widen the box to hold a wiped spot (with its edges)
  if (x - 4 < l_sm_box[0]) l_sm_box[0] = x - 4;
  if (y - 4 < l_sm_box[1]) l_sm_box[1] = y - 4;
  if (x + 5 > l_sm_box[2]) l_sm_box[2] = x + 5;
  if (y + 5 > l_sm_box[3]) l_sm_box[3] = y + 5;
}
static void l_sm_circle(int cx, int cy, int r, pixel_t c) {
  for (int x = r, y = 0, e = 1 - r; x >= y; y++) {
    l_sm_dot(cx + x, cy + y, c); l_sm_dot(cx - x, cy + y, c); l_sm_dot(cx + x, cy - y, c); l_sm_dot(cx - x, cy - y, c);
    l_sm_dot(cx + y, cy + x, c); l_sm_dot(cx - y, cy + x, c); l_sm_dot(cx + y, cy - x, c); l_sm_dot(cx - y, cy - x, c);
    if (e < 0) e += 2 * y + 3; else { e += 2 * (y - x) + 5; x--; }
  }
}
// Where a reflection lands on the chart (kept inside the rim)
static void l_sm_xy(int i, int *x, int *y) {
  float re = measured[0][i][0], im = measured[0][i][1], m2 = re * re + im * im;
  if (m2 > 1.0f) { float k = 1.0f / vna_sqrtf(m2); re *= k; im *= k; }
  *x = L_SM_CX + (int)(re * (L_SM_R - 1)); *y = L_SM_CY - (int)(im * (L_SM_R - 1));
}
// The trace now on screen (offsets from the chart's corner). A new sweep wipes only the
// segments that moved, repairs the grid just there and redraws.
static uint8_t l_sm_old[SWEEP_POINTS_MAX][2];
static uint8_t l_sm_oldn, l_sm_oldm;
static freq_t l_sm_f0, l_sm_f1;
#define L_SM_X0 (L_SM_CX - L_SM_R)
#define L_SM_Y0 (L_SM_CY - L_SM_R)
static void l_sm_seg(const uint8_t *p, const uint8_t *q, pixel_t c) {       // two pixels thick
  int x0 = L_SM_X0 + p[0], y0 = L_SM_Y0 + p[1], dx = q[0] - p[0], dy = q[1] - p[1];
  int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, st = ax > ay ? ax : ay;
  for (int k = 0; k <= st; k++) l_fill(x0 + (st ? dx * k / st : 0), y0 + (st ? dy * k / st : 0), 2, 2, c);
}
static void l_smith_screen(void) {
  int n = sweep_points;
  bool redraw = !l_live;
  l_title("SMITH CHART", dt_band >= 0 ? dt_bands[dt_band].name : NULL);
  if (L.marker < 0) L.marker = 0;
  if (L.marker >= n) L.marker = n - 1;
  if (!L.have || n < 2) n = 0;
  if (l_sm_f0 != frequency0 || l_sm_f1 != frequency1) { l_sm_oldn = 0; l_sm_f0 = frequency0; l_sm_f1 = frequency1; }
  if (!l_live) {                                    // a full redraw: everything, and nothing to wipe
    l_clr();
    l_sm_box[0] = 0; l_sm_box[1] = 0; l_sm_box[2] = L_W; l_sm_box[3] = L_H;
  } else { l_sm_box[0] = L_W; l_sm_box[1] = L_H; l_sm_box[2] = -1; l_sm_box[3] = -1; }
  l_chart_hero(L.marker);
  // Wipe the parts of the old trace that moved, and remember the new one
  uint8_t om[2] = {0, 0}, os[2] = {0, 0}, prev[2] = {0, 0}, cur[2];
  bool had = l_sm_oldn > 0, pmoved = false;
  if (had) { om[0] = l_sm_old[l_sm_oldm][0]; om[1] = l_sm_old[l_sm_oldm][1]; os[0] = l_sm_old[0][0]; os[1] = l_sm_old[0][1]; }
  for (int i = 0; i < n || i < l_sm_oldn; i++) {
    bool ho = i < l_sm_oldn, moved = true;
    cur[0] = ho ? l_sm_old[i][0] : 0; cur[1] = ho ? l_sm_old[i][1] : 0;
    if (i < n) {
      int x, y;
      l_sm_xy(i, &x, &y);
      x -= L_SM_X0; y -= L_SM_Y0;
      int ex = x - cur[0], ey = y - cur[1];
      moved = !ho || ex > 2 || ex < -2 || ey > 2 || ey < -2;
      if (moved) { l_sm_old[i][0] = x; l_sm_old[i][1] = y; }
    }
    if (ho && i > 0 && (moved || pmoved)) {
      if (l_live) {
        l_sm_seg(prev, cur, T->bg);
        l_sm_grow(L_SM_X0 + prev[0], L_SM_Y0 + prev[1]); l_sm_grow(L_SM_X0 + cur[0], L_SM_Y0 + cur[1]);
      }
      redraw = true;
    }
    if (!ho && i < n) redraw = true;
    prev[0] = cur[0]; prev[1] = cur[1]; pmoved = moved;
  }
  if (had && l_live && (n == 0 || l_sm_oldm != L.marker || om[0] != l_sm_old[L.marker][0] || om[1] != l_sm_old[L.marker][1])) {
    l_bg(L_SM_X0 + om[0] - 3, L_SM_Y0 + om[1] - 3, 7, 7); l_sm_grow(L_SM_X0 + om[0], L_SM_Y0 + om[1]); redraw = true;
  }
  if (had && l_live && (n == 0 || os[0] != l_sm_old[0][0] || os[1] != l_sm_old[0][1])) {
    l_bg(L_SM_X0 + os[0] - 1, L_SM_Y0 + os[1] - 1, 3, 3); l_sm_grow(L_SM_X0 + os[0], L_SM_Y0 + os[1]); redraw = true;
  }
  l_sm_oldn = n; l_sm_oldm = L.marker;
  if (redraw) {
    // Grid: outer rim, R = 0.5 / 1 / 2 circles, X = +-1 arcs, resistance axis, and SWR 2:1
    l_sm_circle(L_SM_CX, L_SM_CY, L_SM_R, T->border);
    l_sm_circle(L_SM_CX + L_SM_R / 3, L_SM_CY, L_SM_R * 2 / 3, T->rule);
    l_sm_circle(L_SM_CX + L_SM_R / 2, L_SM_CY, L_SM_R / 2, T->rule);
    l_sm_circle(L_SM_CX + L_SM_R * 2 / 3, L_SM_CY, L_SM_R / 3, T->rule);
    l_sm_circle(L_SM_CX + L_SM_R, L_SM_CY - L_SM_R, L_SM_R, T->rule);
    l_sm_circle(L_SM_CX + L_SM_R, L_SM_CY + L_SM_R, L_SM_R, T->rule);
    l_sm_circle(L_SM_CX, L_SM_CY, L_SM_R / 3, T->two_line);
    if (L_SM_CY >= l_sm_box[1] && L_SM_CY <= l_sm_box[3]) {
      int x0 = L_SM_CX - L_SM_R, x1 = L_SM_CX + L_SM_R;
      if (x0 < l_sm_box[0]) x0 = l_sm_box[0];
      if (x1 > l_sm_box[2] + 1) x1 = l_sm_box[2] + 1;
      if (x1 > x0) l_fill(x0, L_SM_CY, x1 - x0, 1, T->rule);
    }
    if (!l_live) {
      l_t1(6, 72, T->two_line, "2:1");
      l_t1(6, 260, T->muted, "short");
      l_tr1(L_W - 6, 260, T->muted, "open");
    }
  }
  if (n) {
    if (redraw) {
      for (int i = 1; i < n; i++) l_sm_seg(l_sm_old[i - 1], l_sm_old[i], T->trace_color);
      l_fill(L_SM_X0 + l_sm_old[0][0] - 1, L_SM_Y0 + l_sm_old[0][1] - 1, 3, 3, T->muted);
      int mx = L_SM_X0 + l_sm_old[L.marker][0], my = L_SM_Y0 + l_sm_old[L.marker][1];
      l_fill(mx - 3, my - 3, 7, 7, T->strong);
      l_bg(mx - 1, my - 1, 3, 3);
    }
  }
  l_keys_m(L_KEY_DOWN, L_KEY_UP, "CHART");
}

//------------------------------------------------------------------------------
// R + jX Chart (H4 style: resistance R in trace color, reactance X in text color,
// symmetrical auto-scale around 0 ohm, drawn strip-by-strip for zero flicker)
//------------------------------------------------------------------------------
static int l_rx_y(int gy, int gh, float v, float s) {
  if (!(v < s)) v = s;
  if (v < -s) v = -s;
  int mid = gy + gh / 2;
  int y = mid - (int)(v * (gh / 2 - 2) / s);
  if (y < gy) y = gy;
  if (y > gy + gh - 2) y = gy + gh - 2;
  return y;
}
static void l_rx_screen(void) {
  char b[24];
  l_title("R + jX CHART", dt_band >= 0 ? dt_bands[dt_band].name : NULL);
  if (!l_live) l_clr();
  int n = sweep_points;
  if (L.marker < 0) L.marker = 0;
  if (L.marker >= n) L.marker = n - 1;
  l_chart_hero(L.marker);
  int gx = 10, gy = 72, gw = L_W - 20, gh = 188;
  int mid = gy + gh / 2, q1 = gy + gh / 4, q3 = gy + gh * 3 / 4;
  int bx0, bx1;
  l_band_span(gx, gw, &bx0, &bx1);
  static const uint16_t scales[] = {25, 50, 100, 200, 500, 1000, 2000, 5000};
  float s = 100.0f;
  if (L.have && n > 1) {
    float mx = 10.0f;
    for (int i = 0; i < n; i++) {
      float gr, gi, r, x;
      dt_point(i, &gr, &gi, &r, &x);
      float ar = r < 0 ? -r : r, ax = x < 0 ? -x : x;
      if (ar < 1e5f && ar > mx) mx = ar;
      if (ax < 1e5f && ax > mx) mx = ax;
    }
    s = 5000.0f;
    for (unsigned k = 0; k < sizeof scales / sizeof scales[0]; k++) if (mx <= scales[k]) { s = scales[k]; break; }
    int mkx = gx + 1 + L.marker * (gw - 4) / (n - 1);
    int span = gw - 4, den = n - 1, sx = gx + 1, sxr = 0;
    int pyr = -1, pyx = -1;
    for (int i = 0; i < n; i++) {
      int nx = sx, nxr = sxr + span;
      while (nxr >= den) { nxr -= den; nx++; }
      int xe = i + 1 < n ? nx : gx + gw - 1;
      for (int col = sx; col < xe; col++) {
        bool in_band = bx1 > bx0 && col >= bx0 && col <= bx1;
        l_fill(col, gy + 1, 1, gh - 2, in_band ? T->band_fill : T->bg);
        l_fill(col, q1, 1, 1, T->rule);
        l_fill(col, mid, 1, 1, T->border);
        l_fill(col, q3, 1, 1, T->rule);
        if (bx1 > bx0 && (col == bx0 || col == bx1)) l_fill(col, gy + 1, 1, gh - 2, T->accent);
        if (col == mkx) l_fill(col, gy + 1, 1, gh - 2, T->strong);
      }
      float gr, gi, r, x;
      dt_point(i, &gr, &gi, &r, &x);
      int yx = l_rx_y(gy + 1, gh - 2, x, s);
      int yr = l_rx_y(gy + 1, gh - 2, r, s);
      int yx0 = pyx < 0 ? yx : (pyx < yx ? pyx : yx), yx1 = pyx < 0 ? yx : (pyx > yx ? pyx : yx);
      int yr0 = pyr < 0 ? yr : (pyr < yr ? pyr : yr), yr1 = pyr < 0 ? yr : (pyr > yr ? pyr : yr);
      int tw = xe - sx;
      if (tw < 2) tw = 2;
      if (sx + tw > gx + gw - 1) tw = gx + gw - 1 - sx;
      l_fill(sx, yx0, tw, yx1 - yx0 + 2, T->text);
      l_fill(sx, yr0, tw, yr1 - yr0 + 2, T->trace_color);
      pyx = yx; pyr = yr;
      sx = nx; sxr = nxr;
    }
  } else if (!l_live) {
    l_fill(gx + 1, q1, gw - 2, 1, T->rule);
    l_fill(gx + 1, mid, gw - 2, 1, T->border);
    l_fill(gx + 1, q3, gw - 2, 1, T->rule);
  }
  l_fr1(gx, gy, gw, gh);
  // Scale labels on right & R / X legend on bottom-left (redrawn cleanly on every pass)
  {
    pixel_t rbg = (bx1 > bx0 && gx + gw - 16 >= bx0 && gx + gw - 16 <= bx1) ? T->band_fill : T->bg;
    plot_printf(b, sizeof b, "+%u " OHM, (unsigned)s);
    l_text(gx + gw - 4, gy + 4, 2, 1, T->muted, rbg, b);
    l_text(gx + gw - 4, mid - 12, 2, 1, T->muted, rbg, "0");
    b[0] = '-';
    l_text(gx + gw - 4, gy + gh - 14, 2, 1, T->muted, rbg, b);
    int ly = gy + gh - 15;
    pixel_t lbg = (bx1 > bx0 && gx + 14 >= bx0 && gx + 14 <= bx1) ? T->band_fill : T->bg;
    l_fill(gx + 4, ly + 4, 8, 3, T->trace_color);
    l_text(gx + 15, ly, 0, 1, T->trace_color, lbg, "R");
    l_fill(gx + 26, ly + 4, 8, 3, T->text);
    l_text(gx + 37, ly, 0, 1, T->text, lbg, "X");
  }
  l_mhz_axis(gx, gy + gh + 4, gw);
  l_keys_m(L_KEY_DOWN, L_KEY_UP, "CHART");
}
#endif

static void l_hf_screen(void) {
  char b[24];
  l_title0("HF OVERVIEW");
  if (!l_live) l_clr();
  if (!L.hf_ok) {
    l_warn_icon(20, 32, 16, T->warn, T->bg);
    l_t2(38, 30, T->warn, "No HF calibration");
    l_t1(10, 58, T->muted, "Calibrate HF ALL first.");
    l_keys_m(NULL, NULL, "CAL");
    return;
  }
  int n = sweep_points;
  if (L.marker < 0) L.marker = 0;
  if (L.marker >= n) L.marker = n - 1;
  l_chart_hero(L.marker);
  // SWR 1 to 4 over 1.5-31 MHz
  int gx = L_CHART_X, gy = 72, gw = L_CHART_W, gh = 98;
  int16_t grid[4]; pixel_t gcol[4];
  l_swr_grid(gy, gh, grid, gcol);
  if (!l_live) {
    // The HF bands as marks under the chart
    for (int k = 0; k < L_HF_BANDS; k++) {
      int x0 = gx + 1 + (int)((float)(dt_band_lo(k) - L_HF_LO) / (L_HF_HI - L_HF_LO) * (gw - 4));
      int x1 = gx + 1 + (int)((float)(dt_band_hi(k) - L_HF_LO) / (L_HF_HI - L_HF_LO) * (gw - 4));
      l_fa(x0, gy + gh + 3, x1 - x0 + 2, 4);
    }
    l_t1(gx, gy + gh + 9, T->muted, "1.5");
    l_tr1(gx + gw, gy + gh + 9, T->muted, "31 MHz");
  }
  if (!L.have || n < 2) {
    for (int k = 0; k < 4; k++) l_fill(gx + 1, grid[k], gw - 2, 1, gcol[k]);
    l_fr1(gx, gy, gw, gh);
    l_keys_m(NULL, NULL, "CHECK");
    return;
  }
  l_curve(gx + 1, gy + 1, gw - 2, gh - 2, 4.0f, grid, gcol, 4, grid[1], -1, -1, -1, gx + 1 + L.marker * (gw - 4) / (n - 1));
  l_fr1(gx, gy, gw, gh);
  // Best SWR in each band, two columns of five
  for (int k = 0; k < L_HF_BANDS; k++) {
    int x = k < 5 ? 8 : 124, y = 198 + (k % 5) * 16;
    float s = l_hf_best(k);
    l_t1(x, y, T->muted, dt_bands[k].name);
    if (s < 10.0f) plot_printf(b, sizeof b, "%.1f", s); else strcpy(b, "HIGH");
    l_tf4(L_XY(x + 104, y), L_TF(2, 1, 50, 0), s < 10.0f ? l_swr_color(s) : T->warn, b);
  }
  l_keys_m(NULL, NULL, "CHECK");
}

static void l_cable_screen(void) {
  char b[32];
  l_title0("CABLE CHECK");
  l_clr();
  int ci = L_CFG_COAX;
  bool feet = !(L_CFG_FLAGS & L_FLAG_METRES);
  bool sh = (L.cab.flags & DT_CABLE_SHORT) != 0;
  l_hero(86);
  l_tp1(10, L_BAR_H + 5, T->muted, (L.cab_done && sh) ? "DISTANCE TO SHORT" : "LENGTH");
  if (!L.cab_done) {
    l_tp2(10, L_BAR_H + 34, T->muted, "-");
  } else if (!(L.cab.flags & DT_CABLE_VALID) || (L.cab.flags & DT_CABLE_ALIAS)) {
    l_tp2(10, L_BAR_H + 26, T->warn, (L.cab.flags & DT_CABLE_ALIAS) ? "Too long" : "No reading");
    l_tp1(10, L_BAR_H + 52, T->muted, (L.cab.flags & DT_CABLE_ALIAS) ? "Too long to measure." : "Calibrate HF ALL first.");
  } else if (L.cab.flags & DT_CABLE_LOADED) {
    l_tp2(10, L_BAR_H + 26, T->warn, "Far end loaded");
    l_tp1(10, L_BAR_H + 52, T->muted, "Disconnect antenna or load.");
  } else {
    float len = 299792458.0f * l_coax[ci].vf * L.cab.delay / 2;
    float v = feet ? len * 3.28084f : len;
    plot_printf(b, sizeof b, v < 10.0f ? "%.2f" : "%.1f", v);
    int w = l_text(8, L_BAR_H + 22, 0, 5, T->strong, T->panel, b);
    l_tp2(12 + w, L_BAR_H + 52, T->text, feet ? "ft" : "m");
    l_text(L_W - 8, L_BAR_H + 22, 2, 1, sh ? T->warn : T->good, T->panel, sh ? "SHORT" : "OPEN END");
    float alt = feet ? len : len * 3.28084f;
    plot_printf(b, sizeof b, alt < 10.0f ? "%.2f %s" : "%.1f %s", alt, feet ? "m" : "ft");
    l_text(L_W - 8, L_BAR_H + 56, 2, 1, T->muted, T->panel, b);
  }
  int y = L_BAR_H + 86;   // 106
  plot_printf(b, sizeof b, "%s  VF %.2f", l_coax[ci].name, l_coax[ci].vf);
  l_row(y, "COAX (jog)", b, T->accent_text); y += 16;
  bool ok = L.cab_done && (L.cab.flags & DT_CABLE_VALID) && !(L.cab.flags & (DT_CABLE_LOADED | DT_CABLE_ALIAS));
  l_row(y, "FAR END", !ok ? "-" : sh ? "short: a fault?" : "open", sh ? T->warn : T->text); y += 26;
  l_info_icon(10, y, T->muted);
  l_lines(32, y - 1, T->muted, 14,
          !L.cab_done ? "Connect coax to PORT 1,\nleave far end open,\nthen press MEASURE."
          : sh        ? "Far end reads as a short.\nIf it should be open,\nthere's a short here."
                      : "Length uses the coax's VF.\nPress COAX or turn jog\nto change cable type.");
  l_keys_m("COAX", feet ? "M" : "FT", "MEASURE");
}

static void l_coax_screen(void) {
  char b[40];
  bool feet = !(L_CFG_FLAGS & L_FLAG_METRES);
  const char *u = feet ? "ft" : "m";
  l_title0("COAX TEST");
  if (!l_live || L.cx_step) {
    l_clr();
    l_hero(86);
  } else {
    l_fp(8, L_BAR_H + 22, L_W - 16, 58);  // jog step: only the length area inside hero card
  }
  if (L.cx_step == 0) {
    if (!l_live) l_tp1(10, L_BAR_H + 5, T->muted, "REAL LENGTH (OPTIONAL)");
    if (L.cx_len10) {
      plot_printf(b, sizeof b, "%d.%d", L.cx_len10 / 10, L.cx_len10 % 10);
      int w = l_text(8, L_BAR_H + 22, 0, 5, T->strong, T->panel, b);
      l_tp2(12 + w, L_BAR_H + 52, T->text, u);
    } else l_tp2(10, L_BAR_H + 34, T->muted, "Not given");
    int st = l_cx_steps[L.cx_lstep];
    if (st < 10) plot_printf(b, sizeof b, "0.1 %s", u);
    else plot_printf(b, sizeof b, "%d %s", st / 10, u);
    l_row(L_BAR_H + 86, "STEP (TAP TO CHANGE)", b, T->accent_text);
    if (!l_live) {
      l_info_icon(10, 134, T->muted);
      l_lines(32, 133, T->text, 14, "Enter real length to find\nvelocity factor (VF) too.\nLeave at 0 to skip: Z0\nneeds no length.");
    }
    l_keys_m("-", "+", "NEXT");
    return;
  }
  if (L.cx_step == 1 || L.cx_step == 2) {
    l_tp1(10, L_BAR_H + 5, T->muted, L.cx_step == 1 ? "STEP 1 OF 2" : "STEP 2 OF 2");
    l_tp1(10, L_BAR_H + 22, T->text, L.cx_step == 1 ? "Far end of the cable:" : "Now put on the far end:");
    l_tp2(10, L_BAR_H + 42, T->accent_text, L.cx_step == 1 ? "OPEN" : "A SHORT");
    l_lines(10, 120, T->text, 14, L.cx_step == 1
            ? "Connect cable to PORT 1 (CH0),\nleave far end open (nothing on it),\nthen press MEASURE."
            : "Put a short on the far end:\nshorting plug or pin to shield,\nthen press MEASURE.");
    if (L.cx_err) {
      const char *m1 = L.cx_err == L_CX_NOCAL ? "No reading: calibrate HF ALL" : L.cx_err == L_CX_LOADED ? "Far end loaded: take the" :
                       L.cx_err == L_CX_LONG ? "Too long to measure." : L.cx_err == L_CX_SHORTED ? "Far end reads as a short." : "Far end doesn't read as";
      const char *m2 = L.cx_err == L_CX_NOCAL ? "(and VHF/UHF for short cables)." : L.cx_err == L_CX_LOADED ? "antenna or load off." :
                       L.cx_err == L_CX_LONG ? "" : L.cx_err == L_CX_SHORTED ? "Open it and MEASURE." : "a short. Check and MEASURE.";
      l_frame(8, 178, L_W - 16, 44, 2, T->warn);
      l_warn_icon(24, 188, 16, T->warn, T->bg);
      l_t1(40, 185, T->warn, m1);
      l_t1(40, 200, T->text, m2);
    }
    l_keys("BACK", NULL, NULL, "MEASURE");
    return;
  }
  // Results
  l_tp1(10, L_BAR_H + 5, T->muted, "IMPEDANCE (Z0)");
  if (L.cx_z0 > 0) {
    plot_printf(b, sizeof b, L.cx_z0 < 100 ? "%.1f" : "%.0f", L.cx_z0);
    int w = l_text(8, L_BAR_H + 22, 0, 5, T->strong, T->panel, b);
    l_tp2(12 + w, L_BAR_H + 52, T->text, OHM);
  } else {
    l_tp2(10, L_BAR_H + 26, T->warn, "Couldn't tell");
    l_tp1(10, L_BAR_H + 52, T->muted, "Try a longer cable or check ends.");
  }
  int y = L_BAR_H + 86;   // 106
  float len = l_cx_len_m();
  if (len > 0 && L.cx.delay > 0) {
    float vf = 2.0f * len / (299792458.0f * L.cx.delay);
    plot_printf(b, sizeof b, "%.2f", vf);
    l_row(y, "VELOCITY FACTOR", b, vf < 0.3f || vf > 1.0f ? T->warn : T->accent_text); y += 16;
    plot_printf(b, sizeof b, "%d.%d %s", L.cx_len10 / 10, L.cx_len10 % 10, u);
    l_rowt(y, "LENGTH (YOURS)", b); y += 16;
    if (vf < 0.3f || vf > 1.0f) { l_t1(8, y + 4, T->warn, "VF unlikely: check length."); y += 16; }
  } else { l_row(y, "VELOCITY FACTOR", "enter a length", T->muted); y += 16; }
  plot_printf(b, sizeof b, "%.1f ns", L.cx.delay * 0.5e9f);
  l_rowt(y, "DELAY (ONE WAY)", b); y += 22;
  l_lines(8, y, T->muted, 14, "Z0 from open and short: needs no VF.\nMost coax is 50 or 75 " OHM ".");
  l_keys_m(feet ? "M" : "FT", NULL, "AGAIN");
}

static void l_cal_step_screen(void) {
  char b[48];
  // H4-style top PORT 1 arrow + PORT 2 connector diagram (y = 0..63)
  l_port_arrow();
  // Header strip (y = 64..82)
  l_hline(64, T->border);
  l_bg(0, 65, L_W, 17);
  plot_printf(b, sizeof b, "CALIBRATE " MDOT " %s", l_cal_ranges[L.cal_range].name);
  l_t1(8, 68, T->accent_text, b);
  { char st[] = "STEP 1 OF 3"; st[5] = (char)('1' + L.cal_step); l_tr1(L_W - 8, 68, T->muted, st); }
  l_hline(82, T->border);
  // Clear body under header
  l_bg(0, 83, L_W, L_KEYS_Y - 83);
  plot_printf(b, sizeof b, "Attach the %s", l_cal_part[L.cal_step]);
  l_t2(10, 88, T->strong, b);
  if (L.cal_step == 0)
    l_lines(10, 112, T->text, 13, "Screw OPEN onto PORT 1 (arrow).\nFinger-tight is enough.");
  else {
    plot_printf(b, sizeof b, "Swap in %s on PORT 1,\nthen press MEASURE.", l_cal_part[L.cal_step]);
    l_lines(10, 112, T->text, 13, b);
  }
  // 3 step rows (y = 142..213) with H4 ▶ now / ✓ done icons
  int fh2 = l_font_h(2), fh1 = l_font_h(1);
  for (int i = 0; i < 3; i++) {
    int y = 142 + i * 24;
    bool cur = i == L.cal_step, done = i < L.cal_step;
    pixel_t bg = cur ? T->panel : T->bg;
    l_fill(0, y, L_W, 24, bg);
    if (cur) l_fill(0, y, 4, 23, L.cal_warn ? T->warn : T->accent);
    else     l_hline(y + 23, T->rule);
    char n[2] = {(char)('1' + i), 0};
    l_text(10, y + (24 - fh1) / 2, 0, 1, T->muted, bg, n);
    l_text(24, y + (24 - fh2) / 2, 0, 2, cur ? T->accent_text : done ? T->muted : T->text, bg, l_cal_part[i]);
    if (cur && L.cal_warn) {
      l_text(L_W - 10, y + (24 - fh1) / 2, 2, 1, T->warn, bg, "check part");
    } else if (cur) {
      l_tri_right(L_W - 40, y + 12, 4, T->accent_text);
      l_text(L_W - 10, y + (24 - fh1) / 2, 2, 1, T->accent_text, bg, "now");
    } else if (done) {
      l_check(L_W - 50, y + 7, 10, 2, T->good);
      l_text(L_W - 10, y + (24 - fh1) / 2, 2, 1, T->good, bg, "done");
    } else if (i == 2) {
      l_text(L_W - 10, y + (24 - fh1) / 2, 2, 1, T->muted, bg, "50 " OHM);
    }
  }
  // Bottom warning box (with ⚠ icon) or info tip (with [i] icon)
  if (L.cal_warn) {
    static const char *const looks[5] = {"", "an OPEN", "a SHORT", "a LOAD", "a LOAD"};
    l_frame(8, 220, L_W - 16, 54, 2, T->warn);
    l_warn_icon(24, 229, 18, T->warn, T->bg);
    if (L.cal_warn == 4) {
      l_t1(42, 226, T->warn, L.cal_step == 2 ? "OPEN & LOAD match" : "OPEN read like LOAD");
      l_lines(42, 241, T->text, 13, "Put OPEN on PORT 1\nand press REDO.");
    } else {
      plot_printf(b, sizeof b, "Reads like %s", looks[L.cal_warn]);
      l_t1(42, 226, T->warn, b);
      plot_printf(b, sizeof b, "Step %d needs %s.\nCheck part on PORT 1.", L.cal_step + 1, l_cal_part[L.cal_step]);
      l_lines(42, 241, T->text, 13, b);
    }
    l_keys("BACK", "IGNORE", NULL, L.cal_warn == 4 ? "REDO" : "MEASURE");
  } else {
    l_info_icon(10, 226, T->muted);
    l_lines(32, 225, T->muted, 13, "Parts are usually stamped O, S, L.\nWrong parts are caught next step.");
    l_keys("BACK", NULL, NULL, "MEASURE");
  }
}

static void l_cal_done_screen(void) {
  l_title0("CALIBRATE");
  l_clr();
  if (L.cal_bad) {
    l_frame(12, 30, 38, 38, 3, T->warn);
    l_fill(29, 38, 4, 14, T->warn);
    l_fill(29, 56, 4, 4, T->warn);
    l_t2(60, 30, T->warn, "Not saved");
    l_t1(60, 54, T->muted, "Flash didn't keep it");
    l_lines(12, 82, T->text, 14, "Try once more; if it fails again,\nplease open an issue on GitHub.");
  } else {
    l_frame(12, 30, 38, 38, 3, T->good);
    l_check(20, 39, 22, 4, T->good);
    l_t2(60, 30, T->strong, "Calibrated");
    l_t1(60, 54, T->muted, "PORT 1 " MDOT " open, short, load");
    int y = 82;
    l_hline(y - 1, T->border);
    l_rowt(y, "RANGE", l_cal_value(L.cal_range)); y += 16;
    l_rowt(y, "POINTS", "101"); y += 16;
    // Highlighted SAVED AS row (H4 style)
    l_fp(0, y, L_W, 20);
    l_fa(0, y, 4, 19);
    l_tp1(10, y + 5, T->muted, "SAVED AS");
    l_text(L_W - 10, y + 5, 2, 1, T->accent_text, T->panel, l_cal_ranges[L.cal_range].name);
    l_hline(y + 19, T->rule);
    y += 30;
    l_lines(12, y, T->muted, 14, "Every band in this range now\nuses this calibration.");
  }
  l_keys_m("REDO", NULL, "CHECK");
}

#if !defined(DT_DEBUG) || defined(DT_LITE_SMITH)
// Scannable QR code (always black on white with quiet zone, framed on light themes)
L_NOINLINE static void l_qr_block(int x, int y, const dt_qr_t *q, int scale, const char *label) {
  int side = (q->n + 4) * scale;
  l_fill(x, y, side, side, L_QR_WHITE);
  l_fr1(x - 1, y - 1, side + 2, side + 2);
  int bx = x + 2 * scale, by = y + 2 * scale;
  for (int r = 0; r < q->n; r++) {
    const uint8_t *row = q->bits + r * q->stride;
    for (int c = 0; c < q->n; c++)
      if (row[c >> 3] & (0x80 >> (c & 7)))
        l_fill(bx + c * scale, by + r * scale, scale, scale, L_QR_BLACK);
  }
  l_tc1(x + side / 2, y + side + 4, T->muted, label);
}
#endif

static void l_about_screen(void) {
  l_title0("ABOUT");
  l_clr();
  // H4 DT square badge + title
  l_fa(12, 28, 42, 42);
  l_text(33, 40, 1, 2, T->on_accent, T->accent, "DT");
  l_t2(64, 28, T->strong, "DipStick");
  l_t1(64, 50, T->text, "by Dude Tested");
  l_t1(64, 63, T->muted, DT_LITE_VERSION);
  l_hline(78, T->border);
  l_lines(12, 84, T->muted, 13, "Free and open source (GPL).\nBuilt on NanoVNA-D by DiSlord,\nfrom NanoVNA by edy555.");
#if !defined(DT_DEBUG) || defined(DT_LITE_SMITH)
  l_tc1(L_W / 2, 132, T->strong, "Enjoying DipStick? Scan:");
  const int scale = 3, side = (dt_qr_coffee.n + 4) * scale, gap = (L_W - 2 * side) / 3;
  l_qr_block(gap, 148, &dt_qr_coffee, scale, "Buy me a coffee");
  l_qr_block(L_W - gap - side, 148, &dt_qr_youtube, scale, "YouTube");
#endif
  if (L.about_taps >= 5) {
    int sx = 8, sy = 80, sw = L_W - 16, sh = 48;
    l_bg(sx, sy, sw, sh);
    l_frame(sx, sy, sw, sh, 3, T->accent);
    l_frame(sx + 6, sy + 6, sw - 12, sh - 12, 1, T->accent);
    l_text(L_W / 2, sy + (sh - l_font_h(2)) / 2, 1, 2, T->accent_text, T->bg, "DUDE APPROVED");
  }
  l_keys("BACK", NULL, NULL, NULL);                 // back to Settings
}

static void l_keypad_screen(void) {
  l_title0(L.kp_target ? "ENTER TARGET" : "ENTER FREQUENCY");
  if (!l_live) {
    l_clr();
    l_hero(L_KP_Y - L_BAR_H - 4);
    for (int i = 0; i < 12; i++) {
      int x = (i % 3) * (L_W / 3), y = L_KP_Y + (i / 3) * L_KP_ROW_H;
      int bw = L_W / 3 - 4, bh = L_KP_ROW_H - 4;
      l_fp(x + 2, y + 2, bw, bh);
      l_fr1(x + 2, y + 2, bw, bh);
      if (l_kp_keys[i] == '<') {
        l_bs_icon(x + L_W / 6, y + L_KP_ROW_H / 2, T->accent_text);
      } else {
        char t[2] = {l_kp_keys[i], 0};
        l_text(x + L_W / 6, y + (L_KP_ROW_H - l_font_h(2)) / 2, 1, 2, T->text, T->panel, t);
      }
    }
  }
  l_tf4(L_XY(L_W - 10, 30), L_TF(2, 2, L_W - 22, 1), L.kp[0] ? T->strong : T->muted, L.kp[0] ? L.kp : "0");
  l_tf4(L_XY(10, 68),       L_TF(0, 1, L_W - 18, 1), L.kp_err ? T->warn : T->muted, L.kp_err ? L.kp_err : "Type it, then press kHz or MHz.");
  l_keys("BACK", L.kp_target ? "RESET" : NULL, "kHz", "MHz");    // RESET: the target back to the MODE's frequency
}

static void l_render(void) {
  T = &l_themes[L_THEME_IDX];
  l_live = !L.dirty;                     // only a sweep or a value change: no clear, no flash
  L.dirty = L.live = false;
  switch (L.view) {
    case LV_MENU:      l_list("MAIN MENU", l_any_cal() ? "CAL OK" : "NO CAL", l_any_cal() ? T->text : T->warn, true, LM_MAIN_N, l_menu_label, l_menu_value); l_keys(NULL, "UP", "DOWN", "OPEN"); break;
    case LV_SETTINGS:  l_list("SETTINGS", NULL, T->text, false, LM_SET_N, l_set_label, l_set_value); l_keys_m("UP", "DOWN", "OPEN"); break;
    case LV_BANDS:     l_list("BANDS", NULL, T->text, false, DT_BAND_COUNT, l_band_label, l_band_value); l_keys_m("UP", "DOWN", "OPEN"); break;
    case LV_CAL_SETUP: l_list("CALIBRATE", NULL, T->text, false, L_CAL_PRESETS, l_cal_label, l_cal_value); l_keys_m("UP", "DOWN", "START"); break;
    case LV_CHECK:     l_check_screen(); break;
    case LV_TUNE:      l_tune_screen(); break;
    case LV_CHART:     l_chart_screen(); break;
#ifdef DT_LITE_SMITH
    case LV_SMITH:     l_smith_screen(); break;
    case LV_RX:        l_rx_screen(); break;
#endif
    case LV_CABLE:     l_cable_screen(); break;
    case LV_COAX:      l_coax_screen(); break;
    case LV_CAL_STEP:  l_cal_step_screen(); break;
    case LV_CAL_DONE:  l_cal_done_screen(); break;
    case LV_ABOUT:     l_about_screen(); break;
    case LV_HF:        l_hf_screen(); break;
    case LV_KEYPAD:    l_keypad_screen(); break;
  }
}

//------------------------------------------------------------------------------
// Input: jog (up/down/push, long push = back), soft keys and taps
//------------------------------------------------------------------------------
static int l_list_len(void) {
  return L.view == LV_MENU ? LM_MAIN_N : L.view == LV_SETTINGS ? LM_SET_N : L.view == LV_BANDS ? DT_BAND_COUNT : L.view == LV_CAL_SETUP ? L_CAL_PRESETS : 0;
}

L_NOINLINE static void l_save_dirty(void) { config_save(); L.dirty = true; }
L_NOINLINE static void l_open_view(uint8_t v) {
  if (dt_band < 0) { l_go(LV_BANDS, 5); return; }
  l_open_band(dt_band);
  l_go(v, 0);
}
static void l_open_check(void) { l_open_view(LV_CHECK); }

#ifdef DT_LITE_SMITH
static void l_chart_cycle(void) {
  L.view = L.view == LV_CHART ? LV_SMITH : L.view == LV_SMITH ? LV_RX : LV_CHART;
  L.dirty = true;
}
#endif

static void l_back(void) {
  switch (L.view) {
    case LV_TUNE: l_tune_leave(); l_go(LV_MENU, LM_TUNE); break;
    case LV_HF: if (dt_band >= 0) dt_select_band(dt_band); l_go(LV_MENU, LM_HF); break;
    case LV_CAL_STEP: if (dt_band >= 0) dt_select_band(dt_band); l_go(LV_CAL_SETUP, L.cal_range); break;
    case LV_KEYPAD: l_go(L.kp_target ? LV_CHECK : LV_TUNE, 0); break;   // (Tune Mode keeps running under its number pad)
    case LV_COAX:
      if (L.cx_step == 1 || L.cx_step == 2) { L.cx_step--; L.cx_err = 0; L.dirty = true; break; }
      l_go(LV_MENU, LM_COAX); break;
    case LV_SETTINGS: l_go(LV_MENU, LM_SET); break;
    case LV_ABOUT: l_go(LV_SETTINGS, LM_ABOUT - LM_THEME); break;
    case LV_BANDS: case LV_CHECK: case LV_CHART: case LV_SMITH: case LV_RX: case LV_CABLE: case LV_CAL_SETUP: case LV_CAL_DONE:
      l_go(LV_MENU, L.view == LV_CHECK ? LM_CHECK : L.view == LV_CHART ? LM_CHART : L.view == LV_SMITH ? LM_SMITH :
                    L.view == LV_RX ? LM_RX : L.view == LV_CABLE ? LM_CABLE : L.view == LV_BANDS ? LM_CHECK : LM_CAL);
      break;
    default: break;
  }
}

// The stock screens Lite still shows (ui.c: touch calibration and test,
// firmware update) are landscape: turn the screen for them and back
void dtl_ui_landscape(bool on) {
  if (on) { lcd_set_rotation(0); return; }
  l_rotate();
  L.dirty = true;
}
// The message box (ui.c) is drawn over the portrait screen: redraw it afterwards
void dtl_ui_redraw(void) { L.dirty = true; }
static void l_select(void) {
  switch (L.view) {
    case LV_MENU: case LV_SETTINGS:
      switch (L.view == LV_SETTINGS ? LM_THEME + L.sel : L.sel) {
        case LM_CHECK: l_open_view(LV_CHECK); break;
        case LM_TUNE:  l_tune_open(); break;
        case LM_CHART: l_open_view(LV_CHART); break;
#ifdef DT_LITE_SMITH
        case LM_SMITH: l_open_view(LV_SMITH); break;
        case LM_RX:    l_open_view(LV_RX); break;
#endif
        case LM_HF:    l_hf_open(); break;
        case LM_CABLE: L.cab_done = 0; l_go(LV_CABLE, 0); break;
        case LM_COAX:  L.cx_step = 0; L.cx_err = 0; if (!L.cx_lstep) L.cx_lstep = 1; l_go(LV_COAX, 0); break;
        case LM_CAL:   l_go(LV_CAL_SETUP, 0); break;
        case LM_SET:   l_go(LV_SETTINGS, 0); break;
        case LM_THEME: l_set_theme((L_THEME_IDX + 1) % L_THEME_COUNT); l_save_dirty(); break;
        case LM_GEN:   config._band_mode = (config._band_mode + 1) % 3; si5351_set_band_mode(config._band_mode); l_save_dirty(); break;
        case LM_ROT:   L_CFG_FLAGS ^= L_FLAG_ROT_ALT; l_rotate(); l_save_dirty(); break;
        case LM_JOG:   L_CFG_FLAGS ^= L_FLAG_JOG_REV; l_save_dirty(); break;
        case LM_PWR:   L_CFG_BAND ^= L_BAND_PWR_MENU; l_save_dirty(); break;
        case LM_ITU: {
          int r = dt_itu >= DT_ITU_R3 ? DT_ITU_R1 : dt_itu + 1;
          l_itu_store(r);
          dt_itu_apply(r);
          if (dt_band >= 0) dt_select_band(dt_band);
          l_save_dirty();
          break;
        }
        case LM_LINK:  apply_VNA_mode(VNA_MODE_CONNECTION, VNA_MODE_TOGGLE); l_save_dirty(); break;   // also moves the shell over
        case LM_TOUCH:
          // Started by a tap, the finger is still on the row: let it lift first, or the
          // stock routine takes that same tap as its first point and shows only the
          // second (issue #19). It runs in landscape and turns back (dtl_ui_landscape).
          l_touch_wait_up();
          ui_touch_cal_exec();
          l_save_dirty();                             // (it was lost at power-off unless another setting was changed)
          break;
        case LM_DFU:                                 // first press asks, second goes dark for a flash
          if (!L.dfu_armed) { L.dfu_armed = 1; L.dirty = true; break; }
#ifdef __DFU_SOFTWARE_MODE__
          ui_enter_dfu();
#endif
          break;
        case LM_ABOUT: l_go(LV_ABOUT, 0); break;
      }
      break;
    case LV_BANDS: l_open_band(L.sel); l_go(LV_CHECK, 0); break;
    case LV_CAL_SETUP: l_cal_begin(L.sel); break;
    case LV_CAL_STEP:
      if (L.cal_warn == 4) { L.cal_step = 0; L.cal_warn = 0; L.dirty = true; }
      else l_cal_measure();
      break;
    case LV_CAL_DONE: l_open_check(); break;
    case LV_CHECK: dt_mode_cycle(1); L.dirty = true; break;   // jog push: next MODE (long push or MENU: back)
#ifdef DT_LITE_SMITH
    case LV_CHART: case LV_SMITH: case LV_RX: l_chart_cycle(); break;  // jog push: next chart (like H4)
#else
    case LV_CHART: l_back(); break;
#endif
    case LV_ABOUT: l_back(); break;
    case LV_HF: l_hf_zoom(); break;
    case LV_KEYPAD: l_kp_enter(1000000); break;  // jog push: MHz
    case LV_TUNE: L.tune_step = (L.tune_step + 1) % L_TUNE_STEPS; L.live = true; break;
    case LV_CABLE: l_cable_measure(); break;
    case LV_COAX:                                // jog push: the main key
      if (L.cx_step == 0) { L.cx_step = 1; L.dirty = true; }
      else if (L.cx_step == 1) l_cx_open();
      else if (L.cx_step == 2) l_cx_short();
      else l_back();
      break;
  }
}

static void l_move(int dir) {
  int n = l_list_len();
  if (n) { L.sel = (L.sel + n + dir) % n; L.dfu_armed = 0; L.dirty = true; return; }
  switch (L.view) {
    case LV_CHECK: l_band_step(dir); break;
    case LV_CHART: case LV_SMITH: case LV_RX: case LV_HF: L.marker += dir * (sweep_points > 60 ? 2 : 1); L.live = true; break;
    case LV_TUNE: {
      freq_t st = l_tune_steps[L.tune_step], f = L.tune_f;
      if (dir > 0 && f + st <= FREQUENCY_MAX) f += st;
      if (dir < 0 && f >= FREQUENCY_MIN + st) f -= st;
      if (f != L.tune_f) { L.tune_f = f; l_tune_apply(); }
      break;
    }
    case LV_CABLE: l_set_coax((L_CFG_COAX + L_COAX_COUNT + dir) % L_COAX_COUNT); l_save_dirty(); break;
    case LV_COAX:
      if (L.cx_step == 0) {
        int v = L.cx_len10 + dir * l_cx_steps[L.cx_lstep];
        if (v < 0) v = 0;
        if (v > 9999) v = 9999;
        L.cx_len10 = v; L.live = true;
      }
      break;
    default: break;
  }
}

// UP/DOWN keys on a list: a whole page at a time, onto the page's first row,
// so a long list is a press or two and a tap. Pages wrap round.
static void l_page(int dir) {
  int n = l_list_len();
  if (n <= L_ROWS) { l_move(dir); return; }
  int pages = (n + L_ROWS - 1) / L_ROWS, p = L.top / L_ROWS;
  if (dir > 0) p = (p + 1) % pages;
  else if (L.top % L_ROWS == 0) p = (p + pages - 1) % pages;
  L.top = p * L_ROWS; L.sel = L.top; L.dfu_armed = 0; L.dirty = true;
}

static void l_key(int k) {
  int n = l_list_len();
  if (n) {                                         // lists: MENU (not on the main menu), UP, DOWN, the action
    if (k == 0) l_back();
    if (k == 1) l_page(-1);
    if (k == 2) l_page(1);
    if (k == 3) l_select();
    return;
  }
  switch (L.view) {
    case LV_CHECK:                                  // MENU, ▼, ▲, BANDS (CAL when not calibrated)
      if (k == 0) l_back();
      if (k == 1) l_band_step(-1);
      if (k == 2) l_band_step(1);
      if (k == 3) { if (!l_cal_ok()) l_go(LV_CAL_SETUP, 0); else l_go(LV_BANDS, dt_band >= 0 ? dt_band : 0); }
      break;
    case LV_CHART: case LV_SMITH: case LV_RX:       // MENU, ▼, ▲, CHART (or BANDS in non-Smith build)
      if (k == 0) l_back();
      if (k == 1) l_band_step(-1);
      if (k == 2) l_band_step(1);
#ifdef DT_LITE_SMITH
      if (k == 3) l_chart_cycle();
#else
      if (k == 3) l_go(LV_BANDS, dt_band >= 0 ? dt_band : 0);
#endif
      break;
    case LV_TUNE:                                   // MENU, STEP, -, +
      if (k == 0) l_back();
      if (k == 1) { L.tune_step = (L.tune_step + 1) % L_TUNE_STEPS; L.live = true; }
      if (k == 2) l_move(-1);
      if (k == 3) l_move(1);
      break;
    case LV_CABLE:                                  // MENU, COAX, M or FT, MEASURE
      if (k == 0) l_back();
      if (k == 1) l_move(1);
      if (k == 2) { L_CFG_FLAGS ^= L_FLAG_METRES; l_save_dirty(); }
      if (k == 3) l_cable_measure();
      break;
    case LV_COAX:
      if (L.cx_step == 0) {
        if (k == 0) { l_back(); break; }           // MENU (STEP: tap the STEP row)
        if (k == 1) l_move(-1);
        if (k == 2) l_move(1);
        if (k == 3) l_select();
      } else if (L.cx_step < 3) {
        if (k == 0) l_back();
        if (k == 3) l_select();
      } else {                                     // MENU, M or FT, -, AGAIN
        if (k == 0) l_go(LV_MENU, LM_COAX);
        if (k == 3) { L.cx_step = 0; L.dirty = true; }
        if (k == 1) {                            // units: keep the length the same
          float m = l_cx_len_m();
          L_CFG_FLAGS ^= L_FLAG_METRES; config_save();
          float v = (L_CFG_FLAGS & L_FLAG_METRES) ? m : m * 3.28084f;
          L.cx_len10 = (int16_t)(v * 10.0f + 0.5f);
          L.dirty = true;
        }
      }
      break;
    case LV_CAL_STEP:
      if (k == 0) l_back();
      if (k == 1 && L.cal_warn) l_cal_advance();
      if (k == 3) l_select();
      break;
    case LV_CAL_DONE:                               // MENU, REDO, -, CHECK
      if (k == 0) l_back();
      if (k == 1) l_cal_begin(L.cal_range);
      if (k == 3) l_open_check();
      break;
    case LV_ABOUT: if (k == 0) l_back(); break;
    case LV_KEYPAD:                                 // BACK, RESET (the target only), kHz, MHz
      if (k == 0) l_back();
      if (k == 1 && L.kp_target) { dt_mode_apply(); l_go(LV_CHECK, 0); }
      if (k == 2) l_kp_enter(1000);
      if (k == 3) l_kp_enter(1000000);
      break;
    case LV_HF:                                     // MENU, -, -, CHECK (CAL when there is no HF calibration)
      if (k == 0) l_back();
      if (k == 3) l_hf_zoom();
      break;
  }
}

static void l_touch(int x, int y) {
  if (y >= L_KEYS_Y) { l_key(x * 4 / L_W); return; }
  int n = l_list_len();
  if (n && y >= L_BAR_H) {
    // only the rows on screen: under the last one, above the keys, is not a row
    int r = (y - L_BAR_H) / L_ROW_H, i = L.top + r;
    if (r < L_ROWS && i < n) { if (L.sel != i) L.dfu_armed = 0; L.sel = i; l_select(); }
    return;
  }
  if (L.view == LV_ABOUT) { if (L.about_taps < 5 && ++L.about_taps == 5) L.dirty = true; return; }
  if (L.view == LV_KEYPAD) {
    if (y >= L_KP_Y) l_kp_press(l_kp_keys[(y - L_KP_Y) / L_KP_ROW_H * 3 + x * 3 / L_W]);
    return;
  }
  if (L.view == LV_TUNE && y >= 92 && y < 140) { l_kp_open(0); return; }   // tap FREQUENCY: type it
  if (L.view == LV_CHECK) {
    // TARGET at y=124..139, MODE just under it at y=140..155
    if (y >= 124 && y < 140) { l_kp_open(1); return; }                     // tap TARGET: type it
    if (y >= 140 && y < 156) { dt_mode_cycle(1); L.dirty = true; return; }
  }
  if (L.view == LV_COAX && L.cx_step == 0 && y >= 104 && y < 128) {        // tap STEP: 0.1, 1, 10
    L.cx_lstep = (L.cx_lstep + 1) % 3; L.live = true; return;
  }
  if ((L.view == LV_CHART || (L.view == LV_HF && L.hf_ok && y < 176)) && y >= 72) {
    if (x >= L_CHART_X && x < L_CHART_X + L_CHART_W) {
      L.marker = (x - L_CHART_X) * (sweep_points - 1) / (L_CHART_W - 1);
      L.live = true;
    }
  }
#ifdef DT_LITE_SMITH
  if (L.view == LV_RX && y >= 72 && y < 260 && x >= 10 && x < L_W - 10) {
    L.marker = (x - 10) * (sweep_points - 1) / (L_W - 21);
    L.live = true;
  }
  if (L.view == LV_SMITH && L.have && sweep_points > 1 && y >= 72 && y < 276) {
    int best = -1; int32_t bd = 30 * 30;
    for (int i = 0; i < sweep_points; i++) {
      int px, py; l_sm_xy(i, &px, &py);
      int32_t dx = px - x, dy = py - y, d = dx * dx + dy * dy;
      if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) { L.marker = best; L.live = true; }
  }
#endif
}

// Jog held left or right: keep moving until it is let go, as on the H4 (dt_jog_hold).
#define L_HOLD_DELAY MS2ST(400)
static void l_jog_hold(int d) {
  if (L.view == LV_CHECK || L.view == LV_CABLE) return;
  systime_t t0 = chVTGetSystemTimeX(), last = t0;
  int n = 0;
  if (L.dirty || L.live) l_render();
  while (get_buttons() & (BUTTON_UP | BUTTON_DOWN)) {
    chThdSleepMilliseconds(10);
    systime_t now = chVTGetSystemTimeX();
    if (now - t0 < L_HOLD_DELAY) continue;
    if (now - last < (n < 8 ? MS2ST(120) : MS2ST(60))) continue;
    last = now;
    int steps = l_list_len() || n < 24 ? 1 : n < 48 ? 3 : 8;   // lists: one row at a time
    for (int i = 0; i < steps; i++) l_move(d);
    n++;
    if (L.dirty || L.live) l_render();
  }
  last_button = get_buttons();                     // the release is not a new press
  last_button_down_ticks = chVTGetSystemTimeX();
}

static void dt_ui_input(void) {
  if (operation_requested & OP_LEVER) {
    uint16_t status = btn_check();
    if (status & EVT_BUTTON_SINGLE_CLICK) {
      if (btn_wait_release() == EVT_BUTTON_DOWN_LONG) l_back();
      else l_select();
    }
    // As on the H4: with the ports on top, the wheel's UP is down the screen;
    // the other orientation swaps it back, and Jog: reversed swaps both
    int d = (status & EVT_UP) ? 1 : (status & EVT_DOWN) ? -1 : 0;
    if (L_CFG_FLAGS & L_FLAG_ROT_ALT) d = -d;
    if (L_CFG_FLAGS & L_FLAG_JOG_REV) d = -d;
    if (d) { l_move(d); l_jog_hold(d); }
  }
  if (operation_requested & OP_TOUCH) {
    if (touch_check() == EVT_TOUCH_PRESSED) {
      int lx, ly;
      touch_position(&lx, &ly);                  // landscape panel coordinates
      if (L_CFG_FLAGS & L_FLAG_ROT_ALT) l_touch(ly, LCD_WIDTH - 1 - lx);
      else                              l_touch(LCD_HEIGHT - 1 - ly, lx);
      l_touch_wait_up_or_cmd();   // (not "until RELEASED": a routine run by the tap may have seen the release already)
    }
  }
  if ((L.dirty || L.live) && L.active) l_render();
}

//------------------------------------------------------------------------------
// Sweep results, start
//------------------------------------------------------------------------------
bool dt_ui_draw(uint16_t redraw) {
  if (!L.active) return false;
  if (redraw & REDRAW_PLOT) {
    if (L.view == LV_TUNE) {
      dt_tune_read(&L.tune_swr, &L.tune_r, &L.tune_x);
      if (L.tune_swr < 50.0f && (!L.tune_best || L.tune_swr < L.tune_best)) L.tune_best = L.tune_swr;
      L.live = true;
    } else if (L.view == LV_CHECK || L.view == LV_CHART || L.view == LV_SMITH || L.view == LV_RX || (L.view == LV_HF && L.hf_ok)) {
      dt_analyze(&L.res);
      L.have = true;
      L.live = true;
    }
  }
  if (L.dirty || L.live) l_render();
  return true;
}

void dt_ui_enter(void) {
  L.active = true;
  l_rotate();
  l_go(LV_MENU, LM_CHECK);
}

void dt_ui_start(void) {
  dt_itu_apply(l_itu_load());
  dt_ui_enter();
  int b = (int)(L_CFG_BAND & 0x1F) - 1;
  if (b >= 0 && b < DT_BAND_COUNT && dt_band_cal_slot(b) >= 0) {
    l_open_band(b);                              // the band is kept either way: Antenna Check opens on it
    if (!(L_CFG_BAND & L_BAND_PWR_MENU)) l_go(LV_CHECK, 0);
  }
}
