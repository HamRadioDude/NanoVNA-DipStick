/*
 * Dude Tested antenna analysis for NanoVNA-D
 *
 * Finds the SWR dip in the current S11 sweep (with sub-point interpolation),
 * the 2:1 bandwidth, open / flat-response cases, and keeps the band presets
 * and their saved-calibration lookup. The full-screen interface
 * (vna_modules/dt_ui.c) draws the results.
 *
 * This file is included from measure.c (inside plot.c).
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#ifdef __DT_ANALYZER__

//------------------------------------------------------------------------------
// Band presets (ITU Region 2 / US edges). Menu groups: see DT_BAND_* in nanovna.h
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
  {1240000000U, 1300000000U, "23cm"},
  // LoRa / ISM (Meshtastic, sensors, gateways)
  {433050000, 434790000, "LoRa 433"},
  {863000000, 870000000, "LoRa 868"},
  {902000000, 928000000, "LoRa 915"},
  // Other services (antenna checks)
  {118000000, 137000000, "Airband"},
  {151820000, 154600000, "MURS"},
  {156000000, 162025000, "Marine"},
  {462550000, 467725000, "GMRS/FRS"},
  { 26965000,  27405000, "CB"},
};

freq_t dt_target_freq = 0;   // 0 = use sweep center
int8_t dt_band = -1;         // -1 = no band preset

#define DT_DIP_BELOW   0x01  // minimum at first point: real dip is below the sweep
#define DT_DIP_ABOVE   0x02  // minimum at last point: real dip is above the sweep
#define DT_BW_VALID    0x04  // SWR <= 2 somewhere
#define DT_BW_EDGE_LO  0x08  // 2:1 region runs off the low end of the sweep
#define DT_BW_EDGE_HI  0x10  // 2:1 region runs off the high end of the sweep
#define DT_FLAT        0x20  // no real dip (dummy load, broadband or very lossy feedline)
#define DT_OPEN        0x40  // total reflection everywhere: open / short / nothing connected
#define DT_VALID       0x80

#define DT_SWR_OK      2.0f
#define DT_FLAT_DELTA  0.05f

static struct {
  freq_t f_dip;
  freq_t bw_lo, bw_hi;
  float  swr, r, x;
  uint8_t flags;
} dt;

//------------------------------------------------------------------------------
// Analysis of the current sweep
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

// Easter egg: a perfect 1.00:1 real dip earns DUDE APPROVED for 4 seconds,
// re-armed once SWR climbs back to 1.02 or higher
#define DT_STAMP_SWR      1.005f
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

static void prepare_dt_analyzer(uint8_t type, uint8_t update_mask) {
  (void)type;
  if (!(update_mask & MEASURE_UPD_SWEEP)) return;
  int n = sweep_points, imin = 0;
  float smin = INFINITY, smax = 0.0f;
  for (int i = 0; i < n; i++) {
    float s = dt_swr_at(i);
    if (s < smin) { smin = s; imin = i; }
    if (s > smax) smax = s;
  }
  dt.flags = DT_VALID;
  dt.swr = smin;
  if (vna_isinff(smin)) {                            // nothing usable to measure
    dt.flags |= DT_OPEN;
    dt_stamp_update();
    return;
  }
  if (smax - smin < DT_FLAT_DELTA) dt.flags |= DT_FLAT;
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
  if (smin <= DT_SWR_OK) {                           // 2:1 bandwidth around the dip
    int l = imin, r = imin;
    dt.flags |= DT_BW_VALID;
    while (l > 0     && dt_swr_at(l - 1) <= DT_SWR_OK) l--;
    while (r < n - 1 && dt_swr_at(r + 1) <= DT_SWR_OK) r++;
    if (l == 0)     { dt.bw_lo = getFrequency(0);     dt.flags |= DT_BW_EDGE_LO; }
    else              dt.bw_lo = dt_cross(l, l - 1, DT_SWR_OK);
    if (r == n - 1) { dt.bw_hi = getFrequency(n - 1); dt.flags |= DT_BW_EDGE_HI; }
    else              dt.bw_hi = dt_cross(r, r + 1, DT_SWR_OK);
  }
  dt_stamp_update();
}

//------------------------------------------------------------------------------
// Results for the full-screen interface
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
// Band selection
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

// Saved slot whose calibration covers [lo, hi] with the smallest span
static int dt_find_cal_slot(freq_t lo, freq_t hi) {
  int best = -1;
  freq_t best_span = 0;
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    const properties_t *p = get_properties(id);
    if (p == NULL || !(p->_cal_status & CALSTAT_APPLY)) continue;
    if (p->_cal_frequency0 > lo || p->_cal_frequency1 < hi) continue;
    freq_t span = p->_cal_frequency1 - p->_cal_frequency0;
    if (best < 0 || span < best_span) { best = id; best_span = span; }
  }
  return best;
}

int dt_band_cal_slot(int b) {
  if (b < 0 || b >= DT_BAND_COUNT) return -1;
  return dt_find_cal_slot(dt_bands[b].lo, dt_bands[b].hi);
}

int dt_any_cal_slot(void) {
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    const properties_t *p = get_properties(id);
    if (p && (p->_cal_status & CALSTAT_APPLY)) return id;
  }
  return -1;
}

//------------------------------------------------------------------------------
// Tune mode: one frequency, measured over and over
//------------------------------------------------------------------------------
static int8_t dt_tune_slot = -2;

void dt_tune_reset(void) { dt_tune_slot = -2; }

// Sweep only f (a short CW sweep, averaged); loads the calibration that covers it.
// Returns the slot in use, or -1 if no calibration covers f.
int dt_tune_set(freq_t f) {
  int slot = dt_find_cal_slot(f, f);
  if (slot >= 0 && slot != dt_tune_slot) load_properties(slot);
  dt_tune_slot = slot;
  set_sweep_points(SWEEP_POINTS_MIN);
  set_sweep_frequency(ST_CW, f);
  return slot;
}

// Average of the last sweep at the tune frequency
void dt_tune_read(float *s, float *r, float *x) {
  float g[2] = {0.0f, 0.0f};
  int n = sweep_points;
  for (int i = 0; i < n; i++) { g[0] += measured[0][i][0]; g[1] += measured[0][i][1]; }
  g[0] /= n; g[1] /= n;
  *s = swr(0, g); *r = resistance(0, g); *x = reactance(0, g);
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

#endif // __DT_ANALYZER__
