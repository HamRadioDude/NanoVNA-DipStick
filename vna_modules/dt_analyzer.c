/*
 * Dude Tested Antenna Analyzer mode for NanoVNA-D
 *
 * One-screen antenna check: big SWR readout at the dip, dip frequency,
 * R + jX at the dip, 2:1 SWR bandwidth, and a lengthen / shorten hint
 * against a target frequency. Ham band presets pick a matching saved
 * calibration slot automatically.
 *
 * This file is included from measure.c (inside plot.c), so it can use the
 * plot.c cell drawing helpers and S11 math directly.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#ifdef __DT_ANALYZER__

//------------------------------------------------------------------------------
// Band presets (ITU Region 2 / US edges). Menu groups: see DT_BAND_* ranges in nanovna.h
//------------------------------------------------------------------------------
const dt_band_t dt_bands[DT_BAND_COUNT] = {
  {  1800000,   2000000, "160m"},
  {  3500000,   4000000, "80m" },
  {  5330500,   5406500, "60m" },
  {  7000000,   7300000, "40m" },
  { 10100000,  10150000, "30m" },
  { 14000000,  14350000, "20m" },
  { 18068000,  18168000, "17m" },
  { 21000000,  21450000, "15m" },
  { 24890000,  24990000, "12m" },
  { 28000000,  29700000, "10m" },
  { 50000000,  54000000, "6m"  },
  {144000000, 148000000, "2m"  },
  {222000000, 225000000, "1.25m"},
  {420000000, 450000000, "70cm"},
  {902000000, 928000000, "33cm"},
  // LoRa / ISM (Meshtastic, sensors, gateways)
  {433050000, 434790000, "LoRa 433"},
  {863000000, 870000000, "LoRa 868"},
  {902000000, 928000000, "LoRa 915"},
  // Other services (antenna checks)
  {118000000, 137000000, "AIRBAND"},
  {151820000, 154600000, "MURS"},
  {156000000, 162025000, "MARINE"},
  {462550000, 467725000, "GMRS/FRS"},
};

// User state (RAM only, re-set on band select)
freq_t dt_target_freq = 0;   // 0 = use sweep center
int8_t dt_band = -1;         // -1 = no band preset

// Results of last sweep
#define DT_DIP_BELOW   0x01  // minimum at first point: real dip is below the sweep
#define DT_DIP_ABOVE   0x02  // minimum at last point: real dip is above the sweep
#define DT_BW_VALID    0x04  // SWR <= 2 somewhere
#define DT_BW_EDGE_LO  0x08  // 2:1 region runs off the low end of the sweep
#define DT_BW_EDGE_HI  0x10  // 2:1 region runs off the high end of the sweep
#define DT_FLAT        0x20  // no real dip (dummy load, broadband or very lossy feedline)
#define DT_OPEN        0x40  // total reflection everywhere: open / short / nothing connected
#define DT_VALID       0x80

static struct {
  freq_t f_dip;
  freq_t bw_lo, bw_hi;
  float  swr, r, x;
  uint8_t flags;
} dt;

//------------------------------------------------------------------------------
// Layout (area coordinates)
//------------------------------------------------------------------------------
#if LCD_WIDTH >= 480
#define DT_DIG_W     26
#define DT_DIG_H     44
#define DT_SEG_T      6
#define DT_PANEL_W  228
#else
#define DT_DIG_W     18
#define DT_DIG_H     30
#define DT_SEG_T      4
#define DT_PANEL_W  176
#endif
#define DT_PAD        6
#define DT_LINE      (FONT_STR_HEIGHT + 1)
#define DT_TEXT_LINES 5
#define DT_PANEL_H   (DT_PAD + DT_LINE + 4 + DT_DIG_H + 6 + DT_TEXT_LINES * DT_LINE + DT_PAD)
#define DT_PANEL_X   (CELLOFFSETX + (WIDTH - DT_PANEL_W) / 2)
#define DT_PANEL_Y   (3 * FONT_STR_HEIGHT + 4)

#define DT_SWR_GOOD  1.5f
#define DT_SWR_OK    2.0f
#define DT_ON_TARGET_PCT 0.3f
#define DT_FLAT_DELTA    0.05f

//------------------------------------------------------------------------------
// Drawing helpers (clipped to the current cell)
//------------------------------------------------------------------------------
static void dt_fill(int x, int y, int w, int h) {
  int x1 = x + w, y1 = y + h;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x1 > CELLWIDTH)  x1 = CELLWIDTH;
  if (y1 > CELLHEIGHT) y1 = CELLHEIGHT;
  for (; y < y1; y++)
    for (int i = x; i < x1; i++)
      cell_buffer[y * CELLWIDTH + i] = foreground_color;
}

// 7-segment bits: a=0x01 b=0x02 c=0x04 d=0x08 e=0x10 f=0x20 g=0x40
static const uint8_t dt_seg_digits[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
#define DT_SEG_H   0x76
#define DT_SEG_I   0x06

static int dt_draw_digit(int x, int y, uint8_t s) {
  const int W = DT_DIG_W, H = DT_DIG_H, T = DT_SEG_T, h2 = H / 2, t2 = T / 2;
  const int vh = h2 - T - t2;                         // vertical segment length
  if (s & 0x01) dt_fill(x + T,     y,              W - 2*T, T);  // a
  if (s & 0x02) dt_fill(x + W - T, y + T,          T, vh);       // b
  if (s & 0x04) dt_fill(x + W - T, y + h2 + t2,    T, vh);       // c
  if (s & 0x08) dt_fill(x + T,     y + H - T,      W - 2*T, T);  // d
  if (s & 0x10) dt_fill(x,         y + h2 + t2,    T, vh);       // e
  if (s & 0x20) dt_fill(x,         y + T,          T, vh);       // f
  if (s & 0x40) dt_fill(x + T,     y + h2 - t2,    W - 2*T, T);  // g
  return W + T;
}

static int dt_draw_swr(int x, int y, float v) {
  int x0 = x;
  if (!(v < 9.995f)) {                                // includes infinity / NaN
    x += dt_draw_digit(x, y, DT_SEG_H);
    x += dt_draw_digit(x, y, DT_SEG_I);
    return x - x0;
  }
  int n = (int)(v * 100.0f + 0.5f);
  x += dt_draw_digit(x, y, dt_seg_digits[(n / 100) % 10]);
  dt_fill(x, y + DT_DIG_H - DT_SEG_T, DT_SEG_T, DT_SEG_T);       // decimal point
  x += 2 * DT_SEG_T;
  x += dt_draw_digit(x, y, dt_seg_digits[(n / 10) % 10]);
  x += dt_draw_digit(x, y, dt_seg_digits[n % 10]);
  return x - x0;
}

//------------------------------------------------------------------------------
// Calculations (run after each sweep)
//------------------------------------------------------------------------------
static float dt_swr_at(int i) { return swr(i, measured[0][i]); }

// Frequency where SWR crosses 'level' between points i (inside) and j (outside)
static freq_t dt_cross(int i, int j, float level) {
  float si = dt_swr_at(i), sj = dt_swr_at(j);
  float t = vna_isinff(sj) ? 0.0f : (level - si) / (sj - si);
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  int32_t df = (int32_t)getFrequency(j) - (int32_t)getFrequency(i);
  return getFrequency(i) + (int32_t)(t * df);
}

static void dt_stamp_update(void);

static void prepare_dt_analyzer(uint8_t type, uint8_t update_mask) {
  (void)type;
  if (update_mask & MEASURE_UPD_SWEEP) {
    int n = sweep_points, imin = 0;
    float smin = INFINITY, smax = 0.0f;
    for (int i = 0; i < n; i++) {
      float s = dt_swr_at(i);
      if (s < smin) { smin = s; imin = i; }
      if (s > smax) smax = s;
    }
    dt.flags = DT_VALID;
    if (vna_isinff(smin)) {                          // nothing usable to measure
      dt.flags |= DT_OPEN;
      dt.swr = smin;
      goto done;
    }
    if (smax - smin < DT_FLAT_DELTA) dt.flags |= DT_FLAT;
    dt.swr = smin;
    dt.r = resistance(imin, measured[0][imin]);
    dt.x = reactance(imin, measured[0][imin]);
    dt.f_dip = getFrequency(imin);
    if (imin == 0)          dt.flags |= DT_DIP_BELOW;
    else if (imin == n - 1) dt.flags |= DT_DIP_ABOVE;
    else {
      // Parabolic fit through 3 points around the minimum for a finer dip frequency
      float y0 = dt_swr_at(imin - 1), y1 = smin, y2 = dt_swr_at(imin + 1);
      float den = y0 - 2.0f * y1 + y2;
      if (!vna_isinff(y0) && !vna_isinff(y2) && den > 0.0f) {
        float d = 0.5f * (y0 - y2) / den;
        if (d > -0.5f && d < 0.5f)
          dt.f_dip = getFrequency(imin) + (int32_t)(d * (float)getFrequencyStep());
      }
    }
    // 2:1 bandwidth around the dip
    if (smin <= DT_SWR_OK) {
      int l = imin, r = imin;
      dt.flags |= DT_BW_VALID;
      while (l > 0     && dt_swr_at(l - 1) <= DT_SWR_OK) l--;
      while (r < n - 1 && dt_swr_at(r + 1) <= DT_SWR_OK) r++;
      if (l == 0)     { dt.bw_lo = getFrequency(0);     dt.flags |= DT_BW_EDGE_LO; }
      else              dt.bw_lo = dt_cross(l, l - 1, DT_SWR_OK);
      if (r == n - 1) { dt.bw_hi = getFrequency(n - 1); dt.flags |= DT_BW_EDGE_HI; }
      else              dt.bw_hi = dt_cross(r, r + 1, DT_SWR_OK);
    }
  }
done:
  if (update_mask & MEASURE_UPD_SWEEP) dt_stamp_update();
  invalidate_rect(DT_PANEL_X, DT_PANEL_Y, DT_PANEL_X + DT_PANEL_W, DT_PANEL_Y + DT_PANEL_H);
}

//------------------------------------------------------------------------------
// Easter egg: a perfect 1.00:1 dip earns a "DUDE APPROVED" stamp for 4 seconds.
// Real dips only (not a dummy load, open, or a dip off the edge of the sweep).
// Re-arms once SWR climbs back to 1.02 or higher.
//------------------------------------------------------------------------------
#define DT_STAMP_SWR      1.005f    // shows as 1.00
#define DT_STAMP_REARM    1.02f
#define DT_STAMP_MS       4000
static systime_t dt_stamp_until = 0;
static bool      dt_stamp_armed = true;

static void dt_stamp_update(void) {
  bool real_dip = (dt.flags & DT_VALID) && !(dt.flags & (DT_OPEN | DT_FLAT | DT_DIP_BELOW | DT_DIP_ABOVE));
  if (real_dip && dt.swr < DT_STAMP_SWR) {
    if (dt_stamp_armed) {
      dt_stamp_until = chVTGetSystemTimeX() + MS2ST(DT_STAMP_MS);
      if (dt_stamp_until == 0) dt_stamp_until = 1;
      dt_stamp_armed = false;
    }
  } else if (!real_dip || dt.swr >= DT_STAMP_REARM)
    dt_stamp_armed = true;
}

static bool dt_stamp_visible(void) {
  return dt_stamp_until != 0 && (int32_t)(dt_stamp_until - chVTGetSystemTimeX()) > 0;
}

// Font glyph drawn at an integer scale (for the stamp lettering)
static int dt_draw_char_scaled(int x, int y, uint8_t ch, int s) {
  const uint8_t *b = FONT_GET_DATA(ch);
  int w = FONT_GET_WIDTH(ch);
  for (int r = 0; r < FONT_GET_HEIGHT; r++)
    for (int c = 0; c < w; c++)
      if (b[r] & (0x80 >> c)) dt_fill(x + c * s, y + r * s, s, s);
  return (w + 1) * s;
}

static int dt_text_scaled_width(const char *t, int s) {
  int w = 0;
  for (; *t; t++) w += (FONT_GET_WIDTH(*t) + 1) * s;
  return w - s;
}

static void dt_draw_text_scaled(int x, int y, const char *t, int s) {
  for (; *t; t++) x += dt_draw_char_scaled(x, y, *t, s);
}

static void dt_draw_stamp(int px, int py) {
  // One line over the detail rows, so the big 1.00 stays visible above it
  const char *t = "DUDE APPROVED";
  const int sc = 2, pad = 8;
  int tw = dt_text_scaled_width(t, sc);
  int bw = tw + 2 * pad + 8, bh = FONT_GET_HEIGHT * sc + 2 * pad + 6;
  if (bw > DT_PANEL_W - 4) bw = DT_PANEL_W - 4;
  int bx = px + (DT_PANEL_W - bw) / 2;
  int by = py + DT_PAD + DT_LINE + 4 + DT_DIG_H + 6 + DT_LINE / 2 - 2;   // stops just above the TARGET row
  lcd_set_foreground(LCD_BG_COLOR);
  dt_fill(bx, by, bw, bh);
  lcd_set_foreground(LCD_MENU_COLOR);
  dt_fill(bx, by, bw, 3); dt_fill(bx, by + bh - 3, bw, 3);              // outer frame
  dt_fill(bx, by, 3, bh); dt_fill(bx + bw - 3, by, 3, bh);
  dt_fill(bx + 6, by + 6, bw - 12, 1); dt_fill(bx + 6, by + bh - 7, bw - 12, 1);  // inner rule
  dt_fill(bx + 6, by + 6, 1, bh - 12); dt_fill(bx + bw - 7, by + 6, 1, bh - 12);
  dt_draw_text_scaled(bx + (bw - tw) / 2, by + (bh - FONT_GET_HEIGHT * sc) / 2, t, sc);
}

static freq_t dt_get_target(void) {
  return dt_target_freq ? dt_target_freq : get_sweep_frequency(ST_CENTER);
}

//------------------------------------------------------------------------------
// Screen
//------------------------------------------------------------------------------
static void dt_draw_band_edges(int x0, int y0) {
  if (dt_band < 0) return;
  freq_t f0 = frequency0, f1 = frequency1;
  if (f1 <= f0) return;
  lcd_set_foreground(LCD_MENU_COLOR);
  freq_t edge[2] = {dt_bands[dt_band].lo, dt_bands[dt_band].hi};
  for (int k = 0; k < 2; k++) {
    if (edge[k] < f0 || edge[k] > f1) continue;
    int x = CELLOFFSETX + (int)((uint64_t)(edge[k] - f0) * WIDTH / (f1 - f0)) - x0;
    if ((uint32_t)x >= CELLWIDTH) continue;
    for (int y = 0; y < CELLHEIGHT; y++)               // dashed line, 4 on / 4 off
      if (((y + y0) & 4) == 0) cell_buffer[y * CELLWIDTH + x] = foreground_color;
  }
}

static void draw_dt_analyzer(int xp, int yp) {
  // Convert from measure text origin to cell origin, then to panel origin
  int x0 = STR_MEASURE_X - xp, y0 = STR_MEASURE_Y - yp;
  dt_draw_band_edges(x0, y0);

  int px = DT_PANEL_X - x0, py = DT_PANEL_Y - y0;
  if (px >= CELLWIDTH || py >= CELLHEIGHT || px + DT_PANEL_W < 0 || py + DT_PANEL_H < 0)
    return;                                           // panel not on this cell

  // Panel background and yellow frame
  lcd_set_foreground(LCD_BG_COLOR);
  dt_fill(px, py, DT_PANEL_W, DT_PANEL_H);
  lcd_set_foreground(LCD_MENU_COLOR);
  dt_fill(px, py, DT_PANEL_W, 2);
  dt_fill(px, py + DT_PANEL_H - 2, DT_PANEL_W, 2);
  dt_fill(px, py, 2, DT_PANEL_H);
  dt_fill(px + DT_PANEL_W - 2, py, 2, DT_PANEL_H);

  int x = px + DT_PAD, y = py + DT_PAD;
  lcd_set_colors(LCD_MENU_COLOR, LCD_BG_COLOR);
  cell_printf(x, y, "DT ANTENNA CHECK  %s", dt_band >= 0 ? dt_bands[dt_band].name : "");
  y += DT_LINE + 4;

  if (!(dt.flags & DT_VALID)) {
    lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
    cell_printf(x, y, "Waiting for sweep...");
    return;
  }

  // Big SWR, colored by quality, with a text tag for colorblind users
  uint16_t c; const char *tag;
  if (dt.swr <= DT_SWR_GOOD)    { c = LCD_NORMAL_BAT_COLOR; tag = "GOOD"; }
  else if (dt.swr <= DT_SWR_OK) { c = LCD_FG_COLOR;         tag = "OK";   }
  else                          { c = LCD_LOW_BAT_COLOR;    tag = "HIGH"; }
  lcd_set_foreground(c);
  int w = dt_draw_swr(x, y, dt.swr);
  lcd_set_colors(c, LCD_BG_COLOR);
  cell_printf(x + w + 6, y + 4, "SWR");
  cell_printf(x + w + 6, y + 4 + DT_LINE, "%s", tag);
  y += DT_DIG_H + 6;

  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  if (dt.flags & DT_OPEN) {
    cell_printf(x, y, "No load seen.");                y += DT_LINE;
    cell_printf(x, y, "Check coax / connector,");      y += DT_LINE;
    cell_printf(x, y, "or recalibrate.");
    return;
  }
  cell_printf(x, y, "DIP %q" S_Hz, dt.f_dip);                                y += DT_LINE;
  cell_printf(x, y, "Z %F%+jF" S_OHM, dt.r, dt.x);                            y += DT_LINE;
  if (dt.flags & DT_BW_VALID)
    cell_printf(x, y, "2:1 BW %s%q" S_Hz "%s",
                (dt.flags & DT_BW_EDGE_LO) ? ">" : "", dt.bw_hi - dt.bw_lo,
                (dt.flags & DT_BW_EDGE_HI) ? "+" : "");
  else
    cell_printf(x, y, "2:1 BW none");
  y += DT_LINE;

  // Trim hint: resonant length scales with 1/f
  freq_t ft = dt_get_target();
  lcd_set_colors(LCD_MENU_COLOR, LCD_BG_COLOR);
  if (dt.flags & DT_FLAT)
    cell_printf(x, y, "NO DIP (FLAT RESPONSE)");
  else if (dt.flags & DT_DIP_BELOW)
    cell_printf(x, y, "DIP BELOW SPAN: SHORTEN");
  else if (dt.flags & DT_DIP_ABOVE)
    cell_printf(x, y, "DIP ABOVE SPAN: LENGTHEN");
  else {
    float ratio = (float)dt.f_dip / (float)ft;
    float pct = (ratio < 1.0f ? 1.0f - ratio : ratio - 1.0f) * 100.0f;
    if (pct < DT_ON_TARGET_PCT)
      cell_printf(x, y, "ON TARGET");
    else
      cell_printf(x, y, "%s %.1f%%", ratio < 1.0f ? "SHORTEN" : "LENGTHEN", pct);
  }
  y += DT_LINE;
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  cell_printf(x, y, "TARGET %q" S_Hz, ft);
  if (dt_stamp_visible()) dt_draw_stamp(px, py);
}

//------------------------------------------------------------------------------
// Results for the full-screen DT interface (ui.c, vna_modules/dt_ui.c)
//------------------------------------------------------------------------------
void dt_analyze(dt_result_t *out) {
  prepare_dt_analyzer(0, MEASURE_UPD_SWEEP);
  out->flags = dt.flags;
  out->swr = dt.swr; out->r = dt.r; out->x = dt.x;
  out->f_dip = dt.f_dip; out->bw_lo = dt.bw_lo; out->bw_hi = dt.bw_hi;
  out->stamp = dt_stamp_visible();
}

float dt_swr_point(int i) {
  if (i < 0) i = 0;
  if (i >= sweep_points) i = sweep_points - 1;
  return dt_swr_at(i);
}

float dt_swr_at_freq(freq_t f) {
  if (frequency1 <= frequency0 || sweep_points < 2) return dt_swr_point(0);
  if (f <= frequency0) return dt_swr_point(0);
  if (f >= frequency1) return dt_swr_point(sweep_points - 1);
  return dt_swr_point((int)((uint64_t)(f - frequency0) * (sweep_points - 1) / (frequency1 - frequency0)));
}

//------------------------------------------------------------------------------
// Actions called from the menu (ui.c)
//------------------------------------------------------------------------------
void dt_enter(void) {
  // One SWR trace on S11, other traces off
  set_trace_type(0, TRC_SWR, 0);
  for (int t = 1; t < TRACES_MAX; t++)
    if (trace[t].enabled) set_trace_enable(t, false);
  if (!trace[0].enabled) set_trace_enable(0, true);
  dt.flags = 0;
  plot_set_measure_mode(MEASURE_DT_ANALYZER);
}

// Pick the saved slot whose calibration covers [lo, hi] with the smallest span
static int dt_find_cal_slot(freq_t lo, freq_t hi) {
  int best = -1;
  freq_t best_span = 0;
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    const properties_t *p = get_properties(id);
    if (p == NULL) continue;
    if (p->_cal_frequency0 > lo || p->_cal_frequency1 < hi) continue;
    freq_t span = p->_cal_frequency1 - p->_cal_frequency0;
    if (best < 0 || span < best_span) { best = id; best_span = span; }
  }
  return best;
}

// Saved slot whose calibration covers the band, or -1 (used for menu labels)
int dt_band_cal_slot(int b) {
  if (b < 0 || b >= DT_BAND_COUNT) return -1;
  return dt_find_cal_slot(dt_bands[b].lo, dt_bands[b].hi);
}

// Returns saved slot that was loaded, or -1 if none matched
int dt_select_band(int b) {
  if (b < 0 || b >= DT_BAND_COUNT) return -1;
  freq_t lo = dt_bands[b].lo, hi = dt_bands[b].hi;
  freq_t margin = (hi - lo) / 2;                     // show half a band each side
  freq_t start = lo - margin, stop = hi + margin;
  // Prefer a slot covering the whole view, then one covering at least the band
  int slot = dt_find_cal_slot(start, stop);
  if (slot < 0) slot = dt_find_cal_slot(lo, hi);
  if (slot >= 0) load_properties(slot);
  set_sweep_frequency(ST_START, start);
  set_sweep_frequency(ST_STOP,  stop);
  dt_band = b;
  dt_target_freq = lo + (hi - lo) / 2;
  dt_enter();
  return slot;
}

void dt_set_target_from_marker(void) {
  if (active_marker != MARKER_INVALID)
    dt_target_freq = markers[active_marker].frequency;
  request_to_redraw(REDRAW_AREA);
}

#endif // __DT_ANALYZER__
