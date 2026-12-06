/*
 * Dude Tested full-screen interface (portrait, ports on top).
 *
 * Included at the end of ui.c so it can use the button and touch helpers.
 * Screens are drawn by dt_screens.c from a dt_model_t that this file fills
 * from the live firmware state. The stock DiSlord screens stay available as
 * "Classic Mode" (landscape).
 *
 * GPL v3 or later, same as NanoVNA-D.
 */
#ifdef __DT_UI__
#include "dt_screens.h"

void lcd_set_rotation(uint8_t r);
void lcd_set_flip(bool flip);
#define DT_ROT_PORTRAIT      3     // MADCTL MX: ports on top (H4 turned a quarter turn clockwise)
#define DT_ROT_PORTRAIT_ALT  1     // the other portrait orientation, selectable in Settings

// Settings kept in the config's spare bytes, so the config layout does not change
#define DT_CFG_THEME     config._reserved[0]
#define DT_CFG_FLAGS     config._reserved[1]
#define DT_FLAG_ROT_ALT  0x01
#define DT_FLAG_JOG_REV  0x02
#define DT_FLAG_CLASSIC  0x04      // start in Classic Mode

enum { V_MENU, V_CHECK, V_GROUPS, V_BANDS, V_CAL_SETUP, V_CAL_STEP, V_CAL_DONE, V_SETTINGS, V_ABOUT };

typedef struct { const char *name, *span; freq_t lo, hi; uint8_t slot; } dt_calrange_t;
static const dt_calrange_t dt_cal_ranges[] = {
  {"HF ALL",    "1.5\x83" "31 MHz",    1500000,   31000000, 0},
  {"VHF/UHF",   "45\x83" "475 MHz",   45000000,  475000000, 1},
  {"LoRa/33cm", "800\x83" "1000 MHz", 800000000, 1000000000, 2},
};
#define DT_CAL_PRESETS 3

static const struct { const char *name, *span; uint8_t first, count; } dt_groups[] = {
  {"HF",             "160m\x83" "10m",   DT_BAND_HF_FIRST,   DT_BAND_VU_FIRST - DT_BAND_HF_FIRST},
  {"VHF / UHF",      "6m\x83" "33cm",    DT_BAND_VU_FIRST,   DT_BAND_LORA_FIRST - DT_BAND_VU_FIRST},
  {"LoRa / ISM",     "433 \x80 868 \x80 915", DT_BAND_LORA_FIRST, DT_BAND_SVC_FIRST - DT_BAND_LORA_FIRST},
  {"Other services", "Air \x80 Marine \x80 GMRS", DT_BAND_SVC_FIRST, DT_BAND_COUNT - DT_BAND_SVC_FIRST},
};

static struct {
  bool active, dirty, have;
  uint8_t view, sel, group;
  uint8_t cal_range;               // 0..2 presets, 3 = this band only
  uint8_t cal_step, cal_done, cal_warn, cal_busy;
  dt_result_t res;
} U;

static dt_model_t M;
static char dt_cal_name[12];

bool dt_ui_active(void) { return U.active; }

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
static int8_t dt_battery_pct(void) {
  int v = adc_vbat_read();
  if (v <= 0) return -1;
  int p = (v - 3200) * 100 / (4100 - 3200);
  return p < 0 ? 0 : p > 100 ? 100 : p;
}

static bool dt_cal_ok(void) { return (cal_status & CALSTAT_APPLY) != 0; }

// Name for a saved slot: preset name if it is one of ours, else "SLOT n"
static const char *dt_slot_name(int slot) {
  static char buf[8];
  if (slot < 0) return NULL;
  for (int i = 0; i < DT_CAL_PRESETS; i++)
    if (dt_cal_ranges[i].slot == slot) {
      const properties_t *p = get_properties(slot);
      if (p && p->_cal_frequency0 == dt_cal_ranges[i].lo && p->_cal_frequency1 == dt_cal_ranges[i].hi)
        return dt_cal_ranges[i].name;
    }
  char *e = dt_fmt_uint(buf + 5, slot);
  memcpy(buf, "SLOT ", 5);
  (void)e;
  return buf;
}

static void dt_view_range(int b, freq_t *lo, freq_t *hi) {
  freq_t m = (dt_bands[b].hi - dt_bands[b].lo) / 2;
  *lo = dt_bands[b].lo - m;
  *hi = dt_bands[b].hi + m;
}

static void dt_go(uint8_t view, uint8_t sel) {
  U.view = view;
  U.sel = sel;
  U.dirty = true;
}

static void dt_save_config(void) { config_save(); }

//------------------------------------------------------------------------------
// Model building
//------------------------------------------------------------------------------
static const char *const dt_menu_notes[] = {
  "Big SWR at the dip, 2:1 width and a trim hint for the chosen band.",
  "Opens the classic SWR graph. Turn the unit sideways.",
  "Opens the classic Smith chart. Turn the unit sideways.",
  "Opens the classic resistance and reactance graph. Turn the unit sideways.",
  "Step-by-step open, short and load calibration on PORT 1.",
  "Theme, screen orientation and jog direction.",
  "The full original NanoVNA-D screens and menus, in landscape.",
};

static void dt_set_keys(const char *a, const char *b, const char *c, const char *d) {
  M.keys[0] = a; M.keys[1] = b; M.keys[2] = c; M.keys[3] = d;
}

static void dt_build_model(void) {
  memset(&M, 0, sizeof M);
  M.theme = DT_CFG_THEME % DT_THEME_COUNT;
  M.battery = dt_battery_pct();
  M.cal = -1;
  M.sel = U.sel;
  switch (U.view) {
  case V_MENU: {
    M.screen = DT_SCR_MENU; M.title = "MAIN MENU"; M.numbered = 1;
    M.cal = dt_cal_ok();
    static const char *const labels[] = {"Antenna Check", "SWR Chart", "Smith Chart", "R + jX Chart", "Calibrate", "Settings", "Classic Mode"};
    for (int i = 0; i < 7; i++) M.items[i].label = labels[i];
    M.items[0].value = dt_band >= 0 ? dt_bands[dt_band].name : NULL;
    M.items[1].value = M.items[2].value = M.items[3].value = "landscape";
    M.items[4].value = dt_cal_ok() ? "OK" : "NEEDED";
    M.items[4].value_good = dt_cal_ok(); M.items[4].value_warn = !dt_cal_ok();
    M.n_items = 7;
    M.note = dt_menu_notes[U.sel < 7 ? U.sel : 0];
    dt_set_keys("UP", "DOWN", "BACK", "OPEN");
    break;
  }
  case V_CHECK: {
    M.screen = DT_SCR_CHECK; M.title = "ANTENNA CHECK";
    M.band = dt_band >= 0 ? dt_bands[dt_band].name : NULL;
    M.cal = dt_cal_ok();
    dt_set_keys("BAND", "TARGET", "THEME", "MENU");
    M.f0 = frequency0; M.f1 = frequency1;
    M.target = dt_target_freq ? dt_target_freq : get_sweep_frequency(ST_CENTER);
    if (dt_band >= 0) { M.band_lo = dt_bands[dt_band].lo; M.band_hi = dt_bands[dt_band].hi; }
    if (U.have) {
      M.flags = U.res.flags; M.swr = U.res.swr; M.r = U.res.r; M.x = U.res.x;
      M.f_dip = U.res.f_dip; M.bw = U.res.bw_hi - U.res.bw_lo; M.stamp = U.res.stamp;
      if (M.band_hi > M.band_lo) { M.swr_edge_lo = dt_swr_at_freq(M.band_lo); M.swr_edge_hi = dt_swr_at_freq(M.band_hi); }
      int n = sweep_points < DT_CURVE_MAX ? sweep_points : DT_CURVE_MAX;
      for (int i = 0; i < n; i++) M.curve[i] = dt_swr_point(i * (sweep_points - 1) / (n - 1));
      M.curve_n = n;
    }
    break;
  }
  case V_GROUPS:
    M.screen = DT_SCR_LIST; M.title = "BANDS";
    for (int i = 0; i < 4; i++) { M.items[i].label = dt_groups[i].name; M.items[i].value = dt_groups[i].span; }
    M.n_items = 4;
    M.note = "Pick a group, then a band. Bands without a calibration go straight to the calibration steps.";
    dt_set_keys("UP", "DOWN", "BACK", "SELECT");
    break;
  case V_BANDS: {
    M.screen = DT_SCR_LIST; M.title = dt_groups[U.group].name;
    int first = dt_groups[U.group].first, n = dt_groups[U.group].count;
    for (int i = 0; i < n && i < DT_LIST_MAX; i++) {
      int slot = dt_band_cal_slot(first + i);
      M.items[i].label = dt_bands[first + i].name;
      M.items[i].value = slot >= 0 ? dt_slot_name(slot) : "NO CAL";
      M.items[i].value_warn = slot < 0;
    }
    M.n_items = n;
    dt_set_keys("UP", "DOWN", "BACK", "SELECT");
    break;
  }
  case V_CAL_SETUP:
    M.screen = DT_SCR_LIST; M.title = "CALIBRATE"; M.cal = dt_cal_ok();
    for (int i = 0; i < DT_CAL_PRESETS; i++) { M.items[i].label = dt_cal_ranges[i].name; M.items[i].value = dt_cal_ranges[i].span; }
    M.items[0].label = "HF all bands"; M.items[1].label = "VHF / UHF"; M.items[2].label = "LoRa / 33cm";
    M.n_items = DT_CAL_PRESETS;
    if (dt_band >= 0) { M.items[3].label = "This band only"; M.items[3].value = dt_bands[dt_band].name; M.n_items = 4; }
    M.note = "You need the OPEN, SHORT and LOAD from the kit. Takes about a minute, and every band in the range is then ready to measure.";
    dt_set_keys("UP", "DOWN", "BACK", "START");
    break;
  case V_CAL_STEP:
    M.screen = DT_SCR_CAL_STEP; M.cal_name = dt_cal_name;
    M.cal_step = U.cal_step; M.cal_done_mask = U.cal_done; M.cal_warn = U.cal_warn; M.cal_busy = U.cal_busy;
    M.key_wide_last = 1;
    if (U.cal_busy)      dt_set_keys("BACK", "MEASURING", NULL, NULL);
    else if (U.cal_warn) dt_set_keys("BACK", "IGNORE", "MEASURE AGAIN", NULL);
    else                 dt_set_keys("BACK", "MEASURE", NULL, NULL);
    break;
  case V_CAL_DONE: {
    M.screen = DT_SCR_CAL_DONE; M.title = "CALIBRATE"; M.cal = 1;
    M.cal_name = dt_cal_name; M.cal_lo = frequency0; M.cal_hi = frequency1; M.cal_points = sweep_points;
    int first = -1, last = -1;
    for (int b = 0; b < DT_BAND_COUNT && M.cal_band_n < 12; b++)
      if (dt_bands[b].lo >= cal_frequency0 && dt_bands[b].hi <= cal_frequency1) {
        M.cal_band_list[M.cal_band_n++] = dt_bands[b].name;
        if (first < 0) first = b;
        last = b;
      }
    static char span[24];
    if (first >= 0) {
      char *p = span;
      for (const char *s = dt_bands[first].name; *s; ) *p++ = *s++;
      if (last != first) { *p++ = ' '; *p++ = '\x83'; *p++ = ' '; for (const char *s = dt_bands[last].name; *s; ) *p++ = *s++; }
      *p = 0;
      M.cal_bands = span;
    } else M.cal_bands = "-";
    M.key_wide_last = 1;
    dt_set_keys("REDO", "MENU", "ANTENNA CHECK", NULL);
    break;
  }
  case V_SETTINGS:
    M.screen = DT_SCR_LIST; M.title = "SETTINGS";
    M.items[0].label = "Theme";          M.items[0].value = dt_themes[M.theme].name;
    M.items[1].label = "Screen";         M.items[1].value = (DT_CFG_FLAGS & DT_FLAG_ROT_ALT) ? "Flipped" : "Ports on top";
    M.items[2].label = "Jog direction";  M.items[2].value = (DT_CFG_FLAGS & DT_FLAG_JOG_REV) ? "Reversed" : "Normal";
    M.items[3].label = "About";
    M.items[4].label = "Classic Mode";
    M.n_items = 5;
    M.note = "Screen: choose Flipped if the picture is upside down with the ports on top. Jog: swap it if up and down feel backwards.";
    dt_set_keys("UP", "DOWN", "BACK", "CHANGE");
    break;
  case V_ABOUT:
    M.screen = DT_SCR_ABOUT; M.title = "ABOUT";
    M.version = "DT-0.4.1 \x80 NanoVNA-D 1.2.52";
    dt_set_keys("BACK", NULL, NULL, NULL);
    break;
  }
}

//------------------------------------------------------------------------------
// Drawing
//------------------------------------------------------------------------------
static void dt_flush(int y, int h, const uint16_t *buf) {
  (void)buf;                       // buf is spi_buffer, which lcd_bulk sends
  lcd_bulk(0, y, DT_W, h);
}

static void dt_render(void) {
  uint32_t size;
  void *mem = plot_scratch_memory(&size);
  dt_gfx_set_memory(mem, size);
  dt_build_model();
  dt_screen_build(&M);
  dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
  U.dirty = false;
}

bool dt_ui_draw(uint16_t redraw) {
  if (!U.active) return false;
  if (redraw & REDRAW_PLOT) {            // a sweep finished
    dt_analyze(&U.res);
    U.have = true;
    if (U.view == V_CHECK) U.dirty = true;
  }
  if (U.dirty) dt_render();
  return true;
}

//------------------------------------------------------------------------------
// Enter / leave
//------------------------------------------------------------------------------
void dt_ui_enter(void) {
  if (ui_mode != UI_NORMAL) ui_mode_normal();
  U.active = true;
  lcd_set_rotation((DT_CFG_FLAGS & DT_FLAG_ROT_ALT) ? DT_ROT_PORTRAIT_ALT : DT_ROT_PORTRAIT);
  if (DT_CFG_FLAGS & DT_FLAG_CLASSIC) { DT_CFG_FLAGS &= ~DT_FLAG_CLASSIC; dt_save_config(); }
  dt_go(V_MENU, 0);
}

static void dt_ui_leave(int chart) {
  U.active = false;
#ifdef __FLIP_DISPLAY__
  lcd_set_flip(VNA_MODE(VNA_MODE_FLIP_DISPLAY));
#else
  lcd_set_rotation(0);
#endif
  if (chart) {
    plot_set_measure_mode(MEASURE_NONE);
    for (int t = 1; t < TRACES_MAX; t++) if (trace[t].enabled) set_trace_enable(t, false);
    if (!trace[0].enabled) set_trace_enable(0, true);
    if (chart == 1) set_trace_type(0, TRC_SWR, 0);
    if (chart == 2) set_trace_type(0, TRC_SMITH, 0);
    if (chart == 3) { set_trace_type(0, TRC_R, 0); set_trace_enable(1, true); set_trace_type(1, TRC_X, 0); }
  }
  request_to_redraw(REDRAW_ALL | REDRAW_PLOT);
}

void dt_ui_start(void) {
  // Jog held up or down at power-on: stay in Classic Mode. (Holding the push
  // button at power-on enters the update bootloader on the H4, so it is not used.)
  if (get_buttons() & (BUTTON_UP | BUTTON_DOWN)) return;
  if (!(DT_CFG_FLAGS & DT_FLAG_CLASSIC)) dt_ui_enter();
}

//------------------------------------------------------------------------------
// Calibration wizard
//------------------------------------------------------------------------------
static const uint8_t dt_cal_type[3] = {CAL_OPEN, CAL_SHORT, CAL_LOAD};

static void dt_cal_begin(uint8_t range) {
  freq_t lo, hi;
  U.cal_range = range;
  if (range < DT_CAL_PRESETS) {
    lo = dt_cal_ranges[range].lo; hi = dt_cal_ranges[range].hi;
    strcpy(dt_cal_name, dt_cal_ranges[range].name);
  } else {
    dt_view_range(dt_band, &lo, &hi);
    strcpy(dt_cal_name, dt_bands[dt_band].name);
  }
  set_sweep_points(SWEEP_POINTS_MAX);
  set_sweep_frequency(ST_START, lo);
  set_sweep_frequency(ST_STOP, hi);
  cal_status = 0;
  U.cal_step = U.cal_done = U.cal_warn = U.cal_busy = 0;
  dt_go(V_CAL_STEP, 0);
}

static float dt_mag(const float *v) { return vna_sqrtf(v[0] * v[0] + v[1] * v[1]); }

// What the part just measured on PORT 1 looks like, 0 if it looks right.
// Open and short read 180 degrees apart at every frequency (internal wiring
// shifts both equally), and a load reads far smaller than either.
static uint8_t dt_cal_check(uint8_t step) {
  int n = sweep_points, votes_load = 0, votes_open = 0, votes_short = 0;
  for (int i = 0; i < n; i++) {
    const float *o = cal_data[CAL_OPEN][i], *s = cal_data[CAL_SHORT][i], *l = cal_data[CAL_LOAD][i];
    if (step == 0) {
      if (dt_mag(o) < 0.25f) votes_load++;
    } else if (step == 1) {
      if (dt_mag(s) < 0.25f * dt_mag(o)) votes_load++;
      else if (s[0] * o[0] + s[1] * o[1] > 0) votes_open++;          // same direction as the open
    } else {
      float mo = dt_mag(o), ms = dt_mag(s), ml = dt_mag(l);
      if (ml > 0.5f * (mo + ms) * 0.5f) {
        float dopen = (l[0] - o[0]) * (l[0] - o[0]) + (l[1] - o[1]) * (l[1] - o[1]);
        float dshort = (l[0] - s[0]) * (l[0] - s[0]) + (l[1] - s[1]) * (l[1] - s[1]);
        if (dopen < dshort) votes_open++; else votes_short++;
      }
    }
  }
  int half = n / 2;
  if (votes_load > half) return 3;
  if (votes_open > half) return 1;
  if (votes_short > half) return 2;
  return 0;
}

static void dt_cal_advance(void) {
  U.cal_warn = 0;
  U.cal_done |= 1 << U.cal_step;
  if (U.cal_step < 2) { U.cal_step++; U.dirty = true; return; }
  // All three done: compute and save
  cal_done();
  int slot = U.cal_range < DT_CAL_PRESETS ? dt_cal_ranges[U.cal_range].slot : 3 + (dt_band & 3);
  caldata_save(slot);
  dt_go(V_CAL_DONE, 0);
}

static void dt_cal_measure(void) {
  U.cal_busy = 1; U.cal_warn = 0;
  dt_render();                                     // show "measuring" first
  last_button = 0;
  cal_collect(dt_cal_type[U.cal_step]);
  U.cal_busy = 0;
  U.cal_warn = dt_cal_check(U.cal_step);
  if (!U.cal_warn) dt_cal_advance();
  U.dirty = true;
}

//------------------------------------------------------------------------------
// Actions
//------------------------------------------------------------------------------
static int dt_list_len(void) {
  switch (U.view) {
    case V_MENU:      return 7;
    case V_GROUPS:    return 4;
    case V_BANDS:     return dt_groups[U.group].count;
    case V_CAL_SETUP: return dt_band >= 0 ? 4 : DT_CAL_PRESETS;
    case V_SETTINGS:  return 5;
  }
  return 0;
}

static void dt_back(void) {
  switch (U.view) {
    case V_MENU:      dt_go(V_CHECK, 0); break;
    case V_CHECK:     dt_go(V_MENU, 0); break;
    case V_GROUPS:    dt_go(dt_band >= 0 ? V_CHECK : V_MENU, 0); break;
    case V_BANDS:     dt_go(V_GROUPS, U.group); break;
    case V_CAL_SETUP: dt_go(V_MENU, 4); break;
    case V_CAL_STEP:  dt_go(V_CAL_SETUP, U.cal_range); break;
    case V_CAL_DONE:  dt_go(V_MENU, 0); break;
    case V_SETTINGS:  dt_go(V_MENU, 5); break;
    case V_ABOUT:     dt_go(V_SETTINGS, 3); break;
  }
}

static void dt_open_check(void) {
  if (dt_band >= 0) dt_select_band(dt_band);       // reloads the best calibration for the band
  else dt_enter();
  dt_go(V_CHECK, 0);
}

static void dt_select(void) {
  switch (U.view) {
  case V_MENU:
    switch (U.sel) {
      case 0: if (dt_band >= 0) dt_open_check(); else dt_go(V_GROUPS, 0); break;
      case 1: case 2: case 3: dt_ui_leave(U.sel); break;
      case 4: dt_go(V_CAL_SETUP, 0); break;
      case 5: dt_go(V_SETTINGS, 0); break;
      case 6: DT_CFG_FLAGS |= DT_FLAG_CLASSIC; dt_save_config(); dt_ui_leave(0); break;
    }
    break;
  case V_GROUPS: {
    U.group = U.sel;
    int sel = 0;
    if (dt_band >= dt_groups[U.group].first && dt_band < dt_groups[U.group].first + dt_groups[U.group].count)
      sel = dt_band - dt_groups[U.group].first;
    dt_go(V_BANDS, sel);
    break;
  }
  case V_BANDS: {
    int b = dt_groups[U.group].first + U.sel;
    if (dt_band_cal_slot(b) < 0) {                 // no calibration covers it: calibrate first
      dt_band = b;
      int sel = 3;
      for (int i = 0; i < DT_CAL_PRESETS; i++)
        if (dt_bands[b].lo >= dt_cal_ranges[i].lo && dt_bands[b].hi <= dt_cal_ranges[i].hi) { sel = i; break; }
      dt_go(V_CAL_SETUP, sel);
    } else {
      dt_select_band(b);
      dt_go(V_CHECK, 0);
    }
    break;
  }
  case V_CAL_SETUP: dt_cal_begin(U.sel); break;
  case V_CAL_STEP:  if (!U.cal_busy) dt_cal_measure(); break;
  case V_CAL_DONE:  dt_open_check(); break;
  case V_SETTINGS:
    switch (U.sel) {
      case 0: DT_CFG_THEME = (DT_CFG_THEME + 1) % DT_THEME_COUNT; dt_save_config(); break;
      case 1: DT_CFG_FLAGS ^= DT_FLAG_ROT_ALT; dt_save_config();
              lcd_set_rotation((DT_CFG_FLAGS & DT_FLAG_ROT_ALT) ? DT_ROT_PORTRAIT_ALT : DT_ROT_PORTRAIT); break;
      case 2: DT_CFG_FLAGS ^= DT_FLAG_JOG_REV; dt_save_config(); break;
      case 3: dt_go(V_ABOUT, 0); return;
      case 4: DT_CFG_FLAGS |= DT_FLAG_CLASSIC; dt_save_config(); dt_ui_leave(0); return;
    }
    U.dirty = true;
    break;
  case V_ABOUT: dt_back(); break;
  }
}

static void dt_move(int dir) {
  if (DT_CFG_FLAGS & DT_FLAG_JOG_REV) dir = -dir;
  if (U.view == V_CHECK) {                         // jog nudges the target frequency
    freq_t span = dt_band >= 0 ? dt_bands[dt_band].hi - dt_bands[dt_band].lo : frequency1 - frequency0;
    freq_t step = span / 50 ? span / 50 : 1;
    freq_t t = dt_target_freq ? dt_target_freq : get_sweep_frequency(ST_CENTER);
    if (dir > 0 && t + step <= frequency1) t += step;
    if (dir < 0 && t >= frequency0 + step) t -= step;
    dt_target_freq = t;
    U.dirty = true;
    return;
  }
  int n = dt_list_len();
  if (!n) return;
  U.sel = (U.sel + n + (dir > 0 ? 1 : -1)) % n;
  U.dirty = true;
}

// Soft key k pressed on the current view
static void dt_key(int k) {
  switch (U.view) {
  case V_CHECK:
    if (k == 0) dt_go(V_GROUPS, 0);
    if (k == 1) { dt_target_freq = dt_band >= 0 ? dt_bands[dt_band].lo + (dt_bands[dt_band].hi - dt_bands[dt_band].lo) / 2 : 0; U.dirty = true; }
    if (k == 2) { DT_CFG_THEME = (DT_CFG_THEME + 1) % DT_THEME_COUNT; dt_save_config(); U.dirty = true; }
    if (k == 3) dt_go(V_MENU, 0);
    break;
  case V_CAL_STEP:
    if (U.cal_busy) break;
    if (k == 0) dt_back();
    else if (U.cal_warn && k == 1) dt_cal_advance();
    else dt_cal_measure();
    break;
  case V_CAL_DONE:
    if (k == 0) dt_cal_begin(U.cal_range);
    if (k == 1) dt_go(V_MENU, 0);
    if (k == 2) dt_open_check();
    break;
  case V_ABOUT:
    dt_back();
    break;
  default:                                         // lists: UP DOWN BACK SELECT
    if (k == 0) dt_move(DT_CFG_FLAGS & DT_FLAG_JOG_REV ? 1 : -1);
    if (k == 1) dt_move(DT_CFG_FLAGS & DT_FLAG_JOG_REV ? -1 : 1);
    if (k == 2) dt_back();
    if (k == 3) dt_select();
    break;
  }
}

//------------------------------------------------------------------------------
// Input
//------------------------------------------------------------------------------
static void dt_touch(int lx, int ly) {
  // Landscape touch coordinates to portrait screen coordinates
  int x, y;
  if (DT_CFG_FLAGS & DT_FLAG_ROT_ALT) { x = ly; y = LCD_WIDTH - 1 - lx; }
  else                                { x = LCD_HEIGHT - 1 - ly; y = lx; }
  if (y >= DT_KEYS_Y) {
    dt_build_model();                              // key layout for this view
    int k = dt_key_at(&M, x);
    if (k >= 0) dt_key(k);
    return;
  }
  int row_h = U.view == V_MENU ? DT_MENU_ROW_H : DT_LIST_ROW_H;
  if (dt_list_len() && y >= DT_STATUS_H) {
    int i = (y - DT_STATUS_H) / row_h;
    if (i < dt_list_len()) { U.sel = i; dt_select(); }
    return;
  }
  if (U.view == V_CHECK && y < DT_STATUS_H + 100) dt_go(V_MENU, 0);   // tap the SWR to open the menu
}

static void dt_ui_input(void) {
  if (operation_requested & OP_LEVER) {
    uint16_t status = btn_check();
    if (status & EVT_BUTTON_SINGLE_CLICK) {
      if (btn_wait_release() == EVT_BUTTON_DOWN_LONG) dt_back();
      else if (U.view == V_CHECK) dt_go(V_MENU, 0);
      else if (U.view == V_CAL_STEP && U.cal_warn) dt_cal_measure();
      else dt_select();
    }
    if (status & EVT_UP)   dt_move(-1);
    if (status & EVT_DOWN) dt_move(1);
  }
  if (operation_requested & OP_TOUCH) {
    int status = touch_check();
    if (status == EVT_TOUCH_PRESSED) {
      int lx, ly;
      touch_position(&lx, &ly);
      dt_touch(lx, ly);
      while (touch_check() != EVT_TOUCH_RELEASED) chThdSleepMilliseconds(10);
    }
  }
  if (U.dirty && U.active) dt_render();
}
#endif // __DT_UI__
