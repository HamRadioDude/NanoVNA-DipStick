// PC simulator for the Dude Tested interface. Compiles the real
// vna_modules/dt_analyzer.c, dt_ui.c, dt_screens.c, dt_gfx.c and dt_fonts.c
// against stand-ins for the NanoVNA hardware: a simulated antenna, calibration
// parts on PORT 1, jog switch, touch screen and LCD. A script then walks every
// path, checks where each action lands, and saves each screen.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <complex.h>
#include <stddef.h>
#include "golden.h"
#if defined(DT_H4_PCLINK)
#define DT_SIM_SETTINGS_COUNT 14
#elif defined(DTAPI)
#define DT_SIM_SETTINGS_COUNT 13
#else
#define DT_SIM_SETTINGS_COUNT 12
#endif

//------------------------------------------------------------------------------
// Firmware stand-ins
//------------------------------------------------------------------------------
typedef uint32_t freq_t;
typedef uint32_t systime_t;
#define SWEEP_POINTS_MAX 201
#ifdef DT_V2
#if defined(DT_FV2) && !defined(DT_FV2_REVC) && !defined(DT_FV3) && !defined(DT_F1)
#define SAVEAREA_MAX 6        // the F V2 Rev.D: a sixth slot, for Everything (as NANOVNA_F_V2/dipstick.c)
#else
#define SAVEAREA_MAX 5        // the NanoVNA V2_2 port's slots
#endif
#else
#define SAVEAREA_MAX 7
#endif
#define TRACES_MAX 4
#ifdef DT_V2_28
#define LCD_WIDTH 320         // the 2.8" V2_2: build with -DDT_V2 -DDT_V2_28
#define LCD_HEIGHT 240
#else
#define LCD_WIDTH 480
#define LCD_HEIGHT 320
#endif
#define SPI_BUFFER_SIZE 2048
#define INFINITY_F INFINITY
#define vna_isinff(x) isinf(x)
#define vna_sqrtf(x) sqrtf(x)
#define MS2ST(ms) ((systime_t)(ms))
#define __DT_ANALYZER__
#define __DT_UI__
#define __LCD_BRIGHTNESS__
enum { ST_START, ST_STOP, ST_CENTER, ST_SPAN, ST_CW };
#define SWEEP_POINTS_MIN 21
#define FREQUENCY_MIN 600
#define FREQUENCY_MAX 2700000000U
enum { TRC_LOGMAG = 0, TRC_SMITH = 3, TRC_SWR = 6, TRC_R = 9, TRC_X = 10 };
#define MEASURE_NONE 0
#define MEASURE_DT_ANALYZER 7
#define MEASURE_UPD_SWEEP 1
#define CALSTAT_APPLY 0x100
#define CAL_LOAD 0
#define CAL_OPEN 1
#define CAL_SHORT 2
#define CAL_THRU 3
#define CAL_ISOLN 4
#define CALSTAT_ED 0x01
#define CALSTAT_ES 0x20
#define CALSTAT_ER 0x40
#define CALSTAT_LOAD  0x01      // as nanovna.h: what was measured (until cal_done turns it into terms)
#define CALSTAT_OPEN  0x02
#define CALSTAT_SHORT 0x04
#define CALSTAT_THRU  0x08
#define CALSTAT_ISOLN 0x10
#define CALSTAT_ET    0x80
#define ETERM_ER 2
#define ETERM_ET 3
#define REDRAW_PLOT 0x01
#define REDRAW_ALL  0x02
#define UI_NORMAL 0
#define OP_LEVER 1
#define OP_TOUCH 2
#define EVT_BUTTON_SINGLE_CLICK 0x01
#define EVT_BUTTON_DOWN_LONG    0x04
#define EVT_UP   0x10
#define EVT_DOWN 0x20
#define EVT_TOUCH_NONE     0
#define EVT_TOUCH_DOWN     1
#define EVT_TOUCH_PRESSED  2
#define EVT_TOUCH_RELEASED 3
#define BUTTON_UP   1
#define BUTTON_DOWN 2
#define BUTTON_PUSH 4
#if defined(DT_H4_PCLINK) || defined(DTAPI)
enum { VNA_MODE_CONNECTION = 11 };
enum { VNA_MODE_CLR = 0, VNA_MODE_SET, VNA_MODE_TOGGLE };
static int sim_serial =
#ifdef DTAPI
  1;
#else
  0;
#endif
static int sim_console_resets;
#define VNA_MODE(x) ((x) == VNA_MODE_CONNECTION ? sim_serial : 0)
static void apply_VNA_mode(int idx, int op) {
  if (idx != VNA_MODE_CONNECTION) return;
  int old = sim_serial;
  if (op == VNA_MODE_TOGGLE) sim_serial ^= 1;
  else sim_serial = op == VNA_MODE_SET;
  if (sim_serial != old) sim_console_resets++;
}
#else
#define VNA_MODE(x) 0
#endif

typedef struct { freq_t lo, hi; const char *name; } dt_band_t;
#ifdef DT_V2
#define DT_BAND_COUNT     26
#else
#define DT_BAND_COUNT     24
#endif
#define DT_BAND_HF_FIRST    0
#define DT_BAND_VU_FIRST   10
#define DT_BAND_LORA_FIRST 16
#define DT_BAND_SVC_FIRST  19
#ifndef DT_V2
#define DT_CUSTOM_RANGE         // as nanovna.h: the H4 has the custom range, the ports do not yet
#define DT_S21                  // and the PORT 2 screens
#define DT_TUNE_UNCAL           // as nanovna.h: Tune Mode drops another range's calibration where none covers f (#165)
#define DT_BUILD_DAY "2026-12-15"   // the build time, as the Makefile gives it to the H4. Fixed here,
#define DT_BUILD_HM "20:07"         // so the About fingerprints do not change with the clock
#define DT_RES_MARK             // and the resonance marks on the Smith and R + jX charts
#endif
#ifdef DT_FV2
#define DT_CUSTOM_RANGE         // as NANOVNA_F_V2/dipstick.c: the F V2 family has the custom range from V0.19
#endif
#if defined(DT_FV2) && !defined(DT_FV3) && !defined(DT_F1)
#define DT_S21                  // the F V2 Rev.C and Rev.D from 2.0: the PORT 2 screens (as dt_screens.h, which comes later)
#define DT_RES_MARK
#endif
#ifdef DT_CUSTOM_RANGE
#define DT_BAND_CUSTOM    DT_BAND_COUNT
#define DT_BANDS_ALL      (DT_BAND_COUNT + 1)
#else
#define DT_BANDS_ALL      DT_BAND_COUNT
#endif
enum {
  DT_MODE_BAND = 0, DT_MODE_CW, DT_MODE_DIGI, DT_MODE_SSB, DT_MODE_AM, DT_MODE_FM, DT_MODE_COUNT
};
enum { DT_ITU_R1 = 1, DT_ITU_R2 = 2, DT_ITU_R3 = 3 };
typedef struct { uint8_t flags, stamp; float swr, r, x; freq_t f_dip, bw_lo, bw_hi; } dt_result_t;
#ifdef DT_RES_MARK              // as nanovna.h
typedef struct { freq_t f; float r, swr; } dt_reson_t;
#define DT_X_DEAD 2.0f
int dt_resonances(dt_reson_t *out, int max, int8_t *side, float dead);
#endif
extern const dt_band_t dt_bands[DT_BANDS_ALL];
#ifdef DT_CUSTOM_RANGE
extern freq_t dt_custom_lo, dt_custom_hi;
#endif
#ifdef DT_S21                   // as nanovna.h
enum { DT_FILT_NOSIG = 1, DT_FILT_FLAT, DT_FILT_BAND, DT_FILT_LOW, DT_FILT_HIGH, DT_FILT_NOTCH };
typedef struct { uint8_t type; float peak_db, notch_db; freq_t f_peak, f_notch, f_lo, f_hi; } dt_filter_t;
#endif
extern int8_t dt_mode;
extern int8_t dt_itu;
freq_t dt_band_lo(int b);
freq_t dt_band_hi(int b);
freq_t dt_band_center(int b);

typedef struct {
  freq_t _cal_frequency0, _cal_frequency1, _frequency0, _frequency1;
  uint16_t _cal_status, _sweep_points, _cal_sweep_points;
  uint8_t _reserved;
  float _cal_data[5][SWEEP_POINTS_MAX][2];
} properties_t;
#define DT_CAL_IMPORTED 0xD1
#define DT_LOG(...) do {} while (0)
#define DT_CAL_FROM_SD 0xD2
#define DT_CAL_STARTER 0xD3
static struct { uint8_t _reserved; float _cal_data[5][SWEEP_POINTS_MAX][2]; } current_props;
static int import_calls;
static int dt_import_old_cal(void) { import_calls++; return 0; }

static struct { uint8_t _reserved[4]; uint8_t _brightness; uint8_t _band_mode; uint32_t _serial_speed; } config = {{0}, 70, 0, 38400};
#ifdef DT_H4_PCLINK
static uint32_t sim_uart_speed;
static void shell_update_speed(uint32_t v) { config._serial_speed = sim_uart_speed = v; }
#endif
static int band_mode_set = -1;
static void si5351_set_band_mode(uint16_t t) { band_mode_set = t; }
static properties_t slots[SAVEAREA_MAX]; static bool slot_used[SAVEAREA_MAX];
static uint16_t cal_status; static freq_t cal_frequency0, cal_frequency1; static uint16_t cal_sweep_points;
static float cal_data[5][SWEEP_POINTS_MAX][2];   // (the error terms of the calibration in use, as the firmware's cal_data)
static freq_t frequency0 = 50000, frequency1 = 900000000; static int sweep_points = 101;
static float measured[2][SWEEP_POINTS_MAX][2];
static struct { bool enabled; int type; } trace[TRACES_MAX] = {{true, 0}, {true, 0}, {false, 0}, {false, 0}};
static int ui_mode = UI_NORMAL, measure_mode, rotation, brightness_set, touch_cal_runs, config_saves;
static uint16_t last_button, operation_requested;
static systime_t sim_now = 1000;
static uint16_t spi_buffer[SPI_BUFFER_SIZE];
static uint32_t scratch[8020 / 4];
#ifndef DT_SCALE2
#define DT_SCALE2 2             // 3: the NanoVNA-F V2's 480 x 720 (build with dt_fonts_x15.c)
#endif
#ifdef DT_FV2
#define DT_TUNE_UNCAL           // as NANOVNA_F_V2/dipstick.c: Tune Mode drops another range's calibration where none covers f (#165)
#endif
#ifdef DT_V2_28
#define SIM_DW 240
#define SIM_DH 320
#else
#define SIM_DW (320 * DT_SCALE2 / 2)
#endif
#ifdef DT_V2_28
#elif defined(DT_FV2)
#define SIM_DH (532 * DT_SCALE2 / 2)   // the F V2's taller layout (DT_H in dt_gfx.h)
#else
#define SIM_DH (480 * DT_SCALE2 / 2)
#endif
static uint8_t fb[SIM_DH][SIM_DW][3];

static systime_t chVTGetSystemTimeX(void) { return sim_now; }
static void chThdSleepMilliseconds(int ms) { sim_now += ms; }
static freq_t getFrequency(int i) { return frequency0 + (uint64_t)(frequency1 - frequency0) * i / (sweep_points - 1); }
static freq_t getFrequencyStep(void) { return (frequency1 - frequency0) / (sweep_points - 1); }
static freq_t get_sweep_frequency(int t) { return t == ST_CENTER ? frequency0 / 2 + frequency1 / 2 : t == ST_START ? frequency0 : frequency1; }
static float linear(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1]); }
#define VNA_PI 3.14159265358979323846f
#define vna_atan2f atan2f
static inline void vna_sincosf(float a, float *sn, float *cs) { a *= 2 * VNA_PI; *sn = sinf(a); *cs = cosf(a); }
#define vna_log10f_x_10(x) (10.0f * log10f(x))
typedef struct { uint8_t flags; float delay; float loss_lo, loss_hi; freq_t f_lo, f_hi; } dt_cable_t;   // as in nanovna.h
#ifdef DTAPI
#define DT_API_CABLE_POINTS 12
#define DT_API_CAL_RANGE_COUNT 4
enum { DT_API_WIFI_OFF, DT_API_WIFI_STA, DT_API_WIFI_AP, DT_API_WIFI_AP_STA, DT_API_WIFI_UNKNOWN };
enum { DT_API_SERIAL_IDLE, DT_API_SERIAL_BUSY };
enum { DT_API_SOURCE_NONE, DT_API_SOURCE_WEBGUI, DT_API_SOURCE_TCP, DT_API_SOURCE_USB };
enum {
  DT_API_CFG_THEME, DT_API_CFG_BRIGHTNESS, DT_API_CFG_SCREEN, DT_API_CFG_JOG,
  DT_API_CFG_REFERENCE, DT_API_CFG_REGION, DT_API_CFG_GENERATOR,
  DT_API_CFG_CONNECTION, DT_API_CFG_SERIAL_SPEED, DT_API_CFG_COUNT
};
typedef struct { uint16_t flags; uint8_t range, step, warning, complete, active; freq_t start, stop; } dt_api_calibration_t;
typedef struct { uint16_t seq, swr100; uint8_t band, curve_n; freq_t f_dip, f0, f1; } dt_api_saved_result_t;
typedef struct { uint8_t band, valid; int32_t loss100; uint32_t impedance; } dt_api_choke_result_t;
typedef struct {
  uint8_t valid, wifi_mode, rssi_percent, serial_state, serial_source;
} dt_api_esp32_status_t;
int dt_api_status_get(dt_api_esp32_status_t *status);
#define osalSysLock() ((void)0)
#define osalSysUnlock() ((void)0)
#endif
#define DT_CABLE_VALID   0x01
#define DT_CABLE_SHORT   0x02
#define DT_CABLE_LOADED  0x04
#define DT_CABLE_ALIAS   0x08
#define DT_CFG_FLAGS_RAW  config._reserved[1]
#define DT_FLAG_Z75       0x10
float dt_port_z(void);
static void dt_rereference(const float *v, float *o);   // in dt_analyzer.c, as on the H4
static float swr(int i, const float *v) { (void)i; float g[2]; dt_rereference(v, g); float x = linear(g); return x > 0.99f ? INFINITY : (1 + x) / (1 - x); }
static float resistance(int i, const float *v) { (void)i; float complex g = v[0] + I * v[1]; return crealf(50 * (1 + g) / (1 - g)); }
static float reactance(int i, const float *v) { (void)i; float complex g = v[0] + I * v[1]; return cimagf(50 * (1 + g) / (1 - g)); }
static void set_trace_type(int t, int ty, int ch) { (void)ch; trace[t].type = ty; }
static void set_trace_enable(int t, bool e) { trace[t].enabled = e; }
static void plot_set_measure_mode(int m) { measure_mode = m; }
static void request_to_redraw(int f) { (void)f; }
static const properties_t *get_properties(int id) { return slot_used[id] ? &slots[id] : NULL; }
// As main.c: a sweep that completed is fresh until update_frequencies() changes what is swept.
// set_sweep_frequency() and load_properties() always call it, set_sweep_points() when the count changes.
static bool dt_sweep_fresh;
static void set_sweep_points(int n) { if (n != sweep_points) dt_sweep_fresh = false; sweep_points = n; }
static void set_sweep_frequency(int t, freq_t f) {
  dt_sweep_fresh = false;
  if (t == ST_CW) { frequency0 = frequency1 = f; return; }
  if (t == ST_START) { frequency0 = f; if (frequency1 < f) frequency1 = f; }
  else { frequency1 = f; if (frequency0 > f) frequency0 = f; }
}
static int load_properties(int id) {
  const properties_t *p = &slots[id];
  dt_sweep_fresh = false;
  cal_status = p->_cal_status; cal_frequency0 = p->_cal_frequency0; cal_frequency1 = p->_cal_frequency1;
  cal_sweep_points = p->_cal_sweep_points; frequency0 = p->_frequency0; frequency1 = p->_frequency1; sweep_points = p->_sweep_points;
  current_props._reserved = p->_reserved;
  memcpy(cal_data, p->_cal_data, sizeof cal_data);   // the terms come with the slot, as on the unit
  return 0;
}
static int sim_flash_bad;              // pretend flash did not keep a calibration
static bool caldata_verify(int id) { return slot_used[id] && !sim_flash_bad; }
static void caldata_clear(int id) { slot_used[id] = false; }
static int caldata_save(int id) {
  slots[id] = (properties_t){cal_frequency0, cal_frequency1, frequency0, frequency1, cal_status, sweep_points, cal_sweep_points, current_props._reserved};
  memcpy(slots[id]._cal_data, cal_data, sizeof cal_data);
  slot_used[id] = true;
  return 0;
}
static int sim_vbat = 3950;           // mV; -1: no battery reading, as on the V2_2 (dt_host.h)
static int adc_vbat_read(void) { return sim_vbat; }
static int config_save(void) { config_saves++; return 0; }
static void lcd_set_rotation(uint8_t r) { rotation = r; }
static void lcd_set_flip(bool f) { rotation = f ? 2 : 0; }
static void lcd_setBrightness(int b) { brightness_set = b; }
static void ui_mode_normal(void) { ui_mode = UI_NORMAL; }
static int sim_finger_down(void);
static int touch_cal_finger_down;   // times the routine was entered with a finger still on the screen
void dt_ui_landscape(bool on);
static int touch_cal_rotation;      // the screen rotation while the routine ran
// as ui.c: the routine turns the screen to landscape itself, and back
static void ui_touch_cal_exec(void) {
  dt_ui_landscape(true);
  touch_cal_runs++; if (sim_finger_down()) touch_cal_finger_down++;
  touch_cal_rotation = rotation;
  dt_ui_landscape(false);
}
#ifdef DT_V2_28
static int dt_touch_needs_cal(void) { return 0; }   // the port's first-start test: the simulated touch is calibrated
#endif
static void *plot_scratch_memory(uint32_t *size) { *size = sizeof scratch; return scratch; }
static void lcd_bulk(int x, int y, int w, int h) {
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) {
      uint16_t v = spi_buffer[r * w + c]; v = (uint16_t)((v >> 8) | (v << 8));
      fb[y + r][x + c][0] = ((v >> 11) & 31) * 255 / 31; fb[y + r][x + c][1] = ((v >> 5) & 63) * 255 / 63; fb[y + r][x + c][2] = (v & 31) * 255 / 31;
    }
}

//------------------------------------------------------------------------------
// Simulated world: an antenna (sum of series-RLC resonances) and the cal parts
//------------------------------------------------------------------------------
enum { PART_ANTENNA, PART_OPEN, PART_SHORT, PART_LOAD, PART_NOTHING, PART_CABLE,
       // between PORT 1 and PORT 2:
       PART_THRU, PART_BPF, PART_LPF, PART_HPF, PART_NOTCH, PART_CHOKE, PART_FLAT,
       PART_NOISE,                                   // nothing joined, as a real H4 reads it: under -60 dB, at any phase
       // a choke jig's leads (jig_l) joined, apart (jig_c across the gap), and the choke in it
       PART_JIG, PART_JIG_APART, PART_CHOKE_JIG };
// Cable on PORT 1: length, velocity factor, far end (+1 open, -1 short, 0.1 an antenna), loss k*sqrt(MHz) dB per 10 m
static double cab_len = 10, cab_vf = 0.78, cab_end = 1, cab_k = 0.05, cab_z0 = 50; static int cab_disp;
static int attached = PART_ANTENNA;
static struct { double fr, rr, q; } res[4] = {{14.05e6, 60, 12}}; static int n_res = 1;

static double complex antenna_gamma(double f) {
  // Parallel combination of series resonances (a fan dipole / multiband vertical)
  double complex y = 0;
  for (int k = 0; k < n_res; k++) y += 1.0 / (res[k].rr + I * res[k].rr * res[k].q * (f / res[k].fr - res[k].fr / f));
  double complex z = 1.0 / y;
  return (z - 50) / (z + 50);
}
// Two-port parts. bpf: a 3-pole band-pass (40m by default); lpf: 7 poles; hpf: 5 poles; notch: a trap
// 45 dB deep; choke: a parallel R, L, C in series between the ports (what a common-mode choke
// looks like when its shield joins the two center pins); flat: an attenuator or an amplifier.
static double bpf_fc = 7.15e6, bpf_bw = 0.56e6, bpf_il = 0.6, lpf_fc = 32e6, hpf_fc = 1.8e6, notch_fc = 14.2e6;
static double choke_f0 = 14e6, choke_r = 6000, choke_q = 1.2, flat_db = -10, thru_delay = 0.8e-9;
static double jig_l = 0.15e-6, jig_c = 0.4e-12;
static double complex jig_z(int part, double f) {     // the series impedance between the ports
  double w = 2 * M_PI * f;
  double complex zl = I * w * jig_l, zc = 1.0 / (I * w * jig_c);
  double complex z = choke_r / (1 + I * choke_q * (f / choke_f0 - choke_f0 / f));
  return part == PART_JIG ? zl : part == PART_JIG_APART ? zl + zc : zl + 1.0 / (1.0 / z + 1.0 / zc);
}
static double complex part_s21(int part, double f) {
  if (part >= PART_JIG) return 100.0 / (100.0 + jig_z(part, f));
  double floor = pow(10, -80 / 20.0), m;
  switch (part) {
    case PART_THRU:  return cexp(-I * 2 * M_PI * f * thru_delay);
    case PART_BPF: { double x = (f / bpf_fc - bpf_fc / f) * bpf_fc / bpf_bw; m = pow(10, -bpf_il / 20) / sqrt(1 + pow(x, 6)); break; }
    case PART_LPF:   m = pow(10, -0.2 / 20) / sqrt(1 + pow(f / lpf_fc, 14)); break;
    case PART_HPF:   m = pow(10, -0.2 / 20) / sqrt(1 + pow(hpf_fc / f, 10)); break;
    case PART_NOTCH: { double x = (f / notch_fc - notch_fc / f) * 12; m = fabs(x) / sqrt(1 + x * x); if (m < 0.0056) m = 0.0056; break; }
    case PART_CHOKE: { double complex z = choke_r / (1 + I * choke_q * (f / choke_f0 - choke_f0 / f)); return 100.0 / (100.0 + z); }
    case PART_FLAT:  m = pow(10, flat_db / 20); break;
    case PART_NOISE: return floor * cexp(I * f / 1e5);
    default: return floor;                           // a one-port part, or nothing: only what leaks across
  }
  if (m < floor) m = floor;
  return m * cexp(-I * 2 * M_PI * f * 2e-9);
}
static double complex part_gamma(int part, double f) {
  if (part >= PART_JIG) { double complex z = jig_z(part, f); return z / (100.0 + z); }
  if (part >= PART_THRU) { double m = cabs(part_s21(part, f)); return m >= 1 ? 0 : sqrt(1 - m * m) * cexp(-I * 2 * M_PI * f * 1e-9); }
  switch (part) {
    case PART_OPEN: case PART_NOTHING: return 1;
    case PART_SHORT: return -1;
    case PART_LOAD: return 0;
    case PART_CABLE: {
      double loss_db = cab_k * sqrt(f / 1e6) * cab_len / 10;          // one way
      // Real coax: skin-effect loss comes with an equal extra phase lag (alpha = beta_extra, in nepers)
      double extra = cab_disp * 2 * loss_db / 8.686;
      if (cab_z0 != 50 && (cab_end == 1 || cab_end == -1)) {
        double complex gl = loss_db / 8.686 + I * (2 * M_PI * f * cab_len / (cab_vf * 299792458.0) + extra / 2);
        double complex t = ctanh(gl), zin = cab_end > 0 ? cab_z0 / t : cab_z0 * t;
        return (zin - 50) / (zin + 50);
      }
      return cab_end * pow(10, -2 * loss_db / 20) * cexp(-I * (4 * M_PI * f * cab_len / (cab_vf * 299792458.0) + extra));
    }
  }
  return antenna_gamma(f);
}
// Raw (uncalibrated) reading: 0.93 gain and the internal path delay rotate the phase
// weak_uhf: like a real H4 above 900 MHz, where the generator runs on harmonics and the raw signal is far weaker
// weak_all: a unit whose raw signal is small on every band (an OPEN reads about 0.09)
static int weak_uhf, weak_all;
// real_h4: raw readings recorded from a real NanoVNA-H4 (hardware 4.3_MS, DT-1.12) over USB, at the
// OPEN, SHORT and LOAD steps of the three calibration ranges. Between the listed points: straight lines.
// load_scale makes the LOAD read that much larger, for a unit with a worse bridge than the one measured.
static int real_h4; static double load_scale = 1.0;
static const double h4_raw[][7] = {   // Hz, open re im, short re im, load re im
  {1.5e6, 0.6606, -0.0001, -0.8798, -0.0051, 0.0088, -0.0012},
  {31e6, 0.6589, -0.0609, -0.8747, 0.0874, 0.0087, -0.0052},
  {45e6, 0.6564, -0.0884, -0.8697, 0.1262, 0.0146, -0.0083},
  {152.5e6, 0.5961, -0.2726, -0.7656, 0.3772, 0.0070, -0.0268},
  {260e6, 0.4918, -0.4483, -0.5944, 0.5897, -0.0086, -0.0416},
  {367.5e6, 0.3243, -0.5658, -0.3425, 0.6930, -0.0288, -0.0480},
  {475e6, 0.1641, -0.6363, -0.1328, 0.7086, -0.0507, -0.0490},
  {800e6, -0.3129, -0.5914, 0.2461, 0.4881, -0.1092, -0.0102},
  {850e6, -0.3685, -0.5612, 0.2674, 0.4497, -0.1161, -0.0032},
  {900e6, -0.4159, -0.5338, 0.2809, 0.4175, -0.1223, 0.0032},
  {901e6, -0.4454, -0.4631, 0.2982, 0.3621, -0.1181, 0.0128},
  {950e6, -0.4763, -0.4105, 0.3013, 0.3210, -0.1199, 0.0214},
  {1000e6, -0.4975, -0.3659, 0.3004, 0.2858, -0.1206, 0.0286},
};
static double complex h4_reading(int col, double f) {
  int n = (int)(sizeof h4_raw / sizeof h4_raw[0]), k = 0;
  while (k < n - 2 && f > h4_raw[k + 1][0]) k++;
  double t = (f - h4_raw[k][0]) / (h4_raw[k + 1][0] - h4_raw[k][0]);
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  return (h4_raw[k][col] + t * (h4_raw[k + 1][col] - h4_raw[k][col])) + I * (h4_raw[k][col + 1] + t * (h4_raw[k + 1][col + 1] - h4_raw[k][col + 1]));
}
static double complex raw_reading(int part, double f) {
  if (real_h4 && part == PART_OPEN) return h4_reading(1, f);
  if (real_h4 && part == PART_SHORT) return h4_reading(3, f);
  if (real_h4 && part == PART_LOAD) return load_scale * h4_reading(5, f);
  double gain = weak_all ? 0.09 : weak_uhf && f > 900e6 ? 0.15 : 0.93;
  return gain * part_gamma(part, f) * cexp(-I * 2 * M_PI * f * 1.2e-9) + 0.02;
}

// PORT 2, raw: the receiver's own gain and delay. port2_dead: the cable is not on PORT 2.
static int port2_dead;
static double complex raw_s21(int part, double f) {
  return (port2_dead ? 3e-4 : 0.8) * part_s21(part, f) * cexp(-I * 2 * M_PI * f * 1.5e-9);
}
// The transmission term of the calibration in use at f (1 without the THRU step), on the line between its points
static double complex et_at(double f) {
  if (!(cal_status & CALSTAT_ET) || cal_sweep_points < 2 || cal_frequency1 <= cal_frequency0) return 1;
  double pos = (f - cal_frequency0) * (cal_sweep_points - 1) / (double)(cal_frequency1 - cal_frequency0);
  if (pos < 0) pos = 0;
  if (pos > cal_sweep_points - 1) pos = cal_sweep_points - 1;
  int i = (int)pos; if (i > cal_sweep_points - 2) i = cal_sweep_points - 2;
  double t = pos - i;
  return (cal_data[CAL_THRU][i][0] + t * (cal_data[CAL_THRU][i + 1][0] - cal_data[CAL_THRU][i][0])) +
         I * (cal_data[CAL_THRU][i][1] + t * (cal_data[CAL_THRU][i + 1][1] - cal_data[CAL_THRU][i][1]));
}

static int glitch;
// Nothing connected, through an imperfect calibration: |G| nothing_g, and stray_g on every stray_k-th point
static double nothing_g = 1, stray_g = 1; static int stray_k;
static void sim_sweep(void) {
  for (int i = 0; i < sweep_points; i++) {
    double f = getFrequency(i);
    double complex g = (cal_status & CALSTAT_APPLY) ? part_gamma(attached, f) : raw_reading(attached, f);
    if (glitch && sweep_points > 50 && (i == 23 || i == 117)) g = -g;   // one-point spikes, as at a generator mode change
    if (attached == PART_NOTHING) g *= stray_k && i % stray_k == stray_k - 1 ? stray_g : nothing_g;
    measured[0][i][0] = creal(g); measured[0][i][1] = cimag(g);
    double complex t = raw_s21(attached, f);         // PORT 2: every sweep measures it
    if (cal_status & CALSTAT_APPLY) t *= et_at(f);
    measured[1][i][0] = creal(t); measured[1][i][1] = cimag(t);
  }
}
static void cal_collect(int type) {
  if (cal_frequency0 != frequency0 || cal_frequency1 != frequency1 || cal_sweep_points != sweep_points) {
    cal_status = 0; cal_frequency0 = frequency0; cal_frequency1 = frequency1; cal_sweep_points = sweep_points;
  }
  // as main.c: a new reading takes back the terms made from the old one, and the calibration is off until cal_done()
  static const uint16_t set[5] = {CALSTAT_LOAD, CALSTAT_OPEN, CALSTAT_SHORT, CALSTAT_THRU, CALSTAT_ISOLN};
  static const uint16_t clr[5] = {0, CALSTAT_ES | CALSTAT_ER, CALSTAT_ES | CALSTAT_ER, CALSTAT_ET, 0};
  cal_status &= (uint16_t)~(clr[type] | CALSTAT_APPLY); cal_status |= set[type];
  for (int i = 0; i < sweep_points; i++) {
    double complex g = type == CAL_THRU ? raw_s21(attached, getFrequency(i)) : raw_reading(attached, getFrequency(i));
    cal_data[type][i][0] = creal(g); cal_data[type][i][1] = cimag(g);
  }
  sim_now += 800;
}
static void cal_done(void) {
  if ((cal_status & CALSTAT_OPEN) && (cal_status & CALSTAT_SHORT)) { cal_status &= (uint16_t)~(CALSTAT_OPEN | CALSTAT_SHORT); cal_status |= CALSTAT_ES | CALSTAT_ER; }
  if (cal_status & CALSTAT_THRU) {                   // Et = 1 / (the THRU reading), as eterm_calc_et()
    for (int i = 0; i < sweep_points; i++) {
      double complex e = 1.0 / (cal_data[CAL_THRU][i][0] + I * cal_data[CAL_THRU][i][1]);
      cal_data[CAL_THRU][i][0] = creal(e); cal_data[CAL_THRU][i][1] = cimag(e);
    }
    cal_status &= (uint16_t)~CALSTAT_THRU; cal_status |= CALSTAT_ET;
  }
  if (!(cal_status & CALSTAT_ET)) for (int i = 0; i < SWEEP_POINTS_MAX; i++) { cal_data[CAL_THRU][i][0] = 1; cal_data[CAL_THRU][i][1] = 0; }
  cal_status |= CALSTAT_APPLY;
}
static void dt_sweep_now(freq_t lo, freq_t hi, uint16_t points) {
  set_sweep_points(points); set_sweep_frequency(ST_START, lo); set_sweep_frequency(ST_STOP, hi); sim_sweep();
}

// Scripted input
static uint16_t q_btn, q_release; static int q_touch_x = -1, q_touch_y = -1, q_touch_phase;
// Jog held: get_buttons reports the direction until sim_now passes hold_until
static systime_t hold_until; static int hold_mask;
static int get_buttons(void) { return sim_now < hold_until ? hold_mask : 0; }
static systime_t last_button_down_ticks;
static uint16_t btn_check(void) { uint16_t v = q_btn; q_btn = 0; return v; }
static uint16_t btn_wait_release(void) { return q_release; }
// A tap as the firmware sees it: PRESSED once, DOWN while the finger rests, RELEASED once, then NONE
static int q_touch_hold;
static int sim_finger_down(void) { return q_touch_phase == 2; }
static int sim_console_waiting;                     // a console command is queued for the sweep thread
static bool dt_console_waiting(void) { return sim_console_waiting != 0; }
static int sim_touch_stuck;                          // a touch sent over USB: it stays down until `release`
static int touch_check(void) {
  if (q_touch_phase == 1) { q_touch_phase = 2; q_touch_hold = 3; return EVT_TOUCH_PRESSED; }
  if (q_touch_phase == 2) { if (sim_touch_stuck || q_touch_hold-- > 0) return EVT_TOUCH_DOWN; q_touch_phase = 0; return EVT_TOUCH_RELEASED; }
  return EVT_TOUCH_NONE;
}
static void touch_position(int *x, int *y) { *x = q_touch_x; *y = q_touch_y; }

// Saved-results flash page: starts full of leftovers from an old calibration slot
#define DT_RESULTS_SIZE 0x800
static uint16_t fake_flash[DT_RESULTS_SIZE / 2];
static int flash_writes;
static void sim_flash_write(const void *buf) { memcpy(fake_flash, buf, DT_RESULTS_SIZE); flash_writes++; }
#define DT_SAVED_AREA ((const dt_saved_t *)fake_flash)
#define DT_SAVED_WRITE(buf) sim_flash_write(buf)
#define main dt_unused_main
// Real firmware sources
#include "../../vna_modules/dt_analyzer.c"
#include "../../vna_modules/dt_ui.c"
#if defined(DT_STARTERS) && !DT_STARTERS
#define dt_install_starters dt_sd_restore_starters
#endif
#undef main
#ifdef SD_ASSETS
int dt_sd_refresh_buffer_pixels(void) {
  return (sizeof spi_buffer - sizeof(FATFS) - sizeof(FIL)) / sizeof spi_buffer[0];
}
bool dt_sd_refresh_should_flush(int y, int h, const uint16_t *pixels) {
  (void)y; (void)h; (void)pixels;
  return true;
}
void dt_sd_refresh_complete(void) {}
void dt_sd_refresh_invalidate(void) {}
#endif

//------------------------------------------------------------------------------
// Test driver
//------------------------------------------------------------------------------
static int fails, shot_n;
#if defined(SD_ASSETS) && defined(DT_H4_PCLINK)
#define DT_SIM_SETTINGS_COUNT 15
#elif defined(DT_H4_PCLINK)
#define DT_SIM_SETTINGS_COUNT 14
#elif defined(DT_DEEPVNA)
#define DT_SIM_SETTINGS_COUNT 14
#elif defined(SD_ASSETS) || defined(DTAPI)
#define DT_SIM_SETTINGS_COUNT 13
#else
#define DT_SIM_SETTINGS_COUNT 12
#endif
static const char *view_name[] = {"MENU", "CHECK", "MULTI", "GROUPS", "BANDS", "CAL_SETUP", "CAL_STEP", "CAL_DONE", "SETTINGS", "ABOUT", "SAVED", "TUNE", "KEYPAD", "CHART", "CABLE", "HELP", "CABLE_TBL", "COAXT", "ADV", "CUSTOM", "FILTER", "CHOKE", "PC", "BUSY"
#ifdef SD_ASSETS
                                 , "SD", "SD_ACTION", "SD_INPUT", "SD_VIEW"
#endif
};

// Every soft-key label must be drawable in the key font (dt_screens.c soft_keys: dt_font_bodyb).
// The fonts are subsets (tools/dtfont.py), and a character outside the subset has an empty glyph,
// so it vanishes without a trace: "DELETE?" drew exactly as "DELETE".
#include "dt_fonts.h"
static void check_key_labels(void) {
  static const char *reported[16]; static int n_reported;
  for (int i = 0; i < 5 && M.keys[i]; i++) {
    const char *s = M.keys[i];
    if (s[0] == DT_KEY_DOWN[0] || s[0] == DT_KEY_UP[0]) continue;      // drawn as triangles
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
      if (*c >= dt_font_bodyb.first && *c <= dt_font_bodyb.last && dt_font_bodyb.g[*c - dt_font_bodyb.first].adv) continue;
      int seen = 0;
      for (int j = 0; j < n_reported; j++) if (reported[j] == s) seen = 1;
      if (!seen && n_reported < 16) {
        reported[n_reported++] = s;
        printf("  FAIL key \"%s\": the key font has no '%c', so it is not drawn\n", s, *c); fails++;
      }
      break;
    }
  }
}
static void loop_once(void) {           // one pass of the firmware's main loop
  sim_sweep();
  dt_sweep_fresh = true;                 // main.c: the sweep completed
  if (!dt_ui_draw(REDRAW_PLOT)) {}
  check_key_labels();
  sim_now += 300;
}
static void shot(const char *name) {
  char path[256];
  snprintf(path, sizeof path, "out/%02d_%s.ppm", ++shot_n, name);   // screenshots go to ./out
  FILE *f = fopen(path, "wb"); fprintf(f, "P6 %d %d 255\n", SIM_DW, SIM_DH); fwrite(fb, 1, sizeof fb, f); fclose(f);
  { char gn[64]; snprintf(gn, sizeof gn, "%02d_%s", shot_n, name); golden_add(gn, fb, sizeof fb); }
}
// A fingerprint of the screen from column x0 to the right edge, rows y0 to y1, to tell whether
// two renderings show the same there
static uint32_t area_hash(int x0, int y0, int y1) {
  uint32_t h = 2166136261u;
  for (int y = y0; y < y1; y++)
    for (int x = x0; x < SIM_DW; x++)
      for (int c = 0; c < 3; c++) h = (h ^ fb[y][x][c]) * 16777619u;
  return h;
}
// Pixels in screen rows y0 to y1 that are green: the "good" color (GOOD, a check mark, done)
static int green_px(int y0, int y1) {
  int n = 0;
  for (int y = y0; y < y1; y++)
    for (int x = 0; x < SIM_DW; x++)
      if (fb[y][x][1] > fb[y][x][0] + 60 && fb[y][x][1] > fb[y][x][2] + 60) n++;
  return n;
}
static void expect(const char *what, int ok) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
#ifdef DTAPI
static int wifi_layout_screenshots;
static int status_pixel_is(int x, int y, dt_color_t color) {
  if (x < 0 || x >= DT_W || y < 0 || y >= DT_H) return 0;
  int px = DT_PX(x), py = DT_PX(y);
  int r = ((color >> 11) & 31) * 255 / 31;
  int g = ((color >> 5) & 63) * 255 / 63;
  int b = (color & 31) * 255 / 31;
  return fb[py][px][0] == r && fb[py][px][1] == g && fb[py][px][2] == b;
}
static int status_color_bounds(dt_color_t color, int x0, int x1, int *left, int *right) {
  int r = ((color >> 11) & 31) * 255 / 31;
  int g = ((color >> 5) & 63) * 255 / 63;
  int b = (color & 31) * 255 / 31;
  int count = 0;
  *left = SIM_DW; *right = 0;
  if (x0 < 0) x0 = 0;
  if (x1 > DT_W) x1 = DT_W;
  for (int y = DT_PX(1); y < DT_PX(DT_STATUS_H - 1); y++)
    for (int x = DT_PX(x0); x < DT_PX(x1); x++)
      if (fb[y][x][0] == r && fb[y][x][1] == g && fb[y][x][2] == b) {
        if (x < *left) *left = x;
        if (x + 1 > *right) *right = x + 1;
        count++;
      }
  return count;
}
static void wifi_layout_test(void) {
  dt_go(V_MULTI, 0); dt_build_model();
  M.title = "MULTI-BAND SCAN"; M.help = 1; M.band = "20m"; M.cal = 1;
  M.battery = -1; M.z75 = 0; M.theme = 0;
  M.wifi_state = DT_WIFI_CONNECTED;
  int wifi_right = DT_W - dt_text_width(&dt_font_small, M.band) - 12 -
                   dt_text_width(&dt_font_small, "CAL OK") - 12;
  int wifi_left = wifi_right - 26;
#if DT_SMALL
  int title_end = dt_title_end(&M);
#else
  int title_end = 26 + dt_text_width(&dt_font_small, M.title) + 14 + 17;
#endif
  expect("Wi-Fi cell is reserved after the right-hand status fields", wifi_left < wifi_right);
  expect("title and help marker end before the Wi-Fi cell", title_end <= wifi_left);
  const dt_color_t wifi_red = DT_RGB(240, 48, 48);
  const dt_color_t wifi_blue = DT_RGB(48, 128, 240);
  const dt_color_t wifi_green = DT_RGB(48, 192, 80);
  const dt_color_t border = dt_themes[M.theme].border;
  int signal[3], signal_left, signal_right;
  const uint8_t rssi[] = {0, 40, 100};
  for (int i = 0; i < 3; i++) {
    M.wifi_rssi = rssi[i];
    dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
    if (wifi_layout_screenshots) shot(i == 0 ? "wifi_connected_rssi0" : i == 1 ? "wifi_connected_rssi40" : "wifi_connected_rssi100");
    signal[i] = status_color_bounds(wifi_green, wifi_left, wifi_right, &signal_left, &signal_right);
    expect("connected Wi-Fi RSSI renders without display-list overflow", !dt_gfx_overflow());
  }
  expect("connected Wi-Fi signal strength grows with RSSI", signal[0] > 0 && signal[1] > signal[0] && signal[2] > signal[1]);
  expect("Wi-Fi icon keeps 6-pixel cell padding on both sides",
         signal_left == DT_PX(wifi_left + 6) && signal_right == DT_PX(wifi_left + 20));
  expect("Wi-Fi cell separator aligns with the band cell boundary",
         status_pixel_is(wifi_left, 3, border) && status_pixel_is(wifi_right, 3, border));
  M.wifi_state = DT_WIFI_DISCONNECTED; M.wifi_rssi = 0;
  dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
  if (wifi_layout_screenshots) shot("wifi_disconnected");
  int red_left, red_right;
  int red_pixels = status_color_bounds(wifi_red, wifi_left, wifi_right, &red_left, &red_right);
  expect("disconnected Wi-Fi keeps its red crossed indicator", red_pixels > 6 && red_left >= DT_PX(wifi_left + 6) && red_right <= DT_PX(wifi_right - 6));
  expect("disconnected Wi-Fi renders without display-list overflow", !dt_gfx_overflow());
  M.wifi_state = DT_WIFI_AP; M.wifi_rssi = 0;
  dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
  if (wifi_layout_screenshots) shot("wifi_ap");
  int blue_left, blue_right;
  int blue_pixels = status_color_bounds(wifi_blue, wifi_left, wifi_right, &blue_left, &blue_right);
  expect("AP mode shows full blue signal independently of RSSI", blue_pixels > 0 && blue_left == DT_PX(wifi_left + 6) && blue_right == DT_PX(wifi_left + 20));
  expect("AP Wi-Fi renders without display-list overflow", !dt_gfx_overflow());
  M.title = "WIFI"; M.help = 0; M.wifi_state = DT_WIFI_HIDDEN;
  dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
  if (wifi_layout_screenshots) shot("wifi_hidden");
  int hidden_left, hidden_right;
  expect("hidden Wi-Fi draws no icon or cell separator",
         !status_color_bounds(wifi_red, wifi_left, wifi_right, &hidden_left, &hidden_right) &&
         !status_color_bounds(wifi_blue, wifi_left, wifi_right, &hidden_left, &hidden_right) &&
         !status_color_bounds(wifi_green, wifi_left, wifi_right, &hidden_left, &hidden_right) &&
         !status_pixel_is(wifi_left, 3, border));
  expect("hidden Wi-Fi renders without display-list overflow", !dt_gfx_overflow());
#if DT_SMALL
  M.title = "ANTENNA CHECK"; M.help = 1; M.band = "ADS-B 1090"; M.cal = 2;
  M.wifi_state = DT_WIFI_CONNECTED; M.wifi_rssi = 100;
  wifi_right = DT_W - dt_text_width(&dt_font_small, M.band) - 12 -
               dt_text_width(&dt_font_small, "STARTER") - 12;
  wifi_left = wifi_right - 26;
  title_end = dt_title_end(&M);
  dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
  if (wifi_layout_screenshots) shot("wifi_narrow_long_title");
  expect("narrow-screen title shortens before Wi-Fi and long band cells", title_end <= wifi_left);
  expect("narrow-screen Wi-Fi remains visible without overflow",
         status_color_bounds(wifi_green, wifi_left, wifi_right, &signal_left, &signal_right) > 0 &&
         !dt_gfx_overflow());
  M.battery = 100; M.z75 = 1;
  wifi_right -= dt_text_width(&dt_font_small, "100%") + 12;
  wifi_right -= dt_text_width(&dt_font_small, "75 " OHM) + 12;
  wifi_left = wifi_right - 26;
  title_end = dt_title_end(&M);
  dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
  if (wifi_layout_screenshots) shot("wifi_narrow_crowded");
  int crowded_red_left, crowded_red_right, crowded_blue_left, crowded_blue_right;
  expect("crowded narrow bar identifies when Wi-Fi cannot fit beside the title",
         wifi_left < title_end);
  expect("crowded narrow bar suppresses Wi-Fi instead of overlapping the title",
         !status_color_bounds(wifi_red, wifi_left, wifi_right, &crowded_red_left, &crowded_red_right) &&
         !status_color_bounds(wifi_blue, wifi_left, wifi_right, &crowded_blue_left, &crowded_blue_right) &&
         !status_color_bounds(wifi_green, wifi_left, wifi_right, &signal_left, &signal_right) &&
         !dt_gfx_overflow());
#endif
}
#endif
static void expect_view(int v, int sel) {
  char b[96]; snprintf(b, sizeof b, "view %s sel %d (got %s sel %d)", view_name[v], sel, view_name[U.view], U.sel);
  expect(b, U.active && U.view == v && (sel < 0 || U.sel == sel));
}
static int list_has_labels(int n) {
  if (M.n_items != n) return 0;
  for (int i = 0; i < n; i++) if (!M.items[i].label || !*M.items[i].label) return 0;
  return 1;
}
// The THRU step (DT-2.0, H4) follows LOAD. The sections written before it stop at LOAD, as a
// PORT 1 user does: for them the harness presses SKIP. The PORT 2 sections switch this off.
static int thru_auto_skip = 1;
static void keyl(const char *label);
static void skip_thru(void) {
#ifdef DT_S21
  if (thru_auto_skip && U.active && U.view == V_CAL_STEP && U.cal_step == 3 && !U.cal_busy) { thru_auto_skip = 0; keyl("SKIP"); thru_auto_skip = 1; }
#endif
}
static void act(void) { operation_requested |= OP_LEVER; dt_ui_input(); skip_thru(); loop_once(); }
static void push(void)      { q_btn = EVT_BUTTON_SINGLE_CLICK; q_release = EVT_BUTTON_SINGLE_CLICK; act(); }
static void long_push(void) { q_btn = EVT_BUTTON_SINGLE_CLICK; q_release = EVT_BUTTON_DOWN_LONG; act(); }
static void jog(int d)      { q_btn = d > 0 ? EVT_UP : EVT_DOWN; act(); }
static void jog_hold(int d, int ms) { hold_mask = d > 0 ? BUTTON_UP : BUTTON_DOWN; hold_until = sim_now + ms; jog(d); hold_until = 0; }   // d > 0: down the screen (wheel signal is swapped in portrait)
static void tap(int x, int y) {   // portrait coordinates -> landscape touch (default orientation)
  q_touch_x = y; q_touch_y = LCD_HEIGHT - 1 - x; q_touch_phase = 1;
  operation_requested |= OP_TOUCH; dt_ui_input(); skip_thru(); loop_once();
}
// Press the soft key with this label (by name, so a test still presses the same key when the layout changes)
static void keyl(const char *label) {
  dt_build_model();
  int k = -1, x = -1;
  for (int i = 0; i < 5 && M.keys[i]; i++) if (!strcmp(M.keys[i], label)) k = i;
  for (int px = 0; k >= 0 && px < 320; px++) if (dt_key_at(&M, px) == k) { x = px + 10; break; }
  if (x < 0) { printf("  FAIL no key \"%s\" on view %s\n", label, view_name[U.view]); fails++; return; }
  tap(x, DT_KEYS_Y + 16);
}
static void row(int i, int row_h) { tap(160, DT_STATUS_H + i * row_h + row_h / 2); }
static int list_row_h(void) {    // as build_list() lays a settings-style list out
  dt_build_model();
  return M.n_items * DT_LIST_ROW_H > DT_KEYS_Y - DT_STATUS_H ? (DT_KEYS_Y - DT_STATUS_H) / M.n_items : DT_LIST_ROW_H;
}

// Every help page: all of its text on the page, no paragraph cut for length
static void help_pages(void) {
  static const int hv[] = {V_MENU, V_CHECK, V_MULTI, V_COAXT, V_TUNE, V_CABLE, V_CHART, V_SAVED, V_SETTINGS, V_ADV};
  for (unsigned i = 0; i < sizeof hv / sizeof hv[0]; i++) {
    U.help_from = hv[i]; U.view = V_HELP; U.sel = 0; dt_render();
    char n[48]; snprintf(n, sizeof n, "help_%d", hv[i]); shot(n);
#ifdef DT_V2_28
    // 2.8": the text comes in pages; every page whole, none run under the keys
    int ok = !dt_gfx_overflow() && !dt_help_clipped, pages = dt_help_pages(dt_help_text(hv[i]));
    for (int p = 1; p < pages; p++) {
      U.sel = p; dt_render();
      snprintf(n, sizeof n, "help_%d_p%d", hv[i], p + 1); shot(n);
      ok &= !dt_gfx_overflow() && !dt_help_clipped;
    }
    U.sel = 0;
    snprintf(n, sizeof n, "help page for %s: all of it shows, in %d page(s)", view_name[hv[i]], pages);
    expect(n, ok && pages <= 3);
#else
    snprintf(n, sizeof n, "help page for %s: all of it shows", view_name[hv[i]]);
    expect(n, !dt_gfx_overflow() && !dt_help_clipped);
#endif
  }
#ifdef DT_V2_28
  // Turning the pages: MORE goes on and round to the first, the jog goes both ways and stops at the ends
  dt_go(V_CHECK, 0); U.help_from = V_CHECK; U.help_sel = 0; dt_go(V_HELP, 0);
  int pages = dt_help_pages(dt_help_text(V_CHECK));
  char t1[16], t2[16]; snprintf(t1, sizeof t1, "HELP 1/%d", pages); snprintf(t2, sizeof t2, "HELP 2/%d", pages);
  dt_build_model();
  expect("help in pages: MORE key and the page in the title", pages > 1 && M.keys[1] && !strcmp(M.keys[1], "MORE") && !strcmp(M.title, t1));
  keyl("MORE"); dt_build_model();
  expect("MORE turns to page 2", U.view == V_HELP && U.sel == 1 && !strcmp(M.title, t2));
  for (int p = 1; p < pages; p++) keyl("MORE");
  expect("MORE on the last page goes back to the first", U.view == V_HELP && U.sel == 0);
  jog(1); expect("jog turns to the next page", U.sel == 1);
  for (int p = 0; p < pages; p++) jog(1);
  expect("and stops at the last", U.sel == pages - 1);
  jog(-1); expect("jog back", U.sel == pages - 2);
  push(); expect("push leaves the help where it was opened", U.view == V_CHECK);
  U.help_from = V_MENU; dt_go(V_HELP, 0); dt_build_model();
  expect("a one-page help has no MORE and a plain title", dt_help_pages(dt_help_text(V_MENU)) == 1 && !M.keys[1] && !strcmp(M.title, "HELP"));
  keyl("BACK");
#endif
}

#ifdef DT_V2
//------------------------------------------------------------------------------
// NanoVNA V2_2 port (build with -DDT_V2): what differs from the H4
//------------------------------------------------------------------------------
static int dt_sim_v2(void) {
  printf("V2. NanoVNA V2_2 build\n");
  dt_ui_start(); loop_once();
  expect("no starter calibrations: every slot empty", !slot_used[0] && !slot_used[1] && !slot_used[2] && !slot_used[3] && !slot_used[4]);
  expect_view(V_MENU, M_CAL);
  dt_build_model();
  expect("main menu has nine named entries", M.screen == DT_SCR_MENU && list_has_labels(M_COUNT));
  dt_render(); shot("v2_menu");
  expect("main menu renders without display-list overflow", !dt_gfx_overflow());
  dt_build_model(); expect("Calibrate says START HERE", !strcmp(M.items[M_CAL].value, "START HERE"));
  expect("no spike repair (the V2 stores raw readings)", dt_cal_repair() == 0);

  dt_go(V_CAL_SETUP, 0); dt_build_model(); shot("v2_cal_setup");
#ifdef DT_CAL_EVERYTHING
  expect("four ranges, the fourth 1 GHz to 3 GHz, then 1 MHz to 1 GHz", M.n_items == 5 && !strcmp(M.items[3].label, "1 GHz to 3 GHz") && !strcmp(M.items[4].label, "1 MHz to 1 GHz (rough)"));
#else
  expect("four ranges, the fourth 1 to 3 GHz", M.n_items == 4 && !strcmp(M.items[3].label, "1 to 3 GHz"));
#endif
  dt_go(V_CAL_SETUP, 3); dt_select();
  expect("sweep set to 1-3 GHz, 201 points", frequency0 == 1000000000U && frequency1 == 3000000000U && sweep_points == 201);
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  expect_view(V_CAL_DONE, -1);
  expect("saved to slot 3", slot_used[3] && slots[3]._cal_frequency0 == 1000000000U);

  dt_select_band(5); dt_band = 5;
  dt_go(V_CAL_SETUP, 0); dt_build_model();
  expect("This band only is the fifth row", M.n_items == 5 && !strcmp(M.items[4].label, "This band only"));
  dt_go(V_CAL_SETUP, 4); dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  expect("band calibration saved to the last slot", slot_used[SAVEAREA_MAX - 1]);

  // ADS-B (from pull request #104): no range of its own here, the 1-3 GHz one covers 1090 and LoRa / 33cm covers 978
  expect("26 bands, ADS-B 978 and 1090 last", DT_BAND_COUNT == 26 && !strcmp(dt_bands[24].name, "ADS-B 978") && !strcmp(dt_bands[25].name, "ADS-B 1090"));
  attached = PART_ANTENNA; dt_select_band(25);
  expect("ADS-B 1090 uses the 1-3 GHz calibration, target 1090", dt_band == 25 && dt_band_cal_slot(25) == 3 && dt_target_freq == 1090000000U);
  expect("its sweep is 1070 to 1110 MHz", frequency0 == 1070000000U && frequency1 == 1110000000U);
  expect("ADS-B 978 is not covered by the 1-3 GHz range", dt_band_cal_slot(24) != 3);
  dt_select_band(24); expect("ADS-B 978: target 978, sweep 958 to 998 MHz", dt_target_freq == 978000000U && frequency0 == 958000000U && frequency1 == 998000000U);
  dt_go(V_CHECK, 0); dt_select_band(25); loop_once(); dt_build_model(); shot("v2_check_adsb_1090");
  expect("Antenna Check renders on the V2 screen", M.screen == DT_SCR_CHECK && !dt_gfx_overflow());
  dt_go(V_GROUPS, 3); push(); dt_build_model(); shot("v2_bands_services");

  dt_go(V_SETTINGS, 0); dt_build_model(); dt_render(); shot("v2_settings");
  int h4_only = 0;
  int missing_setting_labels = 0;
  for (int i = 0; i < M.n_items; i++) {
    const char *label = M.items[i].label;
    if (!M.items[i].label || !M.items[i].label[0]) missing_setting_labels++;
    else if (strstr(label, "SD") || !strcmp(label, "Brightness") || !strcmp(label, "Generator chip")) h4_only++;
  }
  expect("eight settings (ITU region added), none for H4-only hardware",
         M.screen == DT_SCR_LIST && M.n_items == 8 && h4_only == 0 &&
         !missing_setting_labels && list_has_labels(8) && !dt_gfx_overflow());
  expect("all V2 Settings rows have labels and fit the display", !missing_setting_labels && !dt_gfx_overflow());
#ifdef DT_V2_28
  expect("2.8\": the default rotation is upright: Normal", !(DT_CFG_FLAGS & DT_FLAG_ROT_ALT) && !strcmp(M.items[S_SCREEN].value, "Normal"));
  DT_CFG_FLAGS |= DT_FLAG_ROT_ALT; dt_build_model();
  expect("2.8\": the alternative rotation is Flipped", !strcmp(M.items[S_SCREEN].value, "Flipped"));
  DT_CFG_FLAGS &= ~DT_FLAG_ROT_ALT;               // back to the 2.8"'s own upright, which tap() assumes
#else
  DT_CFG_FLAGS |= DT_FLAG_ROT_ALT; dt_build_model();
  expect("the alternative rotation is the V2's upright: Normal", !strcmp(M.items[S_SCREEN].value, "Normal"));
#endif
  dt_go(V_ABOUT, 0); dt_build_model(); shot("v2_about");
  expect("About names the V2 port", strstr(M.version, "V2_2") != NULL);
#ifdef DT_V2_28
  expect("2.8\": About names the 2.8\" build", strstr(M.version, "2.8") != NULL);
  // States that only come up when something needs attention: nothing outside the panel or over the keys
  for (int w = 0; w <= 5; w++) {                  // 0: no warning; each warning at a step where it can come up
    static const int at_step[] = {1, 1, 2, 0, 2, 1};
    char n[48]; snprintf(n, sizeof n, w ? "v2_28_cal_warn%d" : "v2_28_cal_step", w);
    dt_go(V_CAL_STEP, 0); U.cal_step = at_step[w]; U.cal_done = (1 << U.cal_step) - 1; U.cal_warn = w;
    dt_render(); shot(n); expect(n, !dt_gfx_overflow());
  }
  U.cal_step = U.cal_done = U.cal_warn = 0;
  dt_go(V_CAL_DONE, 0); dt_render(); shot("v2_28_cal_done"); expect("2.8\": Calibrated", !dt_gfx_overflow());
  U.cal_save_bad = 1; dt_render(); shot("v2_28_cal_not_saved"); expect("2.8\": Not saved", !dt_gfx_overflow()); U.cal_save_bad = 0;
  dt_go(V_SETTINGS, S_DFU); U.dfu_armed = 1; dt_render(); shot("v2_28_press_again"); U.dfu_armed = 0;
  // A load far from 50 ohms: R and X as long as they get (dt_fmt_fixed caps them at 99999),
  // drawn straight from the model. The value must not run into its label
  static const struct { int view; const char *name; } hz[] = {{V_CHECK, "v2_28_check_high_z"}, {V_TUNE, "v2_28_tune_high_z"}, {V_CHART, "v2_28_chart_high_z_nocal"}};
  for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) {
    dt_go(hz[i].view, 0); dt_render();
    M.flags = (M.flags | DTM_VALID) & ~DTM_OPEN; M.swr = 99.9f; M.cal = 0; M.chart_n = M.chart_n < 2 ? 2 : M.chart_n;
    M.t_r = M.r = -155372.5f; M.t_x = M.x = -152263.0f;
    dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush);
    shot(hz[i].name); expect(hz[i].name, !dt_gfx_overflow());
  }
  // The help tap reaches a long title's "?", past the middle of the bar, and stops at the title's cell
  sim_vbat = -1;                                   // the V2_2 has no battery cell
  for (int b = 0; b < DT_BAND_COUNT; b++)          // a short band name: the whole title shows
    if (!strcmp(dt_bands[b].name, "10m")) { dt_go(V_CHECK, 0); dt_select_band(b); loop_once(); }
  dt_go(V_CHECK, 0); dt_build_model();
  int qx = dt_title_end(&M) - 12;                  // the middle of the "?" box
  expect("2.8\": the ? of ANTENNA CHECK is past the middle", qx > DT_W / 2);
  tap(qx, DT_STATUS_H / 2);
  expect("2.8\": tapping the ? of ANTENNA CHECK opens its help", U.view == V_HELP && U.help_from == V_CHECK);
  dt_go(V_CHECK, 0); tap(DT_W - 10, DT_STATUS_H / 2);
  expect("2.8\": a tap on the CAL cell still opens the menu, as on the 4\"", U.view == V_MENU);
  // Status bar: with every band name, calibration state and 75 ohm, a title and its "?" stay
  // clear of the cells on the right (the title loses words from its end when it has to)
  {
    static const char *const titles[] = {"ANTENNA CHECK", "COMPARE #65535", "TUNE", "SWR CHART", "SMITH CHART", "R + jX CHART"};
    static const char *const cals[] = {"NO CAL", "CAL OK", "STARTER"};
    int bad = 0, worst = DT_W;
    dt_go(V_CHECK, 0); dt_render();
    for (unsigned t = 0; t < sizeof titles / sizeof titles[0]; t++)
      for (int b = 0; b < DT_BAND_COUNT; b++)
        for (int c = 0; c < 3; c++)
          for (int z = 0; z < 2; z++) {
            M.title = titles[t]; M.help = 1; M.band = dt_bands[b].name; M.cal = c; M.z75 = z;
            int cells = (z ? dt_text_width(&dt_font_small, "75 " OHM) + 12 : 0)
                      + dt_text_width(&dt_font_small, cals[c]) + 12 + dt_text_width(&dt_font_small, M.band) + 12;
            int room = DT_W - cells - dt_title_end(&M);
            if (room < 0) bad++;
            if (room < worst) worst = room;
          }
    char n[128]; snprintf(n, sizeof n, "2.8\": status bar, every title, band and state: title clear of the cells (closest %d px)", worst);
    expect(n, !bad);
    M.title = "ANTENNA CHECK"; M.band = "ADS-B 1090"; M.cal = 1; M.z75 = 0;
    dt_screen_build(&M); dt_gfx_render(0, DT_H, spi_buffer, SPI_BUFFER_SIZE, dt_flush); shot("v2_28_status_long_band");
  }
  sim_vbat = 3950;
  // GHz and UHF bands: the marker's frequency beside the SWR
  for (int b = 0; b < DT_BAND_COUNT; b++)
    if (!strcmp(dt_bands[b].name, "ADS-B 1090") || !strcmp(dt_bands[b].name, "LoRa 433")) {
      char n[48]; snprintf(n, sizeof n, "v2_28_chart_%s", dt_bands[b].name);
      for (char *c = n; *c; c++) if (*c == ' ') *c = '_';
      dt_go(V_CHECK, 0); dt_select_band(b); loop_once();
      dt_go(V_CHART, 0); loop_once(); dt_render(); shot(n); expect(n, !dt_gfx_overflow());
    }
  dt_go(V_ABOUT, 0);
#endif
  help_pages();
#ifdef DTAPI
  wifi_layout_test();
#endif

  printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails != 0;
}
#endif

#ifdef DT_FV2
//------------------------------------------------------------------------------
// NanoVNA-F V2 port: build with -DDT_V2 -DDT_FV2 -DDT_SCALE2=3 and
// NANOVNA_F_V2/dt_fonts_x15.c in place of dt_fonts.c. Checks what differs from
// the H4, and draws every screen at 480 x 720 (the pictures in its manual).
//------------------------------------------------------------------------------
static void snap(const char *name) { dt_build_model(); dt_render(); expect(name, !dt_gfx_overflow()); shot(name); }
static void fv2_cal(int range) {
  dt_go(V_CAL_SETUP, range); dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
}
// callsign.txt: a small FAT drive in memory (made-up call sign)
#include "callsign.c"
static uint8_t cs_disk[64 * 512], cs_sec[512];
static void cs_disk_read(uint32_t n, uint8_t *b) { if (n < 64) memcpy(b, cs_disk + n * 512, 512); else memset(b, 0xFF, 512); }
static void cs_w16(uint8_t *p, int v) { p[0] = v; p[1] = v >> 8; }
// vol: the volume's first sector (0 = no partition table). Layout: 1 reserved, 2 x 2 FAT, 2 root, then 4-sector clusters
static uint8_t *cs_mkdisk(int vol, const char *name, const void *txt, int len) {
  memset(cs_disk, 0, sizeof cs_disk);
  uint8_t *v = cs_disk + vol * 512;
  if (vol) { cs_disk[0x1BE + 8] = vol; cs_disk[510] = 0x55; cs_disk[511] = 0xAA; }
  v[0] = 0xEB; cs_w16(v + 11, 512); v[13] = 4; cs_w16(v + 14, 1); v[16] = 2; cs_w16(v + 17, 32); cs_w16(v + 22, 2);
  v[510] = 0x55; v[511] = 0xAA;
  uint8_t *e = v + 5 * 512;
  memcpy(e, "DRIVE      ", 11); e[11] = 0x08;
  e += 32; memcpy(e, "CALLSIGNTXT", 11); e[0] = 0xE5;              // deleted
  e += 32; memcpy(e, "CALLSIGNTXT", 11); e[11] = 0x0F;             // long name
  e += 32; memcpy(e, "CALLSIGNTXT", 11); e[11] = 0x10;             // folder
  for (int i = 0; i < 14; i++) { e += 32; memcpy(e, "UPDATE  BIN", 11); }   // into the second sector
  e += 32; memcpy(e, name, 11); e[11] = 0x20; cs_w16(e + 26, 3); cs_w16(e + 28, len);
  if (len > 512) len = 512;
  memcpy(v + (7 + 4) * 512, txt, len);
  return v;
}
static int cs_is(const char *want) {
  strcpy(dt_owner, "old"); callsign_read(cs_disk_read, cs_sec);
  return !strcmp(dt_owner, want);
}
static void cs_file(const void *txt, int len) { cs_mkdisk(0, "CALLSIGNTXT", txt, len); }
static void cs_shot(const char *txt, const char *name) {
  cs_file(txt, strlen(txt)); callsign_read(cs_disk_read, cs_sec);
  dt_go(V_MENU, M_CHECK); snap(name);
}
static void fv2_callsign(void) {
  static const char ex[] = "N0CALL Alexander Example alex@example.com", fifty[] = "12345678901234567890123456789012345678901234567890!";
  printf("callsign.txt\n");
  cs_file(ex, strlen(ex)); expect("read from a plain drive", cs_is(ex));
  cs_mkdisk(8, "CALLSIGNTXT", ex, strlen(ex)); expect("read from a drive with a partition table", cs_is(ex));
  cs_mkdisk(0, "CALLSIG2TXT", ex, strlen(ex)); expect("another file is not shown", cs_is(""));
  cs_file(fifty, 50); { char w[51]; memcpy(w, fifty, 50); w[50] = 0; expect("50 characters are shown", cs_is(w)); }
  { char w52[53]; memcpy(w52, fifty, 50); w52[50] = '\r'; w52[51] = '\n'; w52[52] = 0;
    char w[51]; memcpy(w, fifty, 50); w[50] = 0;
    cs_file(w52, 52); expect("50 characters plus CRLF are shown", cs_is(w)); }
  cs_file(fifty, 51); expect("51 are not", cs_is(""));
  cs_file("", 0); expect("an empty file shows nothing", cs_is(""));
  { const char *t = "\xEF\xBB\xBF N0CALL\r\nAl\xC3\xA9x\t\x01 X\r\n"; cs_file(t, strlen(t));
    expect("BOM, line breaks and accents are cleaned up", cs_is("N0CALL Alx X")); }
  memset(cs_disk, 0xFF, sizeof cs_disk); expect("a blank chip shows nothing", cs_is(""));
  memset(cs_disk, 0, sizeof cs_disk); expect("no chip shows nothing", cs_is(""));
  { uint8_t *v = cs_mkdisk(0, "CALLSIGNTXT", ex, strlen(ex)); cs_w16(v + 11, 4096); expect("odd sector size shows nothing", cs_is("")); }
  { uint8_t *v = cs_mkdisk(0, "CALLSIGNTXT", ex, strlen(ex)); cs_w16(v + 5 * 512 + 18 * 32 + 26, 0xFFFF); expect("a bad file position shows nothing", cs_is("")); }
  srand(1);                                             // damaged drives: must end, inside its buffers
  for (int i = 0; i < 20000; i++) {
    cs_mkdisk(i & 1 ? 8 : 0, "CALLSIGNTXT", ex, strlen(ex));
    for (int k = 0; k < 6; k++) cs_disk[rand() % (k < 3 ? 64 : (int)sizeof cs_disk)] = rand();
    callsign_read(cs_disk_read, cs_sec);
    if (strlen(dt_owner) > DT_OWNER_MAX) { expect("damaged drive", 0); break; }
  }
  dt_owner[0] = 0; dt_go(V_MENU, M_CHECK); dt_build_model(); expect("no file: no line on the menu", !M.owner);
  cs_shot(ex, "fv2_menu_callsign"); expect("the menu shows it", M.owner && !strcmp(M.owner, ex));
  cs_shot("N0CALL ALEXANDER EXAMPLE ALEX@EXAMPLE.COM", "fv2_menu_callsign_caps");
  cs_shot("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "fv2_menu_callsign_wide");
  dt_go(V_SETTINGS, 0); dt_build_model(); expect("only on the main menu", !M.owner);
  dt_owner[0] = 0;
}
// The PC CONNECTED screen: a program on the computer wins over the screen, and a key gives the screen back
static void pc_mode(void) {
  printf("PC connected screen\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  int band = dt_band;
  dt_pc_command("info");
  expect("a command from the PC: PC CONNECTED, from Antenna Check", U.view == V_PC && dt_pc_active());
  dt_build_model();
  expect("it shows the last command", M.pc_cmd && !strcmp(M.pc_cmd, "info") && M.pc_sweeps == 0);
  expect("no soft keys on it: the computer ends it", M.keys[0] == NULL && M.keys[1] == NULL && M.keys[2] == NULL && M.keys[3] == NULL && M.keys[4] == NULL);
  push(); jog(1); long_push();
  expect("keys do nothing while the computer has it", U.view == V_PC && dt_pc_active() && dt_band == band);
  dt_pc_command("scan 1000000 2000000 101 3");
  systime_t t0 = chVTGetSystemTimeX();
  dt_build_model();
  expect("a scan counts as a sweep", U.view == V_PC && dt_pc_active() && M.pc_sweeps == 1);
  dt_pc_command("scan 1000000 2000000 101 0b001");
  dt_build_model();
  expect("a scan for frequencies only is not a second sweep (NanoVNA-Saver sends two scans a sweep)", M.pc_sweeps == 1);
  dt_pc_command("scan 1000000 2000000 101 0b110");
  dt_build_model();
  expect("its data scan is", M.pc_sweeps == 2);
  t0 = chVTGetSystemTimeX();
  snap("fv2_pc_connected");
  expect("a tick that does not end it says so", !dt_pc_tick(t0 + 2999, 1));
  expect("2.999 s of quiet: still PC CONNECTED", U.view == V_PC && dt_pc_active());
  expect("the tick that ends it says so (the console's pause ends with it)", dt_pc_tick(t0 + 3000, 1));
  expect("and only that one", !dt_pc_tick(t0 + 3001, 1));
  expect("3 s of quiet: back to Antenna Check", U.view == V_CHECK && dt_band == band && !dt_pc_active());
  dt_pc_command("scan 1000000 2000000 1024 3"); t0 = chVTGetSystemTimeX();
  dt_pc_done(t0 + 5000);                          // a scan that took 5 s: the quiet counts from its end
  expect("a long scan: the 3 s count from when it finished", !dt_pc_tick(t0 + 7999, 1) && U.view == V_PC);
  expect("3 s after it finished: back", dt_pc_tick(t0 + 8000, 1) && U.view == V_CHECK);
  dt_pc_command("version"); t0 = chVTGetSystemTimeX();
  dt_pc_tick(t0 + 10, 0);
  expect("cable pulled: back at once", U.view == V_CHECK && !dt_pc_active());
  dt_go(V_SETTINGS, 3); loop_once();
  dt_pc_command("frequencies");
  tap(DT_W / 2, DT_H / 2); tap(DT_W / 2, DT_H - 10);
  expect("a touch does nothing either, even where BACK used to be", U.view == V_PC && dt_pc_active());
  dt_pc_command("a very long command line that goes on and on");
  dt_build_model();
  expect("the command shown is cut to 24 characters", M.pc_cmd && strlen(M.pc_cmd) == 24);
  t0 = chVTGetSystemTimeX(); dt_pc_tick(t0 + 3000, 1);
  expect_view(V_SETTINGS, 3);
  dt_render();
  uint8_t busy_underlay[3] = {fb[1][1][0], fb[1][1][1], fb[1][1][2]};
  uint16_t busy_bg = dt_themes[M.theme].bg;
  dt_busy_begin("Serial");
  expect_view(V_BUSY, -1);
  dt_render();
  expect("busy screen renders without display-list overflow", !dt_gfx_overflow());
  int bg_rgb[3] = {((busy_bg >> 11) & 31) * 255 / 31,
                   ((busy_bg >> 5) & 63) * 255 / 63,
                   (busy_bg & 31) * 255 / 31};
  int translucent = 1;
  for (int c = 0; c < 3; c++) {
    int expected = (busy_underlay[c] * 70 + bg_rgb[c] * 30 + 50) / 100;
    if (fb[1][1][c] < expected - 6 || fb[1][1][c] > expected + 6) translucent = 0;
  }
  expect("busy background is 70% transparent over the previous screen", translucent);
  shot("busy_translucent");
  dt_build_model();
  expect("busy screen identifies remote execution source Serial and has no soft keys",
         M.screen == DT_SCR_BUSY && M.title && !strcmp(M.title, "REMOTE EXECUTION") &&
         M.note && !strcmp(M.note, "Serial") && M.keys[0] == NULL && M.keys[1] == NULL &&
         M.keys[2] == NULL && M.keys[3] == NULL && M.keys[4] == NULL);
  expect("busy screen heading and enlarged Serial label fit their display width",
         dt_text_width(&dt_font_big, "Remote execution") < DT_W &&
         dt_text_width(&dt_font_big, "Serial") < DT_W);
  jog(1); tap(DT_W / 2, DT_H / 2);
  expect("jog and touch do not leave or alter the busy screen", U.view == V_BUSY && U.sel == 3);
  operation_requested |= OP_LEVER | OP_TOUCH;
  dt_busy_end();
  expect_view(V_SETTINGS, 3);
  dt_ui_input();
  expect("input queued during measurement is not replayed afterward",
         U.view == V_SETTINGS && U.sel == 3 && operation_requested == 0);
  dt_busy_begin("USB");
  dt_build_model();
  expect("busy screen identifies enlarged USB", M.screen == DT_SCR_BUSY && M.note && !strcmp(M.note, "USB") &&
         dt_text_width(&dt_font_big, M.note) < DT_W);
  expect("USB busy screen renders without display-list overflow", !dt_gfx_overflow());
  dt_busy_end();
  expect_view(V_SETTINGS, 3);
}

static int dt_sim_fv2(void) {
  printf("FV2. NanoVNA-F V2 build\n");
  dt_ui_start(); loop_once();
  expect("no starter calibrations: every slot empty", !slot_used[0] && !slot_used[1] && !slot_used[2] && !slot_used[3] && !slot_used[4]);
  expect_view(V_MENU, M_CAL);
  dt_build_model(); expect("Calibrate says START HERE", !strcmp(M.items[M_CAL].value, "START HERE"));
  snap("fv2_menu_first_run");

  printf("Calibrate\n");
  dt_go(V_CAL_SETUP, 0); dt_build_model();
#ifdef DT_CAL_EVERYTHING
  expect("four ranges, the fourth 1 GHz to 3 GHz, then 1 MHz to 1 GHz", M.n_items == 5 && !strcmp(M.items[3].label, "1 GHz to 3 GHz") && !strcmp(M.items[4].label, "1 MHz to 1 GHz (rough)"));
#else
  expect("four ranges, the fourth 1 to 3 GHz", M.n_items == 4 && !strcmp(M.items[3].label, "1 to 3 GHz"));
#endif
  snap("fv2_cal_setup");
  dt_select(); expect_view(V_CAL_STEP, -1);
  expect("sweep set to 1.5-31 MHz, 201 points", frequency0 == 1500000 && frequency1 == 31000000 && sweep_points == 201);
  snap("fv2_cal_open");
  attached = PART_LOAD; push(); expect("a LOAD on the OPEN step is not judged alone on the F V2", U.cal_step == 1 && !U.cal_warn);
  attached = PART_SHORT; push(); expect("...the SHORT step catches it", U.cal_warn == 4);
  snap("fv2_cal_open_was_load");
  dt_go(V_CAL_SETUP, 0); dt_select();
  attached = PART_OPEN; push();
  attached = PART_OPEN; push(); expect("OPEN again on the SHORT step is caught", U.cal_warn == 1);
  snap("fv2_cal_wrong_part");
  attached = PART_SHORT; push(); attached = PART_LOAD; push(); expect_view(V_CAL_DONE, -1);
  expect("HF saved to slot 0", slot_used[0] && slots[0]._cal_frequency0 == 1500000);
  snap("fv2_cal_done");
  fv2_cal(1); expect("VHF/UHF saved to slot 1", slot_used[1]);
  fv2_cal(2); expect("LoRa/33cm saved to slot 2", slot_used[2]);
  fv2_cal(3); expect("1 to 3 GHz saved to slot 3", slot_used[3] && slots[3]._cal_frequency0 == 1000000000U);
  snap("fv2_cal_done_ghz");

  printf("Antenna Check\n");
  attached = PART_ANTENNA; res[0] = (typeof(res[0])){14.05e6, 60, 12}; n_res = 1;
  dt_go(V_MENU, M_CHECK); dt_band = -1; push(); expect_view(V_GROUPS, 0); snap("fv2_groups");
  push(); expect_view(V_BANDS, 0);
  for (int i = 0; i < 5; i++) jog(1);
  snap("fv2_bands_hf");
  push(); expect_view(V_CHECK, -1); loop_once(); dt_build_model();
  expect("20m: dip near 14.050 MHz, SWR 1.20", dt_band == 5 && fabs((double)M.f_dip - 14.05e6) < 5e3 && fabs(M.swr - 1.20f) < 0.02f);
  snap("fv2_check_20m");
  tap(40, 8); expect_view(V_HELP, -1); snap("fv2_help_check"); keyl("BACK"); expect_view(V_CHECK, -1);
  push(); dt_build_model(); expect("middle key steps MODE", U.view == V_CHECK && dt_mode == DT_MODE_CW);
  loop_once(); snap("fv2_check_mode_cw");
  dt_mode = DT_MODE_BAND; dt_mode_apply(); loop_once();
  keyl("SAVE"); expect_view(V_SAVED, 0); expect("one result saved", dt_saved_count() == 1);
  snap("fv2_saved_list");
  push(); expect_view(V_CHECK, -1);
  res[0] = (typeof(res[0])){14.175e6, 52, 12}; loop_once(); loop_once();
  snap("fv2_check_compare");
  keyl("CLEAR"); loop_once(); snap("fv2_check_on_target");
#ifdef DT_ADVICE_GATE
  // A best SWR that is still HI gives no trim advice (#324): resonant in the band, but 28:1 at best
  res[0] = (typeof(res[0])){14.2e6, 1400, 12}; loop_once(); loop_once(); dt_build_model();
  expect("a dip in the band whose best SWR is 10 or more, and not flat (the case that said ON TARGET)",
         (M.flags & DTM_VALID) && !(M.flags & (DTM_OPEN | DTM_FLAT | DTM_DIP_BELOW | DTM_DIP_ABOVE)) && M.swr >= 10.0f);
  snap("fv2_check_high_no_dip");
  res[0] = (typeof(res[0])){14.175e6, 52, 12}; loop_once(); loop_once();
#endif

  printf("23cm on the 1 to 3 GHz calibration\n");
  res[0] = (typeof(res[0])){1270.0e6, 55, 20};
  dt_select_band(15); dt_band = 15; dt_go(V_CHECK, 0); loop_once(); loop_once(); dt_build_model();
  expect("23cm is calibrated", M.cal && !M.uncal);
  snap("fv2_check_23cm");
  // ADS-B on the F V2 (from pull request #104): covered by the ranges it already has
  { int b0 = dt_band;
    expect("F V2: 26 bands with ADS-B 978 and 1090", DT_BAND_COUNT == 26 && !strcmp(dt_bands[25].name, "ADS-B 1090"));
    dt_select_band(25); loop_once();
    expect("F V2: ADS-B 1090 targets 1090 and sweeps 1070 to 1110 MHz", dt_target_freq == 1090000000U && frequency0 == 1070000000U && frequency1 == 1110000000U);
    dt_go(V_CHECK, 0); loop_once(); dt_build_model(); snap("fv2_check_adsb_1090");
    dt_go(V_GROUPS, 3); push(); dt_build_model(); snap("fv2_bands_services");
    dt_select_band(b0); dt_go(V_CHECK, 0); loop_once(); }

  printf("Multi-band Scan\n");
  n_res = 3; res[0] = (typeof(res[0])){7.10e6, 55, 14}; res[1] = (typeof(res[1])){14.20e6, 65, 14}; res[2] = (typeof(res[2])){21.30e6, 70, 14};
  dt_select_band(5); dt_band = 5;
  dt_go(V_MENU, M_MULTI); push(); expect_view(V_MULTI, 0);
  expect("10 HF bands scanned", U.multi_n == 10 && U.multi_state[9] == 1);
  snap("fv2_multi_hf");
  n_res = 1; res[0] = (typeof(res[0])){14.05e6, 60, 12};

  printf("Tune Mode\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  dt_go(V_MENU, M_TUNE); push(); expect_view(V_TUNE, 0); loop_once();
  snap("fv2_tune");
  { const char *t = "14.074"; dt_build_model(); keyl("FREQ");
    for (; *t; t++) { char c = *t; int done = 0;
      for (int ky = DT_KP_Y; ky < DT_KP_Y + 4 * DT_KP_ROW_H && !done; ky += DT_KP_ROW_H)
        for (int kx = 20; kx < 320 && !done; kx += 106) if (dt_kp_key_at(kx, ky + 30) == c) { tap(kx, ky + 30); done = 1; } } }
  expect("number pad open with 14.074 typed", U.view == V_KEYPAD && !strcmp(U.kp, "14.074"));
  snap("fv2_keypad");
  keyl("MHz"); expect_view(V_TUNE, 0);
#ifdef DT_TUNE_UNCAL
  { // No calibration covers the frequency: measured uncalibrated, not with another range's calibration (#165)
    bool used[SAVEAREA_MAX]; memcpy(used, slot_used, sizeof used);
    for (int s6; (s6 = dt_find_cal_slot(600000000, 600000000)) >= 0; ) slot_used[s6] = false;
    expect("Tune Mode at 14.074 MHz is applying its calibration", U.tune_cal >= 0 && (cal_status & CALSTAT_APPLY));
    U.tune_f = 600000000; dt_tune_apply(); loop_once(); dt_build_model();
    expect("Tune Mode where no calibration covers the frequency: warned, and none applied", U.tune_cal < 0 && M.uncal && !(cal_status & CALSTAT_APPLY));
    snap("fv2_tune_uncal");
    memcpy(slot_used, used, sizeof used);
    U.tune_f = 14074000; dt_tune_apply(); loop_once(); dt_build_model();
    expect("back at 14.074 MHz its own calibration is applied again", U.tune_cal >= 0 && !M.uncal && (cal_status & CALSTAT_APPLY));
  }
#endif


#ifdef DT_CUSTOM_RANGE
  printf("Custom range (as on the H4 in DT-2.0)\n");
  dt_go(V_GROUPS, 0); dt_build_model();
  expect("BANDS lists the four groups and Custom range", M.n_items == DT_GROUPS + 1 && !strcmp(M.items[DT_GROUPS].label, "Custom range"));
  dt_render(); expect("the band groups and their note fit", !dt_gfx_overflow()); snap("fv2_groups_custom");
  for (int i = 0; i < DT_GROUPS; i++) jog(1);
  push(); expect_view(V_CUSTOM, 0); dt_build_model();
  expect("Custom range: Start, End, Use this range", M.n_items == 3 && !strcmp(M.items[0].label, "Start") && !strcmp(M.items[1].label, "End"));
  U.sel = 0; push(); expect_view(V_KEYPAD, 0); strcpy(U.kp, "9000"); keyl("MHz"); dt_build_model();
  expect("9 GHz refused, and the message does not name the H4", U.view == V_KEYPAD && M.kp_err && !strstr(M.kp_err, "H4"));
  strcpy(U.kp, "13.5"); keyl("MHz");
  expect("Start typed: 13.5 MHz, the highlight moves on to End", U.view == V_CUSTOM && U.cu_lo == 13500000 && U.sel == 1);
  push(); strcpy(U.kp, "14500"); keyl("kHz");
  expect("End typed in kHz: 14.5 MHz, the highlight moves on to Use this range", U.view == V_CUSTOM && U.cu_hi == 14500000 && U.sel == 2);
  dt_build_model(); expect("Use this range names a calibration", M.items[2].value && !M.items[2].value_warn);
  dt_render(); expect("the Custom range screen fits", !dt_gfx_overflow()); snap("fv2_custom_typed");
  push(); expect("Use this range: Antenna Check on the custom range", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM);
  expect("swept exactly as typed", frequency0 == 13500000 && frequency1 == 14500000);
  expect("kept for the next power-on", dt_custom_lo == 13500000 && dt_custom_hi == 14500000);
  loop_once(); loop_once(); dt_build_model(); dt_render();
  expect("Antenna Check on it fits, and is calibrated", !dt_gfx_overflow() && !M.uncal && M.band && !strcmp(M.band, "Custom")); snap("fv2_custom_check");
  // a range that nothing covers: the gray number and NO CAL, with no verdict
  { bool used[SAVEAREA_MAX]; memcpy(used, slot_used, sizeof used);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    dt_select_band(DT_BAND_CUSTOM); dt_go(V_CHECK, 0); loop_once(); loop_once(); dt_build_model(); dt_render();
    expect("with no calibration the custom range says so", M.uncal && !dt_gfx_overflow()); snap("fv2_custom_no_cal");
    memcpy(slot_used, used, sizeof used); }
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
#endif
#ifdef DT_CAL_EVERYTHING
  printf("Everything, in the sixth slot (Rev.D), and CLEAR\n");
  dt_go(V_CAL_SETUP, 0); dt_build_model();
  expect("Calibrate: four ranges, Everything, This band only", M.n_items == 6 && !strcmp(M.items[4].label, "1 MHz to 1 GHz (rough)") && !strcmp(M.items[5].label, "This band only"));
  expect("the ranges calibrated here are marked", M.items[0].value_good && M.items[3].value_good && !M.items[4].value_good);
  expect("...and the highlighted one can be cleared", M.keys[3] && !strcmp(M.keys[3], "CLEAR") && M.keys[4] && !strcmp(M.keys[4], "START"));
  dt_render(); expect("the Calibrate list with six rows fits", !dt_gfx_overflow()); snap("fv2_cal_setup_everything");
  expect("slot 5 is empty before", !slot_used[5]);
  { properties_t s4 = slots[4]; bool u4 = slot_used[4];
    fv2_cal(4);
    expect("the rough one saved to slot 5, 1 to 1000 MHz", slot_used[5] && slots[5]._cal_frequency0 == 1000000U && slots[5]._cal_frequency1 == 1000000000U);
    expect("the band slot is as it was", slot_used[4] == u4 && (!u4 || !memcmp(&slots[4], &s4, sizeof s4)));
    expect("the four ranges are still there", slot_used[0] && slot_used[1] && slot_used[2] && slot_used[3]); }
  // a range in the gap between HF (to 31 MHz) and VHF/UHF (from 45 MHz): only Everything covers it
  dt_go(V_GROUPS, 0); for (int i = 0; i < DT_GROUPS; i++) jog(1);
  push(); expect("Custom range opens again", U.view == V_CUSTOM);
  U.sel = 0; push(); strcpy(U.kp, "35"); keyl("MHz"); push(); strcpy(U.kp, "40"); keyl("MHz"); dt_build_model();
  expect("35 to 40 MHz will use Everything", U.view == V_CUSTOM && M.items[2].value && !strcmp(M.items[2].value, "1MHz-1GHz") && !M.items[2].value_warn);
  push(); loop_once(); loop_once(); dt_build_model();
  expect("...and opens in Antenna Check without calibrating first", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && !M.uncal);
  // CLEAR, twice, removes Everything again
  dt_go(V_CAL_SETUP, 4); dt_build_model();
  expect("Everything is marked as done", M.items[4].value_good);
  keyl("CLEAR"); dt_build_model(); expect("first press asks", slot_used[5] && M.items[4].value && !strcmp(M.items[4].value, "press again"));
  keyl("CLEAR"); expect("second press removes it", !slot_used[5] && slot_used[0] && slot_used[3]);
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
#endif
#if defined(DT_S21) && defined(DT_FV2)
  // DipStick 2.0 on the F V2 Rev.D: the PORT 2 screens, at this screen's size. (What they work out
  // is checked in the H4's sections; here: that they open, ask for what they need, and fit.)
  printf("PORT 2 on the Rev.D: the THRU step, Loss / Gain, Filter Check, Choke Check and JIG\n");
  { char b[200];
    thru_auto_skip = 0;                            // these sections do the THRU step themselves
    attached = PART_ANTENNA; dt_select_band(3); dt_band = 3; dt_go(V_CHECK, 0); loop_once();   // 40m
    dt_go(V_MENU, M_ADV); push(); dt_build_model();
    expect("Advanced lists the three PORT 2 screens", U.view == V_ADV && !strcmp(M.items[A_LOSS].label, "Loss / Gain") &&
           !strcmp(M.items[A_FILTER].label, "Filter Check") && !strcmp(M.items[A_CHOKE].label, "Choke Check"));
    snap("fv2_adv_port2");
    dt_go(V_ADV, A_LOSS); push(); dt_build_model();
    expect("Loss / Gain on 40m: HF ALL has no THRU step yet, so it asks for it", U.view == V_CHART && U.chart == DT_CHART_LOSS && M.s21_need == 1 && !strcmp(M.keys[1], "THRU"));
    snap("fv2_loss_needs_thru");
    keyl("THRU"); dt_build_model();
    expect("THRU: the fourth step, for HF ALL", U.view == V_CAL_STEP && U.cal_step == 3 && !strcmp(dt_cal_name, "HF ALL"));
    snap("fv2_thru_step");
    attached = PART_NOTHING; keyl("MEASURE"); dt_build_model();
    expect("no cable on PORT 2: it says so and keeps the calibration as it was", U.view == V_CAL_STEP && U.cal_warn == 6 && !(slots[0]._cal_status & CALSTAT_ET));
    snap("fv2_thru_nothing");
    attached = PART_THRU; keyl("MEASURE AGAIN"); loop_once(); dt_build_model();
    expect("with the cable: saved with the THRU step, and Loss / Gain is live", U.view == V_CHART && !U.s21_need && (slots[0]._cal_status & CALSTAT_ET));
    expect("the cable that was the THRU reads 0.0 dB", fabsf(M.loss_mk) < 0.05f && fabsf(M.loss_pk) < 0.05f);
    attached = PART_BPF; loop_once(); loop_once(); snap("fv2_loss_bpf");
    keyl("BACK");
    dt_go(V_ADV, A_FILTER); push(); dt_build_model();
    expect("Filter Check opens asking for the filter", U.view == V_FILTER && !M.s21_need && !M.fl_state);
    snap("fv2_filter_idle");
    keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "a 40m band-pass: %.3f to %.3f MHz, %.2f dB across 40m", M.fl_lo / 1e6, M.fl_hi / 1e6, -M.fl_loss);
    expect(b, M.fl_state == 1 && M.fl_type == DTM_FILT_BAND && fabs(M.fl_lo - 6875500.0) < 8000 && fabs(M.fl_hi - 7435400.0) < 8000 && M.fl_inside);
    snap("fv2_filter_bpf");
    attached = PART_ANTENNA; keyl("BACK");
    dt_go(V_ADV, A_CHOKE); push(); dt_build_model();
    expect("Choke Check lists 160m to 10m, then 6m and 2m", U.view == V_CHOKE && !M.s21_need && M.n_items == 12 && !strcmp(M.items[0].label, "160m") && !strcmp(M.items[11].label, "2m"));
    snap("fv2_choke_idle");
    attached = PART_CHOKE; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "a choke that peaks on 20m: 160m %s, 20m %s, 10m %s", M.items[0].value, M.items[5].value, M.items[9].value);
    expect(b, !strcmp(M.items[0].value, "\x81" "17 dB") && !strcmp(M.items[5].value, "\x81" "36 dB") && !strcmp(M.items[9].value, "\x81" "29 dB"));
    snap("fv2_choke_measured");
    for (int i = 0; i < 10; i++) jog(1);
    dt_build_model();
    expect("on 6m: THRU for VHF/UHF", U.sel == 10 && M.s21_need == 1 && !strcmp(M.keys[3], "THRU"));
    snap("fv2_choke_vhf_thru");
    keyl("THRU"); expect("THRU: the step, for VHF/UHF", U.view == V_CAL_STEP && U.cal_step == 3 && !strcmp(dt_cal_name, "VHF/UHF"));
    attached = PART_THRU; push();
    expect("measured: back in Choke Check", U.view == V_CHOKE && (slots[1]._cal_status & CALSTAT_ET));
    attached = PART_CHOKE; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "the same choke on 6m %s and 2m %s", M.items[10].value, M.items[11].value);
    expect(b, !strcmp(M.items[10].value, "\x81" "23 dB") && !strcmp(M.items[11].value, "leads?"));
    for (int i = 0; i < 11; i++) jog(1);
    dt_build_model(); snap("fv2_choke_vhf_measured");
#ifdef DT_CHOKE_JIG
    expect("no JIG key: four keys", !M.keys[4] && !strcmp(M.keys[3], "MEASURE"));
    keyl("MEASURE"); dt_build_model(); expect("MEASURE on 2m: step 1", U.ck_step == 1); snap("fv2_choke_jig_join");
    attached = PART_JIG; keyl("MEASURE"); dt_build_model(); expect("step 2", U.ck_step == 2); snap("fv2_choke_jig_apart");
    attached = PART_JIG_APART; keyl("MEASURE"); dt_build_model(); expect("leads read", U.ck_done && !U.ck_step); snap("fv2_choke_jig_ready");
    attached = PART_CHOKE_JIG; keyl("MEASURE"); dt_build_model(); snap("fv2_choke_jig_measured");
#endif
    attached = PART_ANTENNA; keyl("BACK");
    dt_go(V_MENU, M_SWR); push(); loop_once(); push(); loop_once(); dt_build_model(); snap("fv2_smith_resonance");
    thru_auto_skip = 1;
    dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once(); }
#endif
#if defined(DT_CAL_MANAGE) && !defined(DT_CAL_EVERYTHING)
  // The Rev.C and the V3 have no sixth slot, so no Everything: the rest of Calibrate is as on the Rev.D.
  printf("Calibrate without Everything (Rev.C, V3): done marks, CLEAR, a range replaces what is inside it\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CAL_SETUP, 0); dt_build_model();
  expect("Calibrate: four ranges and This band only, no Everything",
         M.n_items == 5 && !strcmp(M.items[3].label, "1 to 3 GHz") && !strcmp(M.items[4].label, "This band only"));
  expect("the ranges calibrated here are marked", M.items[0].value_good && M.items[1].value_good && M.items[3].value_good);
  expect("...and the highlighted one can be cleared", M.keys[3] && !strcmp(M.keys[3], "CLEAR") && M.keys[4] && !strcmp(M.keys[4], "START"));
  expect("the note says it is calibrated, and does not speak of Everything", M.note && strstr(M.note, "Calibrated on this unit") && !strstr(M.note, "none of the others"));
  dt_render(); expect("the Calibrate list fits", !dt_gfx_overflow()); snap("fv2_cal_setup_marks");
  // This band only for 20m, then HF all bands again: it names the band's calibration and replaces it
  { freq_t lo, hi; dt_view_range(5, &lo, &hi);
    dt_go(V_CAL_SETUP, 4); dt_select(); if (U.view == V_CAL_SETUP) dt_select();
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    expect("This band only saved 20m's own calibration to slot 4", slot_used[4] && slots[4]._cal_frequency0 == lo && slots[4]._cal_frequency1 == hi);
    dt_go(V_CAL_SETUP, 4); dt_build_model();
    expect("This band only is marked as done", M.items[4].value_good);
    dt_go(V_CAL_SETUP, 0); dt_select(); dt_build_model();
    expect("HF all bands asks first, naming what it replaces", U.view == V_CAL_SETUP && M.note && strstr(M.note, "Replaces your") && strstr(M.note, "START again"));
    dt_select(); expect("START again begins", U.view == V_CAL_STEP);
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    expect("HF saved, and the band's own calibration inside it is gone", slot_used[0] && slots[0]._cal_frequency0 == 1500000U && !slot_used[4]); }
  // CLEAR, twice, removes one range and leaves the others
  dt_go(V_CAL_SETUP, 2); dt_build_model();
  keyl("CLEAR"); dt_build_model(); expect("first press asks", slot_used[2] && M.items[2].value && !strcmp(M.items[2].value, "press again"));
  jog(1); jog(-1); dt_build_model(); expect("moving away and back takes the question off", !U.clr_armed && slot_used[2]);
  keyl("CLEAR"); keyl("CLEAR"); expect("two presses remove it", !slot_used[2] && slot_used[0] && slot_used[1] && slot_used[3]);
  dt_go(V_CAL_SETUP, 2); dt_build_model();
  expect("the cleared range is no longer marked, and has no CLEAR key", !M.items[2].value_good && (!M.keys[3] || strcmp(M.keys[3], "CLEAR")));
  fv2_cal(2); expect("calibrated again", slot_used[2]);
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
#endif
  printf("Charts\n");
  dt_select_band(5); dt_band = 5;
  dt_go(V_MENU, M_SWR); push(); expect_view(V_CHART, -1); loop_once(); snap("fv2_chart_swr");
  push(); loop_once(); snap("fv2_chart_smith");
  keyl("CHART"); loop_once(); snap("fv2_chart_rx");

  printf("Cable Check and Coax Test\n");
  dt_go(V_MENU, M_CABLE); push(); expect_view(V_CABLE, -1);
  jog(1);
  attached = PART_CABLE; cab_len = 10; cab_end = 1; cab_vf = 0.78; cab_k = 0.05;
  push(); dt_build_model();
  expect("10 m cable reads within 1%", (M.cab_flags & DT_CABLE_VALID) && fabs(M.cab_len - 10) < 0.1);
  snap("fv2_cable_10m");
  keyl("TABLE"); expect_view(V_CABLE_TBL, -1); snap("fv2_cable_table");
  push(); expect_view(V_CABLE, -1);
  dt_go(V_ADV, A_COAXT); push(); expect_view(V_COAXT, -1);
  if (DT_CFG_FLAGS & DT_FLAG_METRES) DT_CFG_FLAGS &= ~DT_FLAG_METRES;
  // the F V2 keys are not reversed on a value (issue #187): the right key, the jog's up, raises the length
  U.cx_len10 = 0; U.cx_lstep = 2; for (int i = 0; i < 5; i++) jog(1); U.cx_lstep = 0;
  snap("fv2_coaxt_length");
  keyl("NEXT"); snap("fv2_coaxt_open");
  cab_len = 15.24; cab_vf = 0.66; cab_k = 0.173; cab_z0 = 50; cab_end = 1; keyl("MEASURE");
  cab_end = -1; keyl("MEASURE"); expect("Coax Test: results", U.cx_step == 3);
  dt_build_model(); expect("Coax Test: Z0 50 within 3%, VF 0.66 within 0.02", fabsf(M.cx_z0 - 50) < 1.5f && fabsf(M.cx_vf - 0.66f) < 0.02f);
  snap("fv2_coaxt_result");
  attached = PART_ANTENNA;

  printf("Settings and About\n");
  dt_go(V_SETTINGS, 0); dt_build_model();
  { int other = 0;
    for (int i = 0; i < M.n_items; i++)
      if (strstr(M.items[i].label, "SD") || !strcmp(M.items[i].label, "Generator chip") ||
          !strcmp(M.items[i].label, "Firmware update")) other++;
    expect("eight settings, none for hardware the F V2 lacks", M.n_items == 8 && other == 0); }
  expect("touch calibration is the F V2's own", !strcmp(M.items[S_TOUCH].value, "3 crosses"));
  expect("screen starts Ports on top", !strcmp(M.items[S_SCREEN].value, "Ports on top"));
  dt_go(V_SETTINGS, S_BRIGHT); push();
  expect("brightness 70 -> 75", config._brightness == 75 && brightness_set == 75);
  push(); push(); expect("brightness 100 -> 25 wraps", config._brightness == 25); push(); push();
  dt_go(V_SETTINGS, S_SCREEN); push(); dt_build_model();
  expect("screen flipped", rotation == DT_ROT_PORTRAIT_ALT && !strcmp(M.items[S_SCREEN].value, "Flipped"));
  { q_touch_x = DT_H - 1 - (DT_KEYS_Y + 16); q_touch_y = 280; q_touch_phase = 1;
    operation_requested |= OP_TOUCH; dt_ui_input(); loop_once();
    expect_view(V_MENU, M_SETTINGS); }
  dt_go(V_SETTINGS, S_SCREEN); push(); dt_build_model();
  expect("screen back", rotation == DT_ROT_PORTRAIT && !strcmp(M.items[S_SCREEN].value, "Ports on top"));
  dt_go(V_SETTINGS, 0); dt_build_model();
  snap("fv2_settings");
  dt_go(V_ABOUT, 0); dt_build_model();
#ifdef DT_FV2_REVC
  expect("About names the F V2 revision", strstr(M.version, "Rev.C") != NULL);
#endif
  expect("About names the F V2 port and its version", strstr(M.version, DT_FV2_NAME) && strstr(M.version, DT_FV2_VERSION));
  { static const uint8_t id[3] = {0x00, 0x80, 0x00};
    dt_fv2_set_lcd(id); dt_build_model();
    expect("About shows the screen ID once the port has read it", strstr(M.version, DT_FV2_NAME) && strstr(M.version, DT_FV2_VERSION) && strstr(M.version, "LCD 008000"));
    snap("fv2_about_lcd_id"); }
  help_pages();
  dt_go(V_MENU, 0); U.help_from = V_MENU; U.view = V_HELP; dt_build_model();
  expect("main menu help talks about the keys, and no starter calibrations", M.note && strstr(M.note, "middle key") && !strstr(M.note, "STARTER"));
  U.help_from = V_SETTINGS; dt_build_model();
  expect("settings help does not mention an SD card", M.note && !strstr(M.note, "SD"));
  dt_go(V_SETTINGS, S_TOUCH); dt_build_model();
  { int runs = touch_cal_runs; row(S_TOUCH, list_row_h());
    expect("touch calibration by a tap starts only once the finger is up", touch_cal_runs == runs + 1 && touch_cal_finger_down == 0); }
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once(); dt_tune_open(); loop_once();
  tap(290, DT_STATUS_H + 100 + 25); expect_view(V_KEYPAD, 0);
  expect("tapping Tune Mode's frequency types nothing, not even over the 3 key (#292)", U.kp[0] == 0);
  keyl("BACK"); expect_view(V_TUNE, 0); keyl("FREQ");
  strcpy(U.kp, "9000"); keyl("MHz"); dt_build_model();
  expect("too high a frequency: the message does not name the H4", U.view == V_KEYPAD && U.kp_err && !strstr(U.kp_err, "H4"));
  keyl("BACK");
  snap("fv2_about");
  dt_select_band(5); dt_band = 5; dt_go(V_MENU, M_CHECK); snap("fv2_menu");
  fv2_callsign();
  pc_mode();

  printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails != 0;
}
#endif

#ifdef DT_CAL_EVERYTHING
// Calibrate > This band only for band b, through the three steps (START again if it asks first)
static void band_only_cal(int b) {
  dt_select_band(b); dt_band = (int8_t)b; dt_go(V_CAL_SETUP, 0); dt_build_model();
  dt_go(V_CAL_SETUP, M.n_items - 1); dt_select();
  if (U.view == V_CAL_SETUP) dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
}
// The slot holding band b's own calibration (its view range exactly), or -1
static int band_own_slot(int b) {
  freq_t lo, hi; dt_view_range(b, &lo, &hi);
  for (int i = 0; i < SAVEAREA_MAX; i++) if (slot_used[i] && slots[i]._cal_frequency0 == lo && slots[i]._cal_frequency1 == hi) return i;
  return -1;
}
// A preset range through the three steps (START again if it asks first; it can ask twice)
static void preset_cal(int range) {
  dt_band = -1; dt_go(V_CAL_SETUP, range); dt_select();
  for (int k = 0; k < 2 && U.view == V_CAL_SETUP; k++) dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
}
#endif

#ifdef DT_CUSTOM_RANGE
// BANDS > Custom range, then its start and its end typed in MHz. Ends on the Custom range screen.
static void custom_type(const char *lo_mhz, const char *hi_mhz) {
  dt_go(V_GROUPS, 0); row(DT_GROUPS, list_row_h());              // the Custom range row, under the four groups
  if (lo_mhz) { row(0, list_row_h()); strcpy(U.kp, lo_mhz); keyl("MHz"); }
  if (hi_mhz) { row(1, list_row_h()); strcpy(U.kp, hi_mhz); keyl("MHz"); }
}
static void custom_reboot(void) {                                 // power off and on: RAM gone, flash and config kept
  memset(&U, 0, sizeof U); dt_band = -1; dt_custom_lo = dt_custom_hi = 0; frequency0 = 50000; frequency1 = 900000000;
  dt_ui_start(); loop_once();
}
#endif

#ifdef DT_S21
// A calibration range through its steps: the THRU measured (thru) or skipped. For the PORT 2 sections.
static void cal_with(int range, int thru) {
  dt_band = -1; dt_go(V_CAL_SETUP, range); dt_select();
  for (int k = 0; k < 2 && U.view == V_CAL_SETUP; k++) dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  if (thru) { attached = PART_THRU; push(); } else keyl("SKIP");
  attached = PART_ANTENNA;
}
static void help_fits(const char *what, int view) {
  char n[96];
  U.help_from = (uint8_t)view; U.view = V_HELP; dt_render();
  snprintf(n, sizeof n, "help page for %s: all of it shows", what);
  expect(n, !dt_gfx_overflow() && !dt_help_clipped);
}
#endif

int main(int argc, char **argv) {
#ifdef DTAPI
#ifndef SD_ASSETS
  expect("DTAPI reuses the 28px title font for large numeric readings",
         dt_font_huge.g == dt_font_title.g && dt_font_huge.bits == dt_font_title.bits &&
         dt_font_huge.height == dt_font_title.height);
#else
  expect("DTAPI SD builds retain separate large-font asset metrics",
         dt_font_huge.g != dt_font_title.g && dt_font_huge.height == 88 && dt_font_title.height == 36);
#endif
  if (argc > 1 && !strcmp(argv[1], "--wifi-layout-only")) {
    wifi_layout_screenshots = 1;
    dt_ui_start(); dt_render();
    wifi_layout_test();
    printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails != 0;
  }
#else
  expect("regular builds retain the original 70px numeric font", dt_font_huge.height == 88);
#endif
#ifdef DT_SIM_SD_STARTERS
  dt_ui_start();
  if (getenv("DT_SIM_EXPECT_BAD_STARTERS")) {
    bool empty = true;
    for (int id = 0; id < SAVEAREA_MAX; id++) if (slot_used[id]) empty = false;
    expect("missing or corrupt starter asset leaves calibration slots empty", empty);
  } else {
    expect("startup restores the three SD starter ranges",
           slot_used[0] && slot_used[1] && slot_used[2] &&
           slots[0]._reserved == DT_CAL_STARTER && slots[1]._cal_frequency0 == 45000000 &&
           slots[2]._cal_sweep_points == DT_STARTER_POINTS);
    properties_t user_cal = slots[0];
    slots[0]._reserved = 0;
    slots[0]._cal_data[CAL_SHORT][0][0] = -0.75f;
    int restored = dt_sd_restore_starters();
    expect("repeat recovery does not replace a saved user calibration",
           restored == 0 && slots[0]._reserved == 0 && slots[0]._cal_data[CAL_SHORT][0][0] == -0.75f);
    slots[0] = user_cal;
  }
  printf("%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails != 0;
#endif
#if defined(DT_FV2)
  return dt_sim_fv2();
#elif defined(DT_V2)
  return dt_sim_v2();
#else
  printf("1. First power-on, nothing calibrated\n");
  dt_ui_start(); loop_once();
  dt_go(V_MENU, M_CAL);
#ifdef SD_ASSETS
  {
#ifdef DT_SIM_SD_FONT_FILES
    extern unsigned dt_sim_sd_font_reads;
    expect("valid SD font assets are actually read", dt_sim_sd_font_reads > 0 &&
           dt_font_huge.sd_asset == DT_FONT_ASSET_HUGE &&
           dt_font_title.sd_asset == DT_FONT_ASSET_TITLE &&
           dt_font_big.sd_asset == DT_FONT_ASSET_BIG &&
           dt_font_bodyb.sd_asset == DT_FONT_ASSET_BODYB);
#else
    const char *text = "1.34";
    int expected_px = 0;
    for (const char *p = text; *p; p++)
      expected_px += dt_font_huge.g[(uint8_t)*p - dt_font_huge.first].adv;
    expect("missing SD fonts use the built-in body fallback",
           dt_font_body.bits && !dt_font_huge.sd_asset && dt_font_huge.fallback == &dt_font_body &&
           !dt_font_title.sd_asset && dt_font_title.fallback == &dt_font_body &&
           !dt_font_big.sd_asset && dt_font_big.fallback == &dt_font_body &&
           !dt_font_bodyb.sd_asset && dt_font_bodyb.fallback == &dt_font_body);
    expect("fallback text width keeps the original font metrics",
           dt_text_width(&dt_font_huge, text) == (expected_px * 2 + DT_SCALE2 - 1) / DT_SCALE2);
#endif
    expect("SD display pixels do not overlap FatFs objects",
           DT_REFRESH_BUFFER_PIXELS * sizeof spi_buffer[0] <=
           sizeof spi_buffer - sizeof(FATFS) - sizeof(FIL));
    {
      uint8_t preview[DT_SD_INPUT_MAX * 2 + 3];
      for (unsigned i = 0; i < sizeof preview; i++) preview[i] = (uint8_t)('A' + i % 26);
      extern void dt_sim_set_preview_data(const uint8_t *data, FSIZE_t size);
      dt_sim_set_preview_data(preview, sizeof preview);
      strcpy(dt_sd_target, "DT_SIM_PREVIEW.TXT");
      dt_sd_read_preview(0);
      dt_go(V_SD_VIEW, 0); dt_build_model();
      int has_more = M.keys[1] && !strcmp(M.keys[1], "MORE");
      expect("truncated SD preview offers an actionable MORE key",
             has_more && !strstr(dt_sd_view_text, "[more]"));
      if (has_more) {
        char first_page[DT_SD_INPUT_MAX + 1]; strcpy(first_page, dt_sd_view_text);
        keyl("MORE"); dt_build_model();
        expect("MORE advances to the next SD preview page",
               U.view == V_SD_VIEW && strcmp(first_page, dt_sd_view_text) != 0 && M.keys[1]);
        keyl("MORE"); dt_build_model();
        expect("MORE shows the final SD preview page and then disappears",
               U.view == V_SD_VIEW && !M.keys[1] && strlen(dt_sd_view_text) == 3);
      }
      dt_go(V_MENU, M_CAL);
      dt_render();
    }
  }
#endif
  expect("first start looks for stock-layout calibrations once", import_calls == 1 && (DT_CFG_FLAGS & DT_FLAG_IMPORTED));
  expect_view(V_MENU, M_CAL);
  expect("rotation set to portrait", rotation == DT_ROT_PORTRAIT);
  dt_build_model(); expect("Calibrate says START HERE", !strcmp(M.items[M_CAL].value, "START HERE"));
  expect("main menu has nine named entries", M.screen == DT_SCR_MENU && list_has_labels(M_COUNT));
  dt_render();
  shot("menu_first_run");
  expect("main menu renders without display-list overflow", !dt_gfx_overflow());
  expect("starter calibrations installed in the 3 preset slots", slot_used[0] && slot_used[1] && slot_used[2] &&
         slots[0]._reserved == DT_CAL_STARTER && slots[1]._cal_frequency0 == 45000000 && slots[2]._cal_sweep_points == 51);
  expect("named STARTER", !strcmp(dt_slot_name(0), "STARTER"));
  expect("HF starter: OPEN and SHORT the right way round (ER > 0, ES < 0 at the H4's HF)",
         slots[0]._cal_data[CAL_SHORT][0][0] > 0.5f && slots[0]._cal_data[CAL_OPEN][0][0] < -0.1f);
  { properties_t keep = slots[0];                       // a DT-1.02 starter: OPEN and SHORT swapped
    for (int t = 1; t <= 2; t++) for (int i = 0; i < 51; i++) { slots[0]._cal_data[t][i][0] *= -1; slots[0]._cal_data[t][i][1] *= -1; }
    dt_install_starters();
    expect("an old swapped starter is replaced on start", slots[0]._cal_data[CAL_SHORT][0][0] == keep._cal_data[CAL_SHORT][0][0]);
    slots[0]._reserved = 0; slots[0]._cal_data[CAL_SHORT][0][0] = -0.75f; dt_install_starters();
    expect("a calibration of your own is never touched", slots[0]._reserved == 0 && slots[0]._cal_data[CAL_SHORT][0][0] == -0.75f);
    slots[0] = keep; }
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once(); dt_build_model();
  expect("20m measures straight away on the starter: STARTER CAL in the bar", M.cal == 2 && !M.uncal);
  dt_render(); shot("check_starter");
  expect("Antenna Check renders without display-list overflow", M.screen == DT_SCR_CHECK && !dt_gfx_overflow());
  dt_band = -1; dt_go(V_MENU, M_CAL);
  { int n0 = config_saves; dt_ui_start(); expect("no reinstall when starters are there", slots[0]._reserved == DT_CAL_STARTER); (void)n0; }
  printf("1a. Only starters: every screen says STARTER, and starters earn no stars\n");
  { int band0 = dt_band;
    dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once(); dt_build_model();
    expect("Antenna Check: STARTER, no stars", M.cal == 2 && M.stars == 0);
    dt_go(V_MENU, M_TUNE); push(); loop_once(); dt_build_model();
    expect("Tune: STARTER, no stars", U.view == V_TUNE && M.cal == 2 && M.stars == 0);
    dt_go(V_CAL_SETUP, 0); dt_build_model(); expect("Calibrate list: STARTER", M.cal == 2);
    dt_go(V_CABLE, 0); dt_build_model(); expect("Cable Check: STARTER", M.cal == 2);
    dt_band = band0; }
  dt_go(V_MENU, M_CAL);
  printf("1b. BACK on the main menu before any band is chosen: the band list, as Antenna Check\n");
  expect("no band chosen yet", dt_band < 0);
  keyl("BACK"); expect_view(V_GROUPS, 0);
  keyl("MENU"); expect_view(V_MENU, 0);
  long_push(); expect_view(V_GROUPS, 0);                    // holding the push is BACK too
  keyl("MENU"); dt_go(V_MENU, M_CAL);

  printf("2. Calibrate HF ALL with the jog, including a wrong part\n");
  push(); expect_view(V_CAL_SETUP, 0); shot("cal_setup");
  push(); expect_view(V_CAL_STEP, -1); expect("step 1 OPEN", U.cal_step == 0);
  expect("sweep set to 1.5-31 MHz, 201 points", frequency0 == 1500000 && frequency1 == 31000000 && sweep_points == 201);
  shot("cal_open");
  attached = PART_OPEN; push(); expect("OPEN accepted, now SHORT", U.cal_step == 1 && !U.cal_warn);
  attached = PART_OPEN; push(); expect("OPEN again on SHORT step is caught", U.cal_warn == 1); shot("cal_wrong_part");
  attached = PART_SHORT; push(); expect("SHORT accepted after re-measure", U.cal_step == 2 && !U.cal_warn);
  attached = PART_SHORT; push(); expect("SHORT on LOAD step is caught", U.cal_warn == 2);
  attached = PART_LOAD; push(); expect_view(V_CAL_DONE, -1);
  expect("saved to slot 0", slot_used[0] && slots[0]._cal_frequency0 == 1500000 && (slots[0]._cal_status & CALSTAT_APPLY));
  expect("your calibration replaced the HF starter", slots[0]._reserved != DT_CAL_STARTER && slots[0]._cal_sweep_points == 201);
  shot("cal_done");

  printf("3. Calibration on VHF/UHF and at UHF with a wrong part (phase rotates a lot at 900 MHz)\n");
  dt_go(V_CAL_SETUP, 2); dt_select(); expect("LoRa/33cm range", frequency0 == 800000000);
  attached = PART_OPEN; push(); attached = PART_LOAD; push(); expect("LOAD on SHORT step caught at UHF", U.cal_warn == 3);
  attached = PART_SHORT; push(); attached = PART_LOAD; push(); expect("slot 2 saved", slot_used[2]);
  printf("3a. Weak signal above 900 MHz (23cm on a real H4)\n");
  weak_uhf = 1;
  dt_go(V_CAL_SETUP, 2); dt_select();
  attached = PART_OPEN; push(); expect("weak OPEN accepted (not called a LOAD)", U.cal_step == 1 && !U.cal_warn);
  attached = PART_SHORT; push(); expect("weak SHORT accepted", U.cal_step == 2 && !U.cal_warn);
  attached = PART_LOAD; push(); expect_view(V_CAL_DONE, -1);
  dt_go(V_CAL_SETUP, 2); dt_select();
  attached = PART_LOAD; push(); expect("LOAD on the OPEN step can't be told apart yet: accepted", U.cal_step == 1);
  attached = PART_SHORT; push(); dt_build_model();
  expect("...but the SHORT step catches it", U.cal_warn == 4 && !strcmp(M.keys[2], "REDO OPEN")); shot("cal_open_was_load");
  keyl("REDO OPEN"); expect("REDO OPEN goes back to step 1", U.cal_step == 0 && !U.cal_warn && U.view == V_CAL_STEP);
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  expect("then saves cleanly", U.view == V_CAL_DONE && slot_used[2]);
  weak_uhf = 0;
  printf("3b. A unit with a small raw signal on every band (issue #45)\n");
  weak_all = 1;
  dt_go(V_CAL_SETUP, 1); dt_select();
  attached = PART_OPEN; push(); expect("small OPEN accepted (not called a LOAD)", U.cal_step == 1 && !U.cal_warn);
  attached = PART_SHORT; push(); expect("small SHORT accepted", U.cal_step == 2 && !U.cal_warn);
  attached = PART_SHORT; push(); expect("SHORT on the LOAD step is still caught", U.cal_warn == 2);
  attached = PART_LOAD; push(); expect_view(V_CAL_DONE, -1);
  weak_all = 0;
  dt_go(V_CAL_SETUP, 1); dt_select(); attached = PART_LOAD; push(); expect("a LOAD on the OPEN step is not judged alone", U.cal_step == 1 && !U.cal_warn);
  attached = PART_SHORT; push(); expect("...the SHORT step catches it", U.cal_warn == 4);
  keyl("BACK");
  dt_go(V_CAL_SETUP, 1); dt_select(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  expect("slot 1 saved", slot_used[1]);
  printf("3b2. The same part twice, then IGNORE: no calibration may be saved from it\n");
  { properties_t keep = slots[1]; bool used = slot_used[1];
    slot_used[1] = false;
    dt_go(V_CAL_SETUP, 1); dt_select();
    attached = PART_OPEN; push(); attached = PART_OPEN; push(); expect("OPEN again on the SHORT step is caught", U.cal_warn == 1);
    keyl("IGNORE"); expect("IGNORE goes on to the LOAD step", U.cal_step == 2 && !U.cal_warn);
    attached = PART_LOAD; push();
    expect("the LOAD step refuses it: OPEN and SHORT read alike", U.view == V_CAL_STEP && U.cal_warn == 5);
    expect("nothing saved", !slot_used[1]);
    dt_build_model();
    int ignore_key = 0;
    for (int i = 0; i < 5 && M.keys[i]; i++) if (!strcmp(M.keys[i], "IGNORE")) ignore_key = 1;
    expect("no IGNORE on that warning", !ignore_key);
    push(); expect("the jog push starts again from the OPEN step", U.cal_step == 0 && !U.cal_warn);
    attached = PART_OPEN; push(); attached = PART_OPEN; push(); keyl("IGNORE"); attached = PART_LOAD; push();
    keyl("REDO OPEN"); expect("so does REDO OPEN", U.cal_step == 0 && !U.cal_warn);
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
    expect("then a correct calibration saves", U.view == V_CAL_DONE && slot_used[1]);
    slots[1] = keep; slot_used[1] = used; }

  printf("3c. The wrong-part check against readings recorded from a real H4, all three ranges\n");
  real_h4 = 1;
  for (int r = 0; r < 3; r++) {
    static const char *const rn[3] = {"HF ALL", "VHF/UHF", "LoRa"};
    char t[96];
    for (int worse = 0; worse < 2; worse++) {
      load_scale = worse ? 1.3 : 1.0;                // a unit whose LOAD reads 30% larger than the one measured
#define CALSTART() (dt_go(V_CAL_SETUP, r), dt_select())
#define T(x) (snprintf(t, sizeof t, "%s%s: %s", rn[r], worse ? " (worse unit)" : "", x), t)
      CALSTART(); attached = PART_OPEN; push(); attached = PART_SHORT; push();
      expect(T("OPEN then SHORT accepted"), U.cal_step == 2 && !U.cal_warn);
      attached = PART_LOAD; push(); expect(T("LOAD accepted, calibration done"), U.view == V_CAL_DONE);
      CALSTART(); attached = PART_LOAD; push(); expect(T("LOAD at the OPEN step passes for now"), U.cal_step == 1 && !U.cal_warn);
      attached = PART_SHORT; push();
      if (U.cal_warn == 4) expect(T("...and is caught at the SHORT step"), 1);
      else {                                         // not clear yet on this range: the LOAD step settles it
        expect(T("...SHORT step says nothing where it is not clear"), U.cal_step == 2 && !U.cal_warn);
        attached = PART_LOAD; push(); expect(T("...and is caught at the LOAD step"), U.cal_step == 2 && U.cal_warn == 4);
        dt_build_model(); expect(T("...with REDO OPEN offered"), !strcmp(M.keys[2], "REDO OPEN"));
      }
      keyl("BACK");
      CALSTART(); attached = PART_OPEN; push(); attached = PART_LOAD; push(); dt_build_model();
      expect(T("LOAD at the SHORT step caught"), U.cal_warn == 3);
      keyl("BACK");
      CALSTART(); attached = PART_OPEN; push(); push(); expect(T("OPEN left on at the SHORT step caught"), U.cal_warn == 1);
      keyl("BACK");
      CALSTART(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); push();
      expect(T("SHORT left on at the LOAD step caught"), U.cal_warn == 2);
      attached = PART_OPEN; push(); expect(T("OPEN at the LOAD step caught"), U.cal_warn == 1);
      keyl("BACK");
#undef T
#undef CALSTART
    }
  }
  real_h4 = 0; load_scale = 1.0;
  dt_go(V_CAL_SETUP, 1); dt_select(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  dt_go(V_CAL_SETUP, 0); dt_select(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  dt_go(V_CAL_SETUP, 2); dt_select(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();

  printf("3d. Main menu notes line up with their entries\n");
  for (int i = 0; i < M_COUNT; i++) {
    dt_go(V_MENU, i); dt_build_model();
    if (!M.note) { expect("every menu entry has a note", 0); break; }
  }
  dt_go(V_MENU, M_ADV); dt_build_model(); expect("Advanced's note names the charts", M.note && strstr(M.note, "Smith"));
  dt_go(V_MENU, M_SWR); dt_build_model(); expect("SWR Chart's note is about SWR across the band", M.note && strstr(M.note, "SWR across the band"));
  for (int i = 0; i < A_COUNT; i++) {
    dt_go(V_ADV, i); dt_build_model();
    if (!M.note) { expect("every Advanced entry has a note", 0); break; }
  }
  dt_go(V_ADV, A_COAXT); dt_build_model(); expect("Coax Test's note is about Z0", M.note && strstr(M.note, "Z0"));
  dt_go(V_MENU, M_SETTINGS); dt_build_model(); expect("Settings' note is about settings", M.note && strstr(M.note, "Theme"));

  printf("4. Antenna Check: 20m dipole resonant at 14.050 MHz\n");
  attached = PART_ANTENNA;
  dt_go(V_MENU, M_CHECK); dt_band = -1; push(); expect_view(V_GROUPS, 0);
  push(); expect_view(V_BANDS, 0);
  for (int i = 0; i < 5; i++) jog(1);
  expect_view(V_BANDS, 5); shot("bands_hf");
  push(); expect_view(V_CHECK, -1); expect("20m selected", dt_band == 5);
  expect("HF ALL calibration loaded", (cal_status & CALSTAT_APPLY) && cal_frequency0 == 1500000);
  loop_once(); dt_build_model();
  expect("dip near 14.050 MHz", fabs((double)M.f_dip - 14.05e6) < 5e3);
  expect("SWR 1.20", fabs(M.swr - 1.20f) < 0.02f);
  expect("trim hint is SHORTEN (dip below target)", M.f_dip < M.target);
  shot("check_20m");
  freq_t t0 = dt_target_freq; jog(-1); expect("rolling the wheel up moves the target up (issue #315)", dt_target_freq > t0);
  { freq_t t1 = dt_target_freq; jog(1); expect("and rolling it down moves it down", dt_target_freq < t1); jog(-1); }
  printf("4a. Typing the TARGET (issue #68)\n");
  tap(160, DT_CHECK_TARGET_Y + 10); dt_build_model();
  expect("tapping TARGET opens the number pad, titled for it", U.view == V_KEYPAD && U.kp_target && !strcmp(M.title, "ENTER TARGET") && !U.kp[0]);
  expect("keys: BACK, RESET, kHz, MHz", !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[1], "RESET") && !strcmp(M.keys[2], "kHz") && !strcmp(M.keys[3], "MHz"));
  expect("the opening tap typed nothing", !U.kp[0]);
  { const char *t = "14.2"; for (; *t; t++) { char c = *t; int done = 0;
      for (int ky = DT_KP_Y; ky < DT_KP_Y + 4 * DT_KP_ROW_H && !done; ky += DT_KP_ROW_H)
        for (int kx = 20; kx < 320 && !done; kx += 106) if (dt_kp_key_at(kx, ky + 30) == c) { tap(kx, ky + 30); done = 1; } } }
  expect("typed 14.2", !strcmp(U.kp, "14.2"));
  dt_build_model(); dt_render(); expect("keypad_target fits its display list", !dt_gfx_overflow()); shot("keypad_target");
  keyl("MHz"); expect("MHz: back in Antenna Check with the target at 14.200", U.view == V_CHECK && dt_target_freq == 14200000);
  loop_once(); dt_build_model();
  expect("the screen shows it, and the hint still says SHORTEN", M.target == 14200000 && M.f_dip < M.target);
  tap(160, DT_CHECK_TARGET_Y + 10); strcpy(U.kp, "14150"); keyl("kHz");
  expect("kHz: 14150 kHz is 14.150 MHz", U.view == V_CHECK && dt_target_freq == 14150000);
#ifdef DT_CUSTOM_RANGE
  // DT-2.0 on the H4: a frequency outside the sweep is no longer refused (section 23). One the unit cannot reach is.
  tap(160, DT_CHECK_TARGET_Y + 10); strcpy(U.kp, "3000"); keyl("MHz"); dt_build_model();
  expect("a frequency the H4 cannot reach is refused, with a reason", U.view == V_KEYPAD && U.kp_err && M.kp_err && !strcmp(M.kp_err, "Too high for the H4") && dt_target_freq == 14150000);
#else
  tap(160, DT_CHECK_TARGET_Y + 10); strcpy(U.kp, "7.1"); keyl("MHz"); dt_build_model();
  expect("a frequency outside the sweep is refused, with a reason", U.view == V_KEYPAD && U.kp_err && M.kp_err && dt_target_freq == 14150000);
#endif
  dt_render(); shot("keypad_target_error");
  keyl("BACK"); expect("BACK leaves the target unchanged", U.view == V_CHECK && dt_target_freq == 14150000);
  tap(160, DT_CHECK_TARGET_Y + 10); keyl("MHz"); expect("nothing typed, MHz: back unchanged", U.view == V_CHECK && dt_target_freq == 14150000);
  tap(160, DT_CHECK_TARGET_Y + 10); long_push(); expect("holding the push in the number pad goes back to Antenna Check", U.view == V_CHECK && dt_target_freq == 14150000);
  tap(160, DT_CHECK_TARGET_Y + 10); keyl("RESET"); expect("RESET: back to the mode center", U.view == V_CHECK && dt_target_freq == 14175000);
  jog(-1); tap(160, DT_CHECK_TARGET_Y + 10); keyl("RESET"); expect("RESET after a jog nudge too", dt_target_freq == 14175000);
  dt_build_model(); expect("MODE starts as BAND", M.mode && !strcmp(M.mode, "BAND"));
  tap(160, DT_CHECK_MODE_Y + 10); dt_build_model();
  expect("tap MODE -> CW", dt_mode == DT_MODE_CW && dt_target_freq == 14035000 && M.mode && !strcmp(M.mode, "CW"));
  tap(160, DT_CHECK_MODE_Y + 10); dt_build_model();
  expect("tap MODE -> DIGITAL", dt_mode == DT_MODE_DIGI && dt_target_freq == 14082500);
  tap(160, DT_CHECK_MODE_Y + 10); dt_build_model();
  expect("tap MODE -> SSB", dt_mode == DT_MODE_SSB && dt_target_freq == 14250000 && M.mode && !strcmp(M.mode, "SSB"));
  jog(-1); tap(160, DT_CHECK_TARGET_Y + 10); keyl("RESET"); expect("RESET snaps back to SSB center", U.view == V_CHECK && dt_target_freq == 14250000);
  push(); dt_build_model();
  expect("jog push -> AM, stays in Antenna Check", U.view == V_CHECK && dt_mode == DT_MODE_AM && M.mode && !strcmp(M.mode, "AM"));
  shot("check_mode_am");
  dt_mode = DT_MODE_BAND; dt_mode_apply();
  dt_build_model(); expect("keys: MENU, down, BAND, up, SAVE", !strcmp(M.keys[0], "MENU") && !strcmp(M.keys[1], DT_KEY_DOWN) && !strcmp(M.keys[2], "BAND") &&
         !strcmp(M.keys[3], DT_KEY_UP) && !strcmp(M.keys[4], "SAVE"));
  printf("4a. Band up / down\n");
  int writes0 = config_saves;
  keyl(DT_KEY_UP); expect("BAND up: 20m -> 17m", U.view == V_CHECK && dt_band == 6 && frequency0 == 18018000);
  expect("target follows the band", dt_target_freq == 18118000);
  keyl(DT_KEY_UP); keyl(DT_KEY_UP); expect("up twice more: 12m", dt_band == 8);
  expect("no flash write while stepping", config_saves == writes0);
  for (int i = 0; i < 20; i++) loop_once();
  expect("remembered once it settles: one write", DT_CFG_BAND == 9 && config_saves == writes0 + 1);
  keyl(DT_KEY_DOWN); keyl(DT_KEY_DOWN); keyl(DT_KEY_DOWN); keyl(DT_KEY_DOWN); expect("down four: 30m", dt_band == 4);
  dt_select_band(9); dt_band = 9; keyl(DT_KEY_UP); expect("10m steps up to 6m (VHF/UHF cal)", dt_band == 10);
  dt_select_band(0); dt_band = 0; keyl(DT_KEY_DOWN); expect("160m is the bottom: stays", dt_band == 0);
  dt_select_band(18); dt_band = 18; keyl(DT_KEY_DOWN); expect("LoRa 915 steps down to LoRa 868, not 33cm", dt_band == 17);
  dt_select_band(19); dt_band = 19; keyl(DT_KEY_UP); expect("Airband up: MURS (services by frequency)", dt_band == 20);
  dt_select_band(23); dt_band = 23; keyl(DT_KEY_UP); expect("CB up: Airband", dt_band == 19);
  dt_select_band(14); dt_band = 14; keyl(DT_KEY_UP); loop_once(); dt_build_model();
  expect("33cm up opens uncalibrated 23cm anyway", U.view == V_CHECK && dt_band == 15 && frequency0 == 1210000000U);
  expect("...showing NO CAL and the CAL key", M.cal == 0 && M.uncal && !strcmp(M.keys[4], "CAL") && !M.stars); shot("check_step_nocal");
  keyl(DT_KEY_DOWN); loop_once(); dt_build_model(); expect("back down to 33cm: calibrated again", dt_band == 14 && M.cal == 1 && !M.uncal);
  keyl("MENU"); expect_view(V_MENU, M_CHECK);
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();

  printf("4g. A band step is not analysed with the old band's sweep\n");
  expect("20m swept and analysed", U.have && dt_band == 5);
  // One firmware pass: the 20m sweep completes, the band steps up in ui_process(), and
  // draw_all() runs before any 17m sweep (main.c: sweep, ui_process, draw_all)
  dt_sweep_fresh = true; dt_band_step(1); dt_ui_draw(REDRAW_PLOT);
  expect("17m shows no result from the 20m sweep", dt_band == 6 && !U.have);
  loop_once(); expect("17m's own sweep is analysed", U.have && U.res.f_dip >= frequency0 && U.res.f_dip <= frequency1);
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();

  printf("4f. Target SWR is the big number, best SWR in its own row\n");
  dt_build_model();
  expect("big number is the SWR at the 14.175 target, worse than the dip", M.t_swr > M.swr + 0.1f && fabsf(M.swr - 1.20f) < 0.02f);
  expect("stars rate the target SWR", M.stars == dt_stars(M.t_swr) && M.stars < 5);
  dt_target_freq = 14050000; dt_build_model();
  expect("target on the dip: big number 1.20, 5 stars", fabsf(M.t_swr - 1.20f) < 0.03f && M.stars == 5);
  dt_render(); shot("check_target_on_dip");
  res[0] = (typeof(res[0])){13.70e6, 50, 12}; loop_once(); dt_build_model();
  expect("dip below the sweep: flagged, target SWR still shown", (M.flags & DTM_DIP_BELOW) && M.t_swr > M.swr);
  shot("check_dip_below");
  res[0] = (typeof(res[0])){14.05e6, 60, 12}; dt_target_freq = 14175000; loop_once();
  expect("star scale", dt_stars(1.0f) == 5 && dt_stars(1.21f) == 4 && dt_stars(1.5f) == 4 && dt_stars(1.9f) == 3 &&
         dt_stars(2.4f) == 2 && dt_stars(2.9f) == 1 && dt_stars(3.1f) == 0 && dt_stars(INFINITY) == 0 && dt_stars(NAN) == 0);
  printf("4b. Save and compare\n");
  for (unsigned i = 0; i < DT_RESULTS_SIZE / 2; i++) fake_flash[i] = (uint16_t)(i * 2654435761u >> 7);   // old cal leftovers
  expect("leftover flash reads as nothing saved", dt_saved_count() == 0);
  flash_writes = 0;
  dt_build_model(); expect("the last key is SAVE", !strcmp(M.keys[4], "SAVE"));
  keyl("SAVE"); expect_view(V_SAVED, 0); expect("one result saved", dt_saved_count() == 1 && flash_writes == 1);
  expect("saved SWR 1.20 at 14.050", DT_SAVED_AREA[0].swr100 == 120 && fabs((double)DT_SAVED_AREA[0].f_dip - 14.05e6) < 5e3);
  expect("saved on 20m with a full curve", DT_SAVED_AREA[0].band == 5 && DT_SAVED_AREA[0].curve_n == DT_CURVE_MAX);
  dt_build_model(); expect("list row reads #1 20m", !strcmp(M.items[0].label, "#1  20m") && !strcmp(M.items[0].value, "1.20 \x80 14.050"));
  expect("saved row gets 5 stars at 1.20", M.items[0].stars == 5);
  shot("saved_list");
  push(); expect_view(V_CHECK, -1); expect("COMPARE draws #1", U.cmp_seq == 1);
  res[0] = (typeof(res[0])){14.20e6, 52, 12}; loop_once();          // trimmed: dip moves up
  dt_build_model(); expect("compare title and saved curve", !strcmp(M.title, "COMPARE #1") && M.ref_curve && M.ref_n == DT_CURVE_MAX);
  expect("the BAND key is CLEAR while comparing", !strcmp(M.keys[2], "CLEAR"));
  shot("check_compare");
  keyl("CLEAR"); dt_build_model(); expect("CLEAR removes it", !U.cmp_seq && !M.ref_curve && !strcmp(M.keys[2], "BAND"));
  for (int i = 0; i < 10; i++) { dt_go(V_CHECK, 0); keyl("SAVE"); }
  expect("only the newest 10 are kept", dt_saved_count() == 10 && DT_SAVED_AREA[0].seq == 2 && DT_SAVED_AREA[9].seq == 11);
  expect("new save is selected", U.view == V_SAVED && U.sel == 9);
  keyl("DELETE"); expect("DELETE asks first", U.del_armed && dt_saved_count() == 10);
  dt_build_model(); expect("key reads CONFIRM", !strcmp(M.keys[1], "CONFIRM"));
  keyl("CONFIRM"); expect("second press deletes #11", dt_saved_count() == 9 && DT_SAVED_AREA[8].seq == 10 && U.sel == 8);
  keyl("DELETE"); jog(-1); expect("moving disarms DELETE", !U.del_armed);
  dt_go(V_SAVED, 0); push(); dt_build_model(); expect("compare from the list", U.view == V_CHECK && U.cmp_seq == 2 && M.ref_curve);
  keyl(DT_KEY_UP); expect("BAND up clears the compare", U.view == V_CHECK && dt_band == 6 && !U.cmp_seq);
  dt_select_band(5); dt_band = 5; dt_go(V_MENU, M_SAVED); push(); expect_view(V_SAVED, 8);
  dt_build_model(); expect("menu shows the count", 1);
  dt_go(V_MENU, 0); dt_build_model(); expect("menu says 9 saved", !strcmp(M.items[M_SAVED].value, "9 saved"));
  long_push(); res[0] = (typeof(res[0])){14.05e6, 60, 12}; dt_go(V_CHECK, 0); loop_once();

  printf("4d. Calibration spike repair\n");
  cal_sweep_points = 201;
  for (int k = 0; k < 3; k++) for (int i = 0; i < 201; i++) {
    current_props._cal_data[k][i][0] = 0.1f * k + 0.0005f * i; current_props._cal_data[k][i][1] = -0.05f + 0.0002f * i; }
  current_props._cal_data[0][119][0] = 0.45f; current_props._cal_data[1][120][0] = -0.9f; current_props._cal_data[1][120][1] = -0.2f;
  current_props._cal_data[2][121][0] = 1.45f; current_props._cal_data[2][122][0] = 1.30f;
  int fixed = dt_cal_repair();
  expect("4 spiked points repaired, nothing else", fixed == 4);
  expect("repaired values sit on the line", fabsf(current_props._cal_data[0][119][0] - 0.0005f * 119) < 1e-4f &&
         fabsf(current_props._cal_data[2][122][0] - (0.2f + 0.0005f * 122)) < 1e-4f);
  for (int i = 0; i < 201; i++) current_props._cal_data[0][i][0] = (i < 100 ? 0.0f : 0.02f);   // a real small step stays
  expect("a small real step is left alone", dt_cal_repair() == 0);

  printf("4c. Tune mode\n");
  dt_go(V_MENU, M_TUNE); push();
  expect_view(V_TUNE, 0);
  expect("starts at the dip, 10 kHz steps", U.tune_f == 14050000 && dt_tune_steps[U.tune_step] == 10000);
  expect("one-frequency sweep", frequency0 == 14050000 && frequency1 == 14050000 && sweep_points == SWEEP_POINTS_MIN);
  loop_once(); dt_build_model();
  expect("live SWR, R and X", U.tune_have && fabsf(U.tune_swr - 1.20f) < 0.03f && fabsf(U.tune_r - 60.0f) < 1.5f && fabsf(U.tune_x) < 3.0f);
  expect("best seen starts at the reading", fabsf(U.tune_best - U.tune_swr) < 1e-4f);
  expect("1.20 in Tune Mode earns 5 stars", M.stars == 5);
  shot("tune");
  jog(-1); expect("wheel up: 10 kHz up, and best restarts", U.tune_f == 14060000 && frequency0 == 14060000 && fabsf(U.tune_best - U.tune_swr) < 1e-4f);
  loop_once(); dt_build_model(); expect("above resonance reads inductive", U.tune_x > 0 && !strcmp(M.keys[2], "\x81"));
  push(); expect("jog push changes the step to 100 kHz", dt_tune_steps[U.tune_step] == 100000);
  keyl("\x81"); expect("- key steps down", U.tune_f == 13960000);
  loop_once(); expect("below resonance reads capacitive", U.tune_x < 0);
  shot("tune_capacitive");
  keyl("STEP"); keyl("STEP"); keyl("STEP"); keyl("STEP"); expect("STEP wraps round to 10 kHz", dt_tune_steps[U.tune_step] == 10000);
  U.tune_f = 600000000; dt_tune_apply(); loop_once(); dt_build_model();
  expect("no calibration at 600 MHz: warned", U.tune_cal < 0 && M.uncal);
#ifdef DT_TUNE_UNCAL
  expect("and the calibration of another range is no longer applied there (#165, #147)", !(cal_status & CALSTAT_APPLY));
#endif
  shot("tune_uncal");
  U.tune_f = 14050000; dt_tune_apply(); loop_once();
  expect("back at 14.050 MHz: SWR 1.20", U.tune_have && fabsf(U.tune_swr - 1.20f) < 0.03f);
#ifdef DT_TUNE_UNCAL
  expect("and its own calibration is applied again", U.tune_cal >= 0 && (cal_status & CALSTAT_APPLY));
#endif
  // One firmware pass: the 14.050 sweep completes, the jog steps to 14.150 in ui_process(),
  // and draw_all() runs before the 14.150 sweep
  dt_sweep_fresh = true; U.tune_f = 14150000; dt_tune_apply(); dt_ui_draw(REDRAW_PLOT);
  expect("14.150 MHz is not given the 14.050 reading", !U.tune_have && U.tune_best == 0);
  loop_once(); expect("its own reading follows (SWR 1.30), and best is that reading, not 1.20",
                      U.tune_have && U.tune_swr > 1.25f && fabsf(U.tune_best - U.tune_swr) < 1e-4f);
  U.tune_f = 600000000; dt_tune_apply(); loop_once();
  printf("4e. Typing a frequency\n");
  keyl("FREQ"); expect_view(V_KEYPAD, 0);
  dt_build_model(); expect("Tune's number pad: its own title, no RESET key", !U.kp_target && !strcmp(M.title, "ENTER FREQUENCY") && !M.keys[3]);
  expect("still sweeping one frequency (Tune Mode kept)", sweep_points == SWEEP_POINTS_MIN);
  { const char *t = "14.0744"; for (; *t; t++) { char c = *t; int done = 0;
      for (int ky = DT_KP_Y; ky < DT_KP_Y + 4 * DT_KP_ROW_H && !done; ky += DT_KP_ROW_H)
        for (int kx = 20; kx < 320 && !done; kx += 106) if (dt_kp_key_at(kx, ky + 30) == c) { tap(kx, ky + 30); done = 1; } } }
  expect("typed text", !strcmp(U.kp, "14.0744"));
  tap(266, DT_KP_Y + 3 * DT_KP_ROW_H + 30); expect("backspace", !strcmp(U.kp, "14.074"));
  tap(20, DT_KP_Y + 3 * DT_KP_ROW_H + 30); expect("only one decimal point", !strcmp(U.kp, "14.074"));
  dt_build_model(); shot("keypad");
  keyl("MHz"); expect_view(V_TUNE, 0);
  expect("MHz: 14.074 MHz", U.tune_f == 14074000 && frequency0 == 14074000);
  expect("step kept at 10 kHz", dt_tune_steps[U.tune_step] == 10000);
  loop_once(); expect("measures there", U.tune_have && U.tune_cal >= 0);
  tap(160, DT_STATUS_H + 100 + 10); expect_view(V_KEYPAD, 0);
  expect("the tap on the frequency types nothing (#292)", U.kp[0] == 0);
  keyl("BACK"); tap(290, DT_STATUS_H + 100 + 25); expect_view(V_KEYPAD, 0);
  expect("not on the right of it either (the 3 key is under it)", U.kp[0] == 0);
  strcpy(U.kp, "7150"); keyl("kHz"); expect("kHz: 7.150 MHz", U.view == V_TUNE && U.tune_f == 7150000);
  keyl("FREQ"); strcpy(U.kp, "5"); keyl("kHz"); dt_build_model();
  expect("5 kHz refused with a reason", U.view == V_KEYPAD && U.kp_err && M.kp_err && U.tune_f == 7150000); shot("keypad_error");
  strcpy(U.kp, "9000"); keyl("MHz"); expect("9 GHz refused", U.view == V_KEYPAD && U.kp_err);
  strcpy(U.kp, "0.05"); keyl("MHz"); expect("0.05 MHz = 50 kHz, step shrinks to fit", U.tune_f == 50000 && dt_tune_steps[U.tune_step] <= 5000);
  keyl("FREQ"); keyl("BACK"); expect("BACK leaves it unchanged", U.view == V_TUNE && U.tune_f == 50000);
  keyl("FREQ"); strcpy(U.kp, "146.52"); push(); expect("jog push enters MHz", U.view == V_TUNE && U.tune_f == 146520000);
  keyl("FREQ"); long_push(); expect("long press backs out to Tune", U.view == V_TUNE);
  keyl("MENU"); expect_view(V_MENU, M_TUNE);
  expect("leaving restores the 20m sweep", sweep_points == SWEEP_POINTS_MAX && frequency0 == 13825000 && frequency1 == 14525000);
  dt_go(V_CHECK, 0); loop_once();

  printf("5. A perfect match no longer flashes the easter egg\n");
  res[0] = (typeof(res[0])){14.12e6, 50, 12}; loop_once(); loop_once();
  dt_build_model(); expect("no DUDE APPROVED on Antenna Check", !M.stamp);
  { uint8_t v = U.view, s = U.sel;
    dt_go(V_ABOUT, 0);
    for (int i = 0; i < 4; i++) tap(160, 300);
    dt_build_model(); expect("About: 4 taps, nothing yet", !M.stamp);
    tap(160, 300); dt_build_model(); dt_render(); shot("about_stamp");
    expect("About: 5 taps show DUDE APPROVED", M.stamp && !dt_gfx_overflow());
    dt_go(V_SETTINGS, 0); dt_go(V_ABOUT, 0); dt_build_model();
    expect("leaving resets it", !M.stamp);
    dt_go(v, s); loop_once(); }

  printf("6. Nothing connected and a dummy load\n");
  attached = PART_NOTHING; loop_once(); dt_build_model(); expect("open detected", M.flags & DTM_OPEN); shot("check_open");
  attached = PART_LOAD; loop_once(); dt_build_model(); expect("flat response detected", M.flags & DTM_FLAT);
  expect("dummy load does not earn the stamp", !M.stamp);
  printf("6b. No load through a calibration that isn't perfect (#170)\n");
  attached = PART_NOTHING; stray_k = sweep_points; stray_g = 0.984;   // the last point under 0.99, as on MURS on a real H4
  loop_once(); dt_build_model(); expect("one stray point under 0.99: still No load", M.flags & DTM_OPEN);
  stray_k = 5; stray_g = 0.987;                                       // a fifth of them, as on 70cm in #170
  loop_once(); dt_build_model(); expect("a fifth of the points just under 0.99: No load", M.flags & DTM_OPEN);
  stray_k = 0; nothing_g = 0.93;                                      // every point, as LoRa 433 on a real H4's factory calibration
  loop_once(); dt_build_model(); expect("every point at 0.93 (SWR 28): HI, steadily, as before", !(M.flags & DTM_OPEN) && M.swr > 20);
  nothing_g = 1;
  { dt_result_t r; int b0 = dt_band, hi = 0;                          // the analysis alone: drawing edges past 10:1 needs #136
    attached = PART_ANTENNA; res[0] = (typeof(res[0])){14.2e6, 50, 1000};   // a magnetic loop: narrow and deep
    sim_sweep(); dt_analyze(&r);
    for (int i = 0; i < sweep_points; i++) hi += hypotf(measured[0][i][0], measured[0][i][1]) > 0.99f;
    expect("magnetic loop: most points over 0.99, and its dip is still found", frequency0 < 14.2e6 && frequency1 > 14.2e6
           && hi > sweep_points / 2 && !(r.flags & DTM_OPEN) && fabs((double)r.f_dip - 14.2e6) < 10e3);
    res[0] = (typeof(res[0])){14.05e6, 60, 12};                       // the 20m dipole, seen on 17m
    dt_select_band(6); sim_sweep(); dt_analyze(&r);
    expect("20m dipole on 17m: HI with its dip below the band, not No load", !(r.flags & DTM_OPEN) && r.swr > 10 && (r.flags & DTM_DIP_BELOW));
    dt_select_band(b0); dt_band = b0; }
#ifdef DT_ADVICE_GATE
  printf("6c. A best SWR that is still HI gives no trim advice (#324)\n");
  attached = PART_ANTENNA; res[0] = (typeof(res[0])){14.2e6, 1400, 12};   // resonant in the band, but 28:1 at best
  loop_once(); dt_build_model(); dt_render();
  expect("a dip in the band whose best SWR is 10 or more, and not flat (the case that said ON TARGET)",
         (M.flags & DTM_VALID) && !(M.flags & (DTM_OPEN | DTM_FLAT | DTM_DIP_BELOW | DTM_DIP_ABOVE)) && M.swr >= 10.0f);
  expect("it fits", !dt_gfx_overflow()); shot("check_high_no_dip");
#endif
  attached = PART_ANTENNA; res[0] = (typeof(res[0])){14.05e6, 60, 12};

  printf("7. Multi-band scan: fan dipole on 40/20/15m\n");
  n_res = 3; res[0] = (typeof(res[0])){7.10e6, 55, 14}; res[1] = (typeof(res[1])){14.20e6, 65, 14}; res[2] = (typeof(res[2])){21.30e6, 70, 14};
  dt_go(V_MENU, M_MULTI); push(); expect_view(V_MULTI, 0);
  expect("10 HF bands scanned", U.multi_n == 10 && U.multi_state[0] == 1 && U.multi_state[9] == 1);
  expect("40m best near 7.10", fabs((double)U.multi_f[3] - 7.10e6) < 30e3 && U.multi_swr[3] < 1.5f);
  expect("20m best near 14.20", fabs((double)U.multi_f[5] - 14.20e6) < 30e3);
  expect("15m best at the true dip 21.252 (other elements pull it down)", fabs((double)U.multi_f[7] - 21.252e6) < 15e3);
  expect("back on 20m after the scan", dt_band == 5 && frequency0 == 13825000);
  dt_build_model();
  expect("40m row has stars, a band with no dip has none", M.items[3].stars >= 4 && !M.items[0].stars && !strcmp(M.items[0].value, "HIGH"));
  shot("multi_hf");
  keyl("GROUP"); expect("GROUP -> VHF/UHF, 2m etc scanned with slot 1", U.multi_group == 1 && U.multi_state[1] == 1);
  shot("multi_vhf");
  keyl("GROUP"); keyl("GROUP"); keyl("GROUP"); expect("GROUP wraps to HF", U.multi_group == 0);
  row(3, DT_LIST_ROW_H); expect_view(V_CHECK, -1); expect("tapping 40m opens it", dt_band == 3);
  n_res = 1; res[0] = (typeof(res[0])){14.05e6, 60, 12};

  printf("8. A band with no calibration goes to calibration\n");
  keyl("BAND"); expect_view(V_GROUPS, 0); jog(1); jog(1); push();       // LoRa / ISM
  expect_view(V_BANDS, 0); push();                                 // LoRa 433: VHF/UHF cal covers 433
  expect_view(V_CHECK, -1); expect("LoRa 433 uses VHF/UHF slot", dt_band == 16);
  keyl("BAND"); jog(1); jog(1); jog(1); push(); expect_view(V_BANDS, 0);  // Other services
  push(); expect_view(V_CHECK, -1); expect("Airband 118-137 inside VHF/UHF cal", dt_band == 19);
  // wipe VHF slot: Airband now has no calibration
  slot_used[1] = false;
  keyl("BAND"); jog(1); jog(1); jog(1); push(); push();
  expect_view(V_CAL_SETUP, 1); shot("nocal_to_setup");
  slot_used[1] = true;

  printf("8d. BACK from the main menu opens Antenna Check on its band, swept as that band\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  dt_go(V_CAL_SETUP, 1); dt_select();                       // Calibrate VHF/UHF: sweeps 45-475 MHz
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
  expect_view(V_CAL_DONE, -1);
  keyl("MENU"); long_push();
  expect("after calibrating VHF/UHF, BACK opens 20m sweeping 20m", U.view == V_CHECK && dt_band == 5 && frequency0 == 13825000);
  slot_used[1] = false; dt_open_band(19); expect_view(V_CAL_SETUP, 1);   // Airband without its calibration
  keyl("MENU"); long_push();
  expect("Airband sent to Calibrate, then BACK: Airband sweeping Airband", U.view == V_CHECK && dt_band == 19 && frequency0 == 108500000);
  slot_used[1] = true;

  printf("8e. BACK out of a calibration part-way: the saved calibration is in use again\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  expect("20m calibrated before", (cal_status & CALSTAT_APPLY) && cal_frequency0 == 1500000);
  dt_go(V_CAL_SETUP, 0); dt_select();                       // Calibrate HF ALL
  attached = PART_OPEN; push(); attached = PART_ANTENNA;
  expect("mid-calibration: none in use", U.view == V_CAL_STEP && !(cal_status & CALSTAT_APPLY));
  keyl("BACK");
  expect("BACK: the saved HF ALL is loaded again", U.view == V_CAL_SETUP && (cal_status & CALSTAT_APPLY) && cal_frequency0 == 1500000);
  keyl("MENU"); dt_build_model();
  expect("the menu says OK, not NEEDED", U.view == V_MENU && !strcmp(M.items[M_CAL].value, "OK"));

  printf("8b. CB and 23cm presets\n");
  dt_go(V_GROUPS, 3); push(); for (int i = 0; i < 4; i++) jog(1);
  expect_view(V_BANDS, 4); push(); expect("CB opens with the HF ALL calibration", U.view == V_CHECK && dt_band == 23 && cal_frequency0 == 1500000);
  dt_go(V_GROUPS, 1); push(); for (int i = 0; i < 5; i++) jog(1);
  expect_view(V_BANDS, 5); push(); expect("23cm has no preset cal: goes to This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_SEL_BAND);
  push(); expect("23cm cal sweeps 1210-1330 MHz", frequency0 == 1210000000U && frequency1 == 1330000000U);
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  expect("23cm calibrated into a band slot", U.view == V_CAL_DONE && dt_band_cal_slot(15) >= 3);
  attached = PART_ANTENNA; push(); expect("then Antenna Check on 23cm", U.view == V_CHECK && dt_band == 15);
  shot("check_23cm");

  printf("8c. Power-on returns to the last band\n");
  dt_go(V_GROUPS, 0); push(); for (int i = 0; i < 3; i++) jog(1); push();     // 40m
  expect("40m chosen and remembered", dt_band == 3 && DT_CFG_BAND == 4);
  memset(&U, 0, sizeof U); dt_band = -1; frequency0 = 50000; frequency1 = 900000000;  // power cycle
  dt_ui_start(); loop_once();
  expect("powers up in Antenna Check on 40m", U.view == V_CHECK && dt_band == 3 && frequency0 == 6850000);
  shot("poweron_40m");
  { properties_t keep = slots[0];
    slot_used[0] = false; memset(&U, 0, sizeof U); dt_band = -1;
    dt_ui_start(); loop_once(); dt_build_model();
    expect("if that calibration is gone, the HF starter fills in and 40m still opens", U.view == V_CHECK && dt_band == 3 && slots[0]._reserved == DT_CAL_STARTER && M.cal == 2);
    slots[0] = keep; slot_used[0] = true; dt_select_band(3); }

  printf("9. Not calibrated warning on Antenna Check\n");
  cal_status = 0; dt_go(V_CHECK, 0); loop_once(); dt_build_model();
  expect("uncal flag and CAL key", M.uncal && !strcmp(M.keys[4], "CAL")); shot("check_uncal");
  keyl("CAL"); expect_view(V_CAL_SETUP, -1);
  long_push(); expect_view(V_MENU, M_CAL);

  printf("10. Settings\n");
  dt_go(V_MENU, M_SETTINGS); push(); expect_view(V_SETTINGS, 0); shot("settings");
  int saves = config_saves; push(); expect("theme changed and saved", DT_CFG_THEME == 1 && config_saves > saves);
  for (int i = 0; i < 4; i++) push();
  expect("theme cycles back", DT_CFG_THEME == 0);
  jog(1); push(); expect("brightness 70 -> 75", config._brightness == 75 && brightness_set == 75);
  push(); push(); expect("brightness 100 -> 25 wraps", config._brightness == 25); push(); push(); push();
  jog(1); push(); expect("screen flipped", rotation == DT_ROT_PORTRAIT_ALT);
  jog(1); expect("flipped screen: same wheel turn now moves up", U.sel == S_SCREEN - 1);
  jog(-1); expect("and back down", U.sel == S_SCREEN);
  push(); expect("screen back", rotation == DT_ROT_PORTRAIT);
  jog(1); push(); expect("jog reversed", DT_CFG_FLAGS & DT_FLAG_JOG_REV);
  jog(1); expect("reversed jog moves up instead", U.sel == S_JOG - 1);
  jog(-1); push(); expect("jog normal again", !(DT_CFG_FLAGS & DT_FLAG_JOG_REV));
  jog(1); push(); expect("touch calibration ran and portrait restored", touch_cal_runs == 1 && rotation == DT_ROT_PORTRAIT);
  expect("and it ran in landscape", touch_cal_rotation != DT_ROT_PORTRAIT && touch_cal_rotation != DT_ROT_PORTRAIT_ALT);
  // issue #19: started by tapping its row, it must wait for that finger to lift before it asks for its first point
  row(S_TOUCH, list_row_h());
  expect("touch calibration by a tap starts only once the finger is up", touch_cal_runs == 2 && touch_cal_finger_down == 0 && U.view == V_SETTINGS && U.sel == S_TOUCH);
  jog(1); expect("the jog still works after it (nothing left waiting for a release)", U.sel == S_TOUCH + 1); jog(-1);
  // a long list is drawn with tighter rows: a tap must land on the row it is over, all the way down
  { int rh = list_row_h(), wrong = 0;
    expect("the Settings list is long enough to be tightened", rh < DT_LIST_ROW_H);
    row(S_ABOUT, rh); expect_view(V_ABOUT, -1); long_push(); expect_view(V_SETTINGS, S_ABOUT);
    int itu0 = dt_itu; row(S_ITU, rh); if (U.sel != S_ITU || dt_itu == itu0) wrong++;
    while (dt_itu != itu0) row(S_ITU, rh);
    expect("tapping ITU region changes the ITU region, not the row above", !wrong && !(DT_CFG_FLAGS & DT_FLAG_Z75));
    dt_go(V_SETTINGS, S_TOUCH); }
  jog(1); expect_view(V_SETTINGS, S_REF); dt_build_model(); expect("Reference 50 ohm", !strcmp(M.items[S_REF].value, "50 " OHM));
  push(); dt_build_model(); expect("Reference 75 ohm", (DT_CFG_FLAGS & DT_FLAG_Z75) && !strcmp(M.items[S_REF].value, "75 " OHM) && M.z75);
  push(); expect("back to 50 ohm", !(DT_CFG_FLAGS & DT_FLAG_Z75));
  jog(1); expect_view(V_SETTINGS, S_ITU); dt_build_model(); expect("ITU starts Region 2", dt_itu == DT_ITU_R2 && !strcmp(M.items[S_ITU].value, "Region 2"));
  push(); dt_build_model(); expect("ITU -> Region 3", dt_itu == DT_ITU_R3 && dt_band_hi(3) == 7200000 && !strcmp(M.items[S_ITU].value, "Region 3"));
  push(); dt_build_model(); expect("ITU -> Region 1", dt_itu == DT_ITU_R1 && dt_band_hi(1) == 3800000 && dt_band_lo(0) == 1810000);
  { dt_mode = DT_MODE_SSB; dt_select_band(5); expect("R1 20m SSB midpoint", dt_target_freq == 14231000); }
  { int keep = dt_band, km = dt_mode;
    expect("band 2 is 60m", !strcmp(dt_bands[2].name, "60m"));
    expect("Region 1 60m: 5.2585-5.4065 MHz (the UK segments)", dt_band_lo(2) == 5258500 && dt_band_hi(2) == 5406500);
    dt_select_band(2); dt_band = 2; dt_mode = DT_MODE_BAND; dt_mode_apply();
    expect("...swept 5.1845-5.4805, BAND target its centre 5.3325", frequency0 == 5184500 && frequency1 == 5480500 && dt_target_freq == 5332500);
    dt_mode = DT_MODE_CW; dt_mode_apply(); expect("...CW target unchanged at 5.3605", dt_target_freq == 5360500);
    dt_select_band(keep); dt_band = keep; dt_mode = km; dt_mode_apply(); }
  push(); dt_build_model(); expect("ITU wraps to Region 2", dt_itu == DT_ITU_R2 && dt_band_hi(3) == 7300000);
  { dt_mode = DT_MODE_SSB; dt_select_band(5); expect("R2 20m SSB midpoint", dt_target_freq == 14250000); dt_mode = DT_MODE_BAND; dt_mode_apply(); }
  expect("Region 2 60m keeps the US channels, 5.3305-5.4065", dt_band_lo(2) == 5330500 && dt_band_hi(2) == 5406500);
  jog(1); expect_view(V_SETTINGS, S_GEN); dt_build_model(); expect("generator chip shown", !strcmp(M.items[S_GEN].value, "Si5351"));
  push(); dt_build_model(); expect("generator chip MS5351, applied", config._band_mode == 1 && band_mode_set == 1 && !strcmp(M.items[S_GEN].value, "MS5351"));
  push(); push(); expect("cycles back to Si5351", config._band_mode == 0 && band_mode_set == 0);
#ifdef DT_H4_PCLINK
  int initial_serial = sim_serial;
  jog(1); expect_view(V_SETTINGS, S_LINK); dt_build_model();
  expect("PC link setting shown with the configured default", !strcmp(M.items[S_LINK].label, "PC link") &&
         !strcmp(M.items[S_LINK].value, initial_serial ? "Serial port" : "USB"));
  { int sv = config_saves; push(); dt_build_model();
    expect("PC link toggles port, moves console, and saves", sim_serial != initial_serial && sim_console_resets == 1 &&
           config_saves > sv && !strcmp(M.items[S_LINK].value, sim_serial ? "Serial port" : "USB")); }
  shot("settings_link_serial");
  push(); dt_build_model(); expect("PC link toggles back to its default", sim_console_resets == 2 &&
         sim_serial == initial_serial && !strcmp(M.items[S_LINK].value, sim_serial ? "Serial port" : "USB"));
  jog(1); expect_view(V_SETTINGS, S_SPEED); dt_build_model();
  expect("serial speed starts at the configured 38400", !strcmp(M.items[S_SPEED].label, "Serial speed") && !strcmp(M.items[S_SPEED].value, "38400"));
  { static const uint32_t want[] = {57600, 115200, 230400, 460800, 921600, 38400}; int bad = 0, sv = config_saves;
    for (int i = 0; i < 6; i++) { push(); if (config._serial_speed != want[i] || sim_uart_speed != want[i]) bad++; }
    expect("serial speed steps to 921600 and round, applied and saved each time", !bad && config_saves == sv + 6); }
  config._serial_speed = 100000; push(); expect("a speed set by usart_cfg goes to the next one listed", config._serial_speed == 115200);
  config._serial_speed = 3000000; push(); expect("and one above the list goes round to the slowest", config._serial_speed == 38400);
  { int rh = list_row_h(); row(S_SPEED, rh);
    expect("a tap lands on Serial speed", U.sel == S_SPEED && config._serial_speed == 57600);
    row(S_LINK, rh); expect("a tap lands on PC link", U.sel == S_LINK && sim_serial != initial_serial); push();
    config._serial_speed = 921600; dt_go(V_SETTINGS, S_SPEED); dt_render(); shot("settings_speed"); config._serial_speed = 38400; }
  dt_build_model();
  expect("Settings rows still leave room for the big text", M.n_items == S_COUNT &&
         S_COUNT == DT_SIM_SETTINGS_COUNT && S_COUNT == DT_LIST_MAX && list_row_h() >= dt_font_big.height);
#elif defined(DTAPI)
  dt_go(V_SETTINGS, S_LINK); dt_build_model();
  expect("DTAPI Settings expose the Serial selector by default", M.items[S_LINK].label &&
         !strcmp(M.items[S_LINK].label, "Serial") && !strcmp(M.items[S_LINK].value, "Serial") && sim_serial);
  { int saves = config_saves, resets = sim_console_resets;
    push(); dt_build_model();
    expect("Serial selector switches to USB and saves", !sim_serial && !strcmp(M.items[S_LINK].value, "USB") &&
           config_saves == saves + 1 && sim_console_resets == resets + 1);
    push(); dt_build_model();
    expect("Serial selector switches back to Serial", sim_serial && !strcmp(M.items[S_LINK].value, "Serial") &&
           config_saves == saves + 2 && sim_console_resets == resets + 2); }
  dt_busy_begin("Serial"); dt_build_model();
  expect("DTAPI busy screen identifies Serial", M.screen == DT_SCR_BUSY && M.title &&
         !strcmp(M.title, "REMOTE EXECUTION") && M.note && !strcmp(M.note, "Serial"));
  expect("DTAPI busy Serial fits the enlarged font", dt_text_width(&dt_font_big, "Serial") < DT_W);
  expect("DTAPI busy Serial renders without overflow", !dt_gfx_overflow());
  dt_busy_end();
  dt_busy_begin("USB"); dt_build_model();
  expect("DTAPI busy screen identifies USB", M.screen == DT_SCR_BUSY && M.note && !strcmp(M.note, "USB"));
  expect("DTAPI busy USB fits the enlarged font", dt_text_width(&dt_font_big, "USB") < DT_W);
  expect("DTAPI busy USB renders without overflow", !dt_gfx_overflow());
  dt_busy_end();
  { int module_toggle = 0;
    for (int i = 0; i < M.n_items; i++)
      if (M.items[i].label && !strcmp(M.items[i].label, "Enable DTAPI module")) module_toggle = 1;
    expect("DTAPI Settings omit hardware-specific module power control and fit 13 rows",
           !module_toggle && M.n_items == S_COUNT && S_COUNT == 13 && S_COUNT == DT_LIST_MAX &&
           list_row_h() >= dt_font_big.height); }
  dt_go(V_SETTINGS, S_GEN);
#endif
  jog(1); expect_view(V_SETTINGS, S_BACKUP); push();
  dt_build_model(); expect("Back up with no card says so", !strcmp(M.items[S_BACKUP].value, "no card"));
  jog(1); expect("moving on clears the message", U.sel == S_RESTORE && !U.sd_msg);
  push(); dt_build_model(); expect("Restore asks first", U.sd_armed && !strcmp(M.items[S_RESTORE].value, "press again"));
  push(); dt_build_model(); expect("second press tries, no card", !U.sd_armed && !strcmp(M.items[S_RESTORE].value, "no card"));
  push(); jog(-1); jog(1); expect("moving away disarms Restore", !U.sd_armed);
  push(); expect("Restore asks again", U.sd_armed);
  { int rh = (DT_KEYS_Y - DT_STATUS_H) / dt_list_len(); if (rh > DT_LIST_ROW_H) rh = DT_LIST_ROW_H;
    tap(DT_W / 2, DT_STATUS_H + S_REF * rh + rh / 2);
    expect("a tap on another row disarms Restore too (#228)", U.view == V_SETTINGS && U.sel == S_REF && !U.sd_armed);
    tap(DT_W / 2, DT_STATUS_H + S_REF * rh + rh / 2); }   // Reference back to 50 ohm
  U.sel = S_RESTORE;
#ifdef SD_ASSETS
  jog(1); expect_view(V_SETTINGS, S_SD); dt_build_model();
  expect("SD card entry remains available with the serial link settings", M.items[S_SD].label &&
         !strcmp(M.items[S_SD].label, "SD card"));
#endif
  jog(1); expect_view(V_SETTINGS, S_DFU); push(); dt_build_model();
  expect("Firmware update asks first", U.dfu_armed && !strcmp(M.items[S_DFU].value, "press again"));
  shot("settings_dfu_armed");
  jog(1); expect("moving away disarms it", !U.dfu_armed);
  dt_go(V_SETTINGS, S_ABOUT); push(); expect_view(V_ABOUT, -1); shot("about");
#ifndef DT_V2
  dt_build_model(); expect("About shows when the file was built, which tells one build from another", M.build && !strcmp(M.build, "2026-12-15 20:07"));
  dt_render(); expect("...and it fits beside \"Community built\"", !dt_gfx_overflow() && 92 + dt_text_width(&dt_font_small, "Community built") + 8 <= DT_W - 14 - dt_text_width(&dt_font_small, M.build));
#endif
  push(); expect_view(V_SETTINGS, S_ABOUT);
  long_push(); expect_view(V_MENU, M_SETTINGS);
  { static const struct { uint8_t row; const char *rest; } arm[] = {{S_RESTORE, "replaces slots"}, {S_DFU, "DFU mode"}};   // issue #228
    for (int i = 0; i < 2; i++) {
      dt_go(V_SETTINGS, arm[i].row); push(); dt_build_model(); expect("first press asks", !strcmp(M.items[arm[i].row].value, "press again"));
      long_push(); expect_view(V_MENU, M_SETTINGS); push(); expect_view(V_SETTINGS, 0); dt_build_model();
      expect("leaving Settings disarms it", !strcmp(M.items[arm[i].row].value, arm[i].rest) && !U.sd_armed && !U.dfu_armed);
      long_push(); expect_view(V_MENU, M_SETTINGS);
    } }

  printf("11. Charts (DipStick's own, portrait)\n");
  attached = PART_ANTENNA; dt_select_band(5); dt_band = 5;
  dt_go(V_MENU, M_SWR); push(); expect_view(V_CHART, -1);
  expect("SWR chart, still DipStick, portrait", U.active && U.chart == DT_CHART_SWR && rotation == DT_ROT_PORTRAIT);
  loop_once(); dt_build_model();
  expect("101 samples over the band view", M.chart_n == DT_CHART_MAX && M.f0 == frequency0);
  expect("marker starts on the dip (~14.050 MHz, SWR 1.20)", fabs((double)M.mk_f - 14.05e6) < 40e3 && fabsf(M.swr - 1.2f) < 0.05f);
  dt_render(); expect("chart_swr fits its display list", !dt_gfx_overflow()); shot("chart_swr");
  int mk0 = U.mk; jog(-1); jog(-1); expect("wheel up moves the marker up in frequency", U.mk == mk0 + 2 && U.mk_set);
  loop_once(); expect("a moved marker stays put", U.mk == mk0 + 2);
  tap(DT_CHART_PX + 10, DT_CHART_PY + 100); expect("tap jumps the marker", U.mk <= 4);
  push(); expect("jog push: Smith chart", U.chart == DT_CHART_SMITH && U.view == V_CHART);
  loop_once(); dt_build_model();
  expect("Smith data is gamma (|g| <= 1)", fabsf(M.ca[50]) <= 1.01f && fabsf(M.cb[50]) <= 1.01f);
  dt_render(); expect("chart_smith fits its display list", !dt_gfx_overflow()); shot("chart_smith");
  keyl("CHART"); expect("CHART key: R + jX chart", U.chart == DT_CHART_RX);
  loop_once(); dt_build_model();
  expect("R/X data: R near 60 at the marker sample nearest the dip", M.ca[mk0] > 40 && M.ca[mk0] < 80);
  dt_render(); expect("chart_rx fits its display list", !dt_gfx_overflow()); shot("chart_rx");
  keyl(DT_KEY_UP); loop_once(); expect("band up from the chart: 17m, marker back on the dip", dt_band == 6 && U.view == V_CHART && !U.mk_set);
  keyl("MENU"); expect("MENU from a chart opened on the main menu goes back there, even after CHART moved to R + jX", U.view == V_MENU && U.sel == M_SWR);
  push(); long_push(); expect_view(V_MENU, M_SWR);
  { int b = dt_band; dt_band = -1; dt_go(V_MENU, M_SWR); push(); expect_view(V_GROUPS, 0); dt_band = b; }
#ifdef DT_H4_PCLINK
  expect("no Classic Mode in the menu; Settings keeps serial and SD entries", M_COUNT == 9 && A_COUNT == 6 &&
         S_COUNT == DT_SIM_SETTINGS_COUNT && S_COUNT == DT_LIST_MAX);
#elif defined(DTAPI)
  expect("no Classic Mode in the menu; Settings has the Serial selector", M_COUNT == 9 && A_COUNT == 6 &&
         S_COUNT == DT_SIM_SETTINGS_COUNT && S_COUNT == DT_LIST_MAX);
#else
#ifdef DT_S21
  expect("no Classic Mode in the menu", M_COUNT == 9 && A_COUNT == 6 && S_COUNT == DT_SIM_SETTINGS_COUNT);
#else
  expect("no Classic Mode in the menu", M_COUNT == 9 && A_COUNT == 3 && S_COUNT == DT_SIM_SETTINGS_COUNT);
#endif
#endif

  printf("11a. Advanced: the Smith and R + jX charts and Coax Test, one level down\n");
  dt_go(V_MENU, M_ADV); dt_build_model();
  expect("main menu: 9 entries, Advanced 8th, Settings last", M.n_items == 9 && !strcmp(M.items[M_ADV].label, "Advanced") && M_ADV == M_COUNT - 2 && !strcmp(M.items[M_SETTINGS].label, "Settings") && M_SETTINGS == M_COUNT - 1);
  expect("...the SWR Chart is on it, after Tune Mode, with the band in use", !strcmp(M.items[M_SWR].label, "SWR Chart") && M_SWR == M_TUNE + 1 && M.items[M_SWR].value && !strcmp(M.items[M_SWR].value, dt_bands[dt_band].name));
  expect("...and no other chart, and no Coax Test", ({ int bad = 0; for (int i = 0; i < M.n_items; i++) if (i != M_SWR && (strstr(M.items[i].label, "Chart") || strstr(M.items[i].label, "Coax"))) bad = 1; !bad; }));
  dt_render(); expect("menu with Advanced fits its display list", !dt_gfx_overflow()); shot("menu_advanced_row");
  push(); expect_view(V_ADV, 0); dt_build_model();
#ifdef DT_S21
  expect("Advanced: titled, 6 entries in order, the last three on PORT 2", !strcmp(M.title, "ADVANCED") && M.n_items == 6 &&
         !strcmp(M.items[A_SMITH].label, "Smith Chart") && !strcmp(M.items[A_RX].label, "R + jX Chart") && !strcmp(M.items[A_COAXT].label, "Coax Test") &&
         !strcmp(M.items[A_LOSS].label, "Loss / Gain") && !strcmp(M.items[A_FILTER].label, "Filter Check") && !strcmp(M.items[A_CHOKE].label, "Choke Check") &&
         !strcmp(M.items[A_LOSS].value, "PORT 2") && !strcmp(M.items[A_CHOKE].value, "PORT 2"));
#else
  expect("Advanced: titled, 3 entries in order", !strcmp(M.title, "ADVANCED") && M.n_items == 3 &&
         !strcmp(M.items[A_SMITH].label, "Smith Chart") && !strcmp(M.items[A_RX].label, "R + jX Chart") && !strcmp(M.items[A_COAXT].label, "Coax Test"));
#endif
  expect("...charts show the band in use", M.items[A_SMITH].value && !strcmp(M.items[A_SMITH].value, dt_bands[dt_band].name));
  expect("...keys: MENU, UP, DOWN, OPEN", !strcmp(M.keys[0], "MENU") && !strcmp(M.keys[1], "UP") && !strcmp(M.keys[2], "DOWN") && !strcmp(M.keys[3], "OPEN"));
  dt_render(); expect("Advanced fits its display list", !dt_gfx_overflow()); shot("advanced");
  keyl("UP"); expect("UP wraps to the last entry", U.sel == A_COUNT - 1); keyl("DOWN"); expect("DOWN wraps to Smith Chart", U.sel == A_SMITH);
  jog(1); expect("jog moves down the list", U.sel == A_RX);
  push(); expect("push opens that chart", U.view == V_CHART && U.chart == DT_CHART_RX);
  long_push(); expect_view(V_ADV, A_RX);
  row(A_SMITH, DT_MENU_ROW_H); expect("tap a row: Smith chart", U.view == V_CHART && U.chart == DT_CHART_SMITH);
  dt_build_model(); expect("a chart opened from Advanced: the way out reads BACK", !strcmp(M.keys[0], "BACK"));
  keyl("BACK"); expect_view(V_ADV, A_SMITH);
  push(); keyl("CHART"); keyl("CHART"); expect("CHART twice from Smith: the SWR chart", U.view == V_CHART && U.chart == DT_CHART_SWR);
  long_push(); expect("...and back still returns to Advanced, where it was opened", U.view == V_ADV && U.sel == A_SMITH);
  { int b = dt_band; dt_band = -1; dt_go(V_ADV, A_SMITH); push(); expect_view(V_GROUPS, 0); dt_band = b; dt_go(V_ADV, A_SMITH); }
  row(A_COAXT, DT_MENU_ROW_H); expect_view(V_COAXT, -1); long_push(); expect_view(V_ADV, A_COAXT);
  tap(160, DT_STATUS_H + A_COUNT * DT_MENU_ROW_H + 20); expect("tap below the list does nothing", U.view == V_ADV);
  keyl("MENU"); expect_view(V_MENU, M_ADV);
  push(); long_push(); expect_view(V_MENU, M_ADV);
  tap(40, 8); expect("tap the title: Advanced has a help page", U.view == V_ADV || U.view == V_HELP);
  DT_CFG_FLAGS |= DT_FLAG_CLASSIC; dt_ui_start(); expect("power-on starts DipStick even with the old Classic flag set", U.active);
  expect("old Classic flag alone keeps Region 2", dt_itu == DT_ITU_R2);
  DT_CFG_FLAGS &= ~DT_FLAG_CLASSIC;
  expect("later starts do not import again", import_calls == 1);
  slots[6] = slots[0]; slots[6]._reserved = DT_CAL_IMPORTED; slot_used[6] = true;
  expect("an imported slot is named IMPORTED", !strcmp(dt_slot_name(6), "IMPORTED"));
  // Issue #95: a narrower imported calibration must not beat one made on this unit
  { properties_t keep0 = slots[0]; bool used0 = slot_used[0];
    slots[0]._reserved = 0; slots[0]._cal_status |= CALSTAT_APPLY; slots[0]._cal_frequency0 = 1500000; slots[0]._cal_frequency1 = 31000000; slot_used[0] = true;
    slots[6]._cal_frequency0 = 1000000; slots[6]._cal_frequency1 = 8000000; slots[6]._cal_status |= CALSTAT_APPLY;
    expect("40m uses the HF ALL made here, not the narrower imported one", dt_band_cal_slot(3) == 0);
    expect("160m too", dt_band_cal_slot(0) == 0);
    expect("30m, outside the imported one, uses HF ALL as before", dt_band_cal_slot(4) == 0);
    slots[0]._reserved = DT_CAL_STARTER;
    expect("an imported calibration still beats a built-in starter", dt_band_cal_slot(3) == 6);
    slot_used[0] = false;
    expect("and is used when it is the only one that covers the band", dt_band_cal_slot(3) == 6);
    slots[0] = keep0; slots[0]._reserved = 0; slots[0]._cal_status |= CALSTAT_APPLY; slots[0]._cal_frequency0 = 1500000; slots[0]._cal_frequency1 = 31000000; slot_used[0] = true;
    slots[6]._reserved = 0; dt_view_range(3, &slots[6]._cal_frequency0, &slots[6]._cal_frequency1);   // what This band only calibrates: the band as it is swept
    expect("a This-band-only calibration made here still beats HF ALL", dt_band_cal_slot(3) == 6 && dt_band_cal_slot(5) == 0);
#ifdef DT_CUSTOM_RANGE
    slots[6]._cal_frequency0 = dt_band_lo(3); slots[6]._cal_frequency1 = dt_band_hi(3);
    expect("one that covers 40m's edges and not the half band each side: 40m is swept with HF ALL, and the list names HF ALL",
           dt_band_cal_slot(3) == 0 && dt_select_band(3) == 0);
    slot_used[0] = false;
    expect("...and when it is the only one, it is used", dt_band_cal_slot(3) == 6 && dt_select_band(3) == 6);
#endif
    slots[0] = keep0; slot_used[0] = used0; }
  slot_used[6] = false;

  printf("11a. Cable Check\n");
  dt_go(V_MENU, M_CABLE); push(); expect_view(V_CABLE, -1); dt_build_model();
  expect("starts with nothing measured, feet, RG-58", !M.cab_flags && M.cab_feet && !strcmp(M.cab_coax, "RG-58"));
  expect("no band named for the loss until it is measured", !M.cab_band);   // issue #229: it said LOSS ON 160m
  shot("cable_start");
  jog(1); expect("jog picks RG-8X (VF 0.78)", DT_COAX_IDX == 1);
  dt_build_model(); expect("theme kept", M.theme == 0);
  attached = PART_CABLE; cab_len = 10; cab_end = 1; dt_select_band(5); dt_band = 5;   // 20m in use
  push(); dt_build_model();
  expect("measured: valid, open end", (M.cab_flags & DT_CABLE_VALID) && !(M.cab_flags & DT_CABLE_SHORT) && !(M.cab_flags & DT_CABLE_LOADED));
  printf("     length %.3f m (true 10.000)\n", M.cab_len);
  expect("10 m cable reads within 1%", fabs(M.cab_len - 10) < 0.1);
  expect("loss at 28 and 146 MHz, more at 146", M.cab_loss_hf > 0.15f && M.cab_loss_vhf > M.cab_loss_hf);
  printf("     loss %.2f dB at 28 MHz (true %.2f), %.2f dB at 146 MHz (true %.2f)\n", M.cab_loss_hf, 0.05 * sqrt(28.0), M.cab_loss_vhf, 0.05 * sqrt(146.0));
  expect("loss within 0.05 dB", fabs(M.cab_loss_hf - 0.05 * sqrt(28.0)) < 0.05 && fabs(M.cab_loss_vhf - 0.05 * sqrt(146.0)) < 0.05);
  expect("back on the band's calibration afterwards", cal_frequency0 == slots[dt_band_cal_slot(dt_band)]._cal_frequency0);
  dt_render(); expect("cable screen fits", !dt_gfx_overflow()); shot("cable_10m");
  dt_build_model(); expect("20m in use: LOSS ON 20m shown", M.cab_band && !strcmp(M.cab_band, "20m") && fabs(M.cab_loss_band - 0.05 * sqrt(14.175)) < 0.05);
  keyl("TABLE"); expect_view(V_CABLE_TBL, -1); dt_build_model();
  expect("loss table: 12 bands, all measured, LoRa too", M.n_items == 12 && strcmp(M.items[0].value, "-") && strcmp(M.items[9].value, "-")
         && strcmp(M.items[10].value, "-") && strcmp(M.items[11].value, "-"));
  printf("     table: 160m %s | 20m %s | 70cm %s | LoRa 915 %s\n", M.items[0].value, M.items[3].value, M.items[9].value, M.items[11].value);
  expect("LoRa 915 loss within 0.1 dB", fabs(atof(M.items[11].value) - 0.05 * sqrt(915.0)) < 0.1);
  expect("per 100 ft from the length", strstr(M.items[3].value, "/100ft") != NULL);
  dt_render(); expect("table fits", !dt_gfx_overflow()); shot("cable_table");
  push(); expect_view(V_CABLE, -1);
  keyl("TABLE"); keyl("BACK"); expect_view(V_CABLE, -1);
  keyl("M"); dt_build_model(); expect("units: metres", !M.cab_feet && (DT_CFG_FLAGS & DT_FLAG_METRES)); keyl("FT");
  cab_len = 0.8; push(); dt_build_model(); printf("     short jumper %.3f m (true 0.800)\n", M.cab_len);
  expect("0.8 m jumper within 3 cm", fabs(M.cab_len - 0.8) < 0.03);
  cab_len = 60; push(); dt_build_model(); printf("     long run %.2f m (true 60.00)\n", M.cab_len);
  expect("60 m run within 1%", fabs(M.cab_len - 60) < 0.6);
  cab_len = 25; cab_end = -1; push(); dt_build_model(); printf("     short at %.2f m (true 25.00)\n", M.cab_len);
  expect("shorted far end: flagged, distance to it", (M.cab_flags & DT_CABLE_SHORT) && fabs(M.cab_len - 25) < 0.25);
  dt_render(); shot("cable_short");
  cab_end = 0.1; push(); dt_build_model(); expect("antenna still on the end: says so", (M.cab_flags & DT_CABLE_LOADED));
  { int ci = DT_COAX_IDX; while (DT_COAX_IDX != 0) jog(1);
    double L[] = {0.3, 5, 10, 14.2, 15.4, 50}; for (int d = 0; d < 3; d++) for (int i = 0; i < 6; i++) {
    cab_disp = d; glitch = d >= 5; cab_vf = 0.66; cab_k = 0.173; cab_end = 1; cab_len = L[i]; push(); dt_build_model();
    printf("     RG-58 %5.1f m open, disp %d glitch %d: %.2f m %s\n", L[i], d % 5, glitch, M.cab_len, (M.cab_flags & DT_CABLE_SHORT) ? "SHORT" : "open");
    expect("open far end reads open", !(M.cab_flags & DT_CABLE_SHORT));
    cab_end = -1; push(); dt_build_model(); expect("shorted far end reads short", (M.cab_flags & DT_CABLE_SHORT) != 0); }
    glitch = 0;
    cab_disp = 0; cab_vf = 0.78; cab_k = 0.05; (void)ci; }
  cab_end = 1; cab_len = 10;
  { properties_t s0 = slots[0], s1 = slots[1], s2 = slots[2]; bool u0 = slot_used[0], u1 = slot_used[1], u2 = slot_used[2];
    slot_used[0] = slot_used[1] = false;
    push(); dt_build_model(); expect("only a LoRa calibration: still measures", !M.cab_nocal);
    slot_used[2] = false;
    push(); dt_build_model(); expect("no calibration: asks for one", M.cab_nocal && !M.cab_flags);
    slots[0] = s0; slots[1] = s1; slots[2] = s2; slot_used[0] = u0; slot_used[1] = u1; slot_used[2] = u2; }
  DT_CFG_THEME = (DT_CFG_THEME & 0x0F) | (1 << 4);          // RG-8X, same VF as the simulated cable
  cab_vf = 0.78; cab_k = 0.05; cab_end = 1; cab_len = 10; cab_disp = 0; glitch = 0;

  printf("11c. Coax Test\n");
  uint8_t cx_saved_view = U.view, cx_saved_theme = DT_CFG_THEME, cx_saved_flags = DT_CFG_FLAGS, cx_saved_band = DT_CFG_BAND;
  dt_go(V_ADV, A_COAXT); push(); expect_view(V_COAXT, -1); shot("coaxt_length");
  if (DT_CFG_FLAGS & DT_FLAG_METRES) { DT_CFG_FLAGS &= ~DT_FLAG_METRES; }
  U.cx_len10 = 0; U.cx_lstep = 2; for (int i = 0; i < 5; i++) jog(-1); U.cx_lstep = 0; jog(-1); jog(1);
  expect("Coax Test: length 50.0 ft", U.cx_len10 == 500); shot("coaxt_length_set");
  dt_build_model(); expect("Coax Test: BACK key on the length step (it goes to Advanced)", M.keys[0] && !strcmp(M.keys[0], "BACK"));
  keyl("BACK"); expect_view(V_ADV, A_COAXT); push(); expect("Coax Test: back in, length kept", U.view == V_COAXT && U.cx_len10 == 500);
  keyl("NEXT"); expect("Coax Test: on to the open step", U.cx_step == 1); shot("coaxt_open");
  attached = PART_CABLE; cab_len = 15.24; cab_vf = 0.66; cab_k = 0.173; cab_z0 = 50; cab_end = -1;
  keyl("MEASURE"); expect("Coax Test: open step refuses a shorted far end", U.cx_step == 1 && U.cx_err == DT_CX_SHORTED); shot("coaxt_open_shorted");
  cab_end = 1; keyl("MEASURE"); expect("Coax Test: open measured", U.cx_step == 2 && !U.cx_err);
  keyl("MEASURE"); expect("Coax Test: short step warns when still open", U.cx_step == 2 && U.cx_err == DT_CX_NOSHORT); shot("coaxt_not_shorted");
  cab_end = -1; keyl("MEASURE"); expect("Coax Test: results", U.cx_step == 3);
  dt_build_model(); printf("     Z0 %.2f (50), VF %.3f (0.66)\n", M.cx_z0, M.cx_vf);
  expect("Coax Test: Z0 50 within 3%", fabsf(M.cx_z0 - 50) < 1.5f);
  expect("Coax Test: VF 0.66 within 0.02", fabsf(M.cx_vf - 0.66f) < 0.02f);
  expect("Coax Test: keys BACK, FT, AGAIN, USE VF", !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[2], "AGAIN") && M.keys[3] && !strcmp(M.keys[3], "USE VF"));
  shot("coaxt_result");
  keyl("USE VF"); expect("USE VF: Cable Check now uses custom VF 0.66", U.view == V_CABLE && dt_vf_on() && dt_vf_hh() == 66);
  dt_vf_clear();
  dt_go(V_ADV, A_COAXT); push(); U.cx_len10 = 0; keyl("NEXT");
  cab_len = 20; cab_vf = 0.85; cab_k = 0.12; cab_z0 = 75; cab_end = 1; keyl("MEASURE"); cab_end = -1; keyl("MEASURE");
  dt_build_model(); printf("     75 ohm: Z0 %.2f\n", M.cx_z0);
  expect("Coax Test: Z0 75 within 3%", fabsf(M.cx_z0 - 75) < 2.25f);
  expect("Coax Test: no VF without a length", M.cx_vf == 0 && !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[2], "AGAIN") && !M.keys[3]);
  shot("coaxt_result_75");
  keyl("AGAIN"); expect("Coax Test: AGAIN starts over at the length step", U.view == V_COAXT && U.cx_step == 0);
  U.cx_step = 3; keyl("BACK"); expect_view(V_ADV, A_COAXT);
  cab_z0 = 50; cab_vf = 0.78; cab_k = 0.05; cab_end = 1; cab_len = 10; attached = PART_ANTENNA;
  DT_CFG_THEME = cx_saved_theme; DT_CFG_FLAGS = cx_saved_flags; DT_CFG_BAND = cx_saved_band; dt_go(cx_saved_view, 0);
  attached = PART_CABLE; push(); dt_build_model();
  float len78 = M.cab_len;
  expect("measured on RG-8X before the list", (M.cab_flags & DT_CABLE_VALID) && fabs(len78 - 10) < 0.15);
  keyl("COAX"); dt_build_model();
  expect("COAX opens the list on the current cable", U.cab_pick && M.coax_open && M.coax_n == DT_COAX_COUNT && M.coax_sel == 1
         && !strcmp(M.coax_name[4], "LMR-400") && !strcmp(M.keys[0], "CANCEL") && !strcmp(M.keys[1], "CUSTOM") && !strcmp(M.keys[2], "SELECT"));
  expect("opening the list does not change the cable", DT_COAX_IDX == 1);
  dt_render(); expect("coax list fits", !dt_gfx_overflow()); shot("cable_coax");
  jog(-1); dt_build_model();
  expect("jog previews RG-58, not saved yet", U.cab_pick_sel == 0 && DT_COAX_IDX == 1 && fabs(M.cab_len - len78 * 0.66 / 0.78) < 0.02);
  keyl("CANCEL"); dt_build_model();
  expect("CANCEL restores the cable", !U.cab_pick && DT_COAX_IDX == 1 && fabs(M.cab_len - len78) < 0.01);
  tap(200, DT_CABLE_COAX_Y + 8); expect("tap the COAX row opens the list", U.cab_pick);
  { int y4 = -1; dt_build_model();
    for (int y = 0; y < DT_KEYS_Y; y++) if (dt_coax_hit(&M, 160, y) == 4) { y4 = y; break; }
    expect("LMR-400 has a row", y4 > DT_CABLE_COAX_Y);
    tap(160, y4); }
  dt_build_model();
  expect("tap selects LMR-400 and closes the list", !U.cab_pick && DT_COAX_IDX == 4 && !strcmp(M.cab_coax, "LMR-400"));
  keyl("COAX"); tap(160, 70); expect("tap above the box cancels", !U.cab_pick && DT_COAX_IDX == 4);
  keyl("COAX"); jog(1); push(); dt_build_model();
  expect("jog push selects the highlighted cable", !U.cab_pick && DT_COAX_IDX == 5 && !strcmp(M.cab_coax, "RG-174"));
  keyl("COAX"); long_push(); expect("long press closes the list", U.view == V_CABLE && !U.cab_pick && DT_COAX_IDX == 5);
  { int s0; keyl("COAX"); s0 = U.cab_pick_sel; jog_hold(1, 800);
    expect("holding the jog scrolls the list", U.cab_pick && U.cab_pick_sel != s0 && DT_COAX_IDX == 5);
    keyl("CANCEL"); }
  expect("CUSTOM fits a Cancel-sized key", dt_text_width(&dt_font_bodyb, "CUSTOM") < 76 && dt_text_width(&dt_font_bodyb, "CANCEL") < 76);
  { int band0 = DT_CFG_BAND & 0x1F;
    keyl("COAX"); jog(-1); keyl("CUSTOM"); dt_build_model();
    expect("CUSTOM opens a blank 0.XX", U.vf_edit && M.vf_edit && M.vf_n == 0
           && !strcmp(M.title, "CUSTOM VF") && !strcmp(M.keys[0], "CANCEL") && !strcmp(M.keys[1], "OK"));
    dt_render(); expect("custom keypad fits", !dt_gfx_overflow()); shot("cable_vf");
    jog(1); dt_build_model();
    expect("jog moves the keypad highlight", U.vf_edit && U.vf_key == 1 && M.vf_n == 0);
    push(); dt_build_model();
    expect("push types the highlighted digit", U.vf_n == 1 && M.vf_d0 == 2);
    keyl("CANCEL"); dt_build_model();
    expect("CANCEL returns to the list without saving", U.cab_pick && !U.vf_edit && !(DT_CFG_FLAGS & DT_FLAG_VF_CUSTOM) && DT_COAX_IDX == 5);
    keyl("CUSTOM"); keyl("OK"); dt_build_model();
    expect("OK with nothing returns the last cable", !U.vf_edit && !U.cab_pick && !(DT_CFG_FLAGS & DT_FLAG_VF_CUSTOM)
           && DT_COAX_IDX == 5 && !strcmp(M.cab_coax, "RG-174"));
    keyl("COAX"); keyl("CUSTOM");
    { int xb = -1, yb = -1, x7 = -1, y7 = -1, x2 = -1, y2 = -1, xok = -1, yok = -1;
      for (int y = DT_KP_Y; y < DT_KP_Y + 4 * DT_KP_ROW_H; y++)
        for (int x = 4; x < DT_W; x += 20) {
          int k = dt_vf_key_at(x, y);
          if (k == 9 && yb < 0) { xb = x; yb = y; }
          if (k == 6 && y7 < 0) { x7 = x; y7 = y; }
          if (k == 1 && y2 < 0) { x2 = x; y2 = y; }
          if (k == 11 && yok < 0) { xok = x; yok = y; }
        }
      expect("keypad keys can be tapped", xb > 0 && x7 > 0 && x2 > 0 && xok > 0);
      tap(x7, y7); tap(x2, y2); dt_build_model();
      expect("typed 0.72 and the 0. stayed", U.vf_edit && M.vf_n == 2 && M.vf_d0 == 7 && M.vf_d1 == 2 && U.vf_key == 1);
      tap(x7, y7); dt_build_model();
      expect("a third digit is ignored", U.vf_edit && M.vf_n == 2 && M.vf_d0 == 7 && M.vf_d1 == 2);
      tap(xok, yok); }
    dt_build_model();
    expect("OK saves Custom 0.72", !U.vf_edit && !U.cab_pick && (DT_CFG_FLAGS & DT_FLAG_VF_CUSTOM)
           && fabs(M.cab_vf - 0.72f) < 0.001f && !strcmp(M.cab_coax, "Custom")
           && fabs(M.cab_len - len78 * 0.72f / 0.78f) < 0.02f && (DT_CFG_BAND & 0x1F) == band0);
    dt_go(V_MENU, M_CABLE); dt_build_model();
    expect("menu shows Custom", !strcmp(M.items[M_CABLE].value, "Custom"));
    dt_go(V_CABLE, 0); keyl("COAX"); keyl("CUSTOM"); dt_build_model();
    expect("CUSTOM reopens blank", U.vf_edit && M.vf_n == 0 && U.cab_pick_sel == 0);
    for (int i = 0; i < 6; i++) jog(1);
    push(); keyl("OK"); dt_build_model();
    expect("OK wants both digits", U.vf_edit && M.vf_err && M.vf_n == 1 && M.vf_d0 == 7);
    long_push(); dt_build_model();
    expect("long press leaves the editor and keeps Custom", U.cab_pick && !U.vf_edit && (DT_CFG_FLAGS & DT_FLAG_VF_CUSTOM) && dt_vf_hh() == 72);
    keyl("CANCEL"); dt_build_model();
    expect("back on Custom 0.72", !U.cab_pick && fabs(M.cab_vf - 0.72f) < 0.001f);
    jog(-1); dt_build_model();
    expect("wheel up steps the custom velocity factor up", !U.cab_pick && fabs(M.cab_vf - 0.73f) < 0.001f && (DT_CFG_FLAGS & DT_FLAG_VF_CUSTOM));
    keyl("COAX"); keyl("CUSTOM"); dt_vf_digit(2); dt_vf_digit(5); dt_vf_commit(); dt_build_model(); dt_render(); shot("cable_vf_low");
    expect("0.25 is refused: 0.30 or more", U.vf_edit && M.vf_err == 2 && dt_vf_hh() == 73);
    long_push(); keyl("CANCEL"); dt_build_model();
    expect("still Custom 0.73 after the refusal", !U.cab_pick && !U.vf_edit && fabs(M.cab_vf - 0.73f) < 0.001f);
    for (int i = 0; i < 60; i++) jog(1);
    dt_build_model();
    expect("the jog stops at 0.30", fabs(M.cab_vf - 0.30f) < 0.001f);
    keyl("COAX"); keyl("SELECT"); dt_build_model();
    expect("SELECT clears Custom for the named cable", !U.cab_pick && !(DT_CFG_FLAGS & DT_FLAG_VF_CUSTOM)
           && DT_COAX_IDX == 0 && !strcmp(M.cab_coax, "RG-58") && !(DT_CFG_BAND & 0x60) && !(DT_CFG_FLAGS & DT_FLAG_VF_B4));
  }
  DT_CFG_FLAGS &= (uint8_t)~(DT_FLAG_VF_CUSTOM | DT_FLAG_VF_B4);
  DT_CFG_BAND &= (uint8_t)~0x60;
  DT_CFG_THEME &= 0x0F;
  keyl("MENU"); expect_view(V_MENU, M_CABLE);
  DT_CFG_THEME &= 0x0F; attached = PART_ANTENNA;

  printf("11b. Help pages, 75 ohm reference, Tune data\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  dt_build_model(); expect("Antenna Check has help", M.help);
  tap(40, 8); expect_view(V_HELP, -1); dt_build_model();
  expect("help page for Antenna Check", M.note && strstr(M.note, "SHORTEN"));
  dt_render(); expect("help fits", !dt_gfx_overflow()); shot("help_check");
  keyl("BACK"); expect_view(V_CHECK, -1);
  help_pages();
  dt_go(V_CHECK, 0);
  dt_tune_open(); loop_once(); tap(40, 8); expect_view(V_HELP, -1);
  push(); expect("back from help to Tune, still in Tune Mode", U.view == V_TUNE && sweep_points == SWEEP_POINTS_MIN);
  dt_build_model(); dt_render(); shot("tune_data");
  keyl("MENU");
  { float s50; dt_go(V_CHECK, 0); loop_once(); dt_build_model(); s50 = M.swr;
    DT_CFG_FLAGS |= DT_FLAG_Z75; loop_once(); dt_build_model();
    printf("     SWR at the 60 ohm dip %.3f (50 ohm) -> %.3f (75 ohm, expect 1.250)\n", s50, M.swr);
    expect("75 ohm: status bar says so, SWR against 75", M.z75 && fabsf(s50 - 1.2f) < 0.01f && fabsf(M.swr - 1.25f) < 0.01f);
    float gr, gi, r, x; dt_point(100, &gr, &gi, &r, &x);
    float complex z = 75 * (1 + (gr + I * gi)) / (1 - (gr + I * gi));
    expect("75 ohm gamma maps back to the same impedance", fabsf(crealf(z) - r) < 0.1f && fabsf(cimagf(z) - x) < 0.1f);
    dt_render(); shot("check_75ohm");
    DT_CFG_FLAGS &= ~DT_FLAG_Z75; }

  printf("11c. Busiest status bar\n");
  { int b = dt_band; dt_band = 18; U.chart = DT_CHART_RX; dt_go(V_CHART, 0); DT_CFG_FLAGS |= DT_FLAG_Z75;
    current_props._reserved = DT_CAL_STARTER; dt_render(); shot("status_busiest");
    DT_CFG_FLAGS &= ~DT_FLAG_Z75; current_props._reserved = 0; dt_band = b; }

  printf("11d. Holding the jog keeps moving\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  { freq_t t0 = dt_target_freq; jog(-1); freq_t step = dt_target_freq - t0;
    t0 = dt_target_freq; jog_hold(-1, 300);
    expect("a short press (under 0.4 s) moves once", dt_target_freq - t0 == step);
    t0 = dt_target_freq; jog_hold(1, 1400);
    printf("     held 1.4 s: %d steps\n", (int)((t0 - dt_target_freq) / step));
    expect("held 1.4 s: keeps moving (about 8 steps)", t0 - dt_target_freq >= 6 * step && t0 - dt_target_freq <= 12 * step); }
  dt_tune_open(); loop_once();
  { freq_t f0 = U.tune_f; jog_hold(-1, 5000); int n = (int)((U.tune_f - f0) / dt_tune_steps[U.tune_step]);
    printf("     Tune held 5 s: %d steps\n", n);
    expect("held 5 s in Tune: speeds up (more than 50 steps)", n > 50); }
  keyl("MENU");
  dt_go(V_CABLE, 0); { int c = DT_COAX_IDX; jog_hold(1, 2000); expect("Cable Check coax: no repeat (each step is saved)", DT_COAX_IDX == (c + 1) % DT_COAX_COUNT); }
  DT_CFG_THEME &= 0x0F;

  printf("11z. A touch held over USB does not block a console command (issue #93)\n");
  dt_go(V_MENU, M_CHECK); loop_once();
  sim_touch_stuck = 1; sim_console_waiting = 1;    // `touch` held, and a command queued behind it for this thread
  tap(160, DT_STATUS_H + M_SETTINGS * DT_MENU_ROW_H + 10);   // would spin for ever if the wait ignored the command
  expect("the tap was handled, and the wait for it to lift ended for the command", U.view == V_SETTINGS && sim_finger_down());
  operation_requested |= OP_TOUCH; dt_ui_input();
  expect("a touch that is still down does nothing more", U.view == V_SETTINGS);
  sim_touch_stuck = 0; sim_console_waiting = 0; operation_requested |= OP_TOUCH; dt_ui_input(); dt_ui_input(); dt_ui_input(); dt_ui_input(); dt_ui_input();
  expect("`release`: lifted, nothing else happened", U.view == V_SETTINGS && !sim_finger_down());
  dt_go(V_MENU, 0);
  printf("11y. A panel that reads pressed for good does not freeze the screen (pull request 37)\n");
  dt_go(V_MENU, M_CHECK); loop_once();
  sim_touch_stuck = 1;                             // stuck panel, and no console command to end the wait
  tap(160, DT_STATUS_H + M_SETTINGS * DT_MENU_ROW_H + 10);   // would spin for ever without the time limit
  expect("the tap was handled, and the wait gave up", U.view == V_SETTINGS && U.sel == 0 && sim_finger_down());
  jog(1); expect("the jog still works with the panel stuck", U.view == V_SETTINGS && U.sel == 1);
  operation_requested |= OP_TOUCH; dt_ui_input();
  expect("the stuck touch does nothing more", U.view == V_SETTINGS && U.sel == 1);
  sim_touch_stuck = 0; operation_requested |= OP_TOUCH; dt_ui_input(); dt_ui_input(); dt_ui_input(); dt_ui_input(); dt_ui_input();
  expect("freed: lifted, nothing else happened", U.view == V_SETTINGS && U.sel == 1 && !sim_finger_down());
  dt_go(V_MENU, 0);
  printf("12. Touch: menu rows and soft keys\n");
  dt_go(V_MENU, 0); loop_once();
  row(M_ADV, DT_MENU_ROW_H); expect_view(V_ADV, 0);
  keyl("MENU"); expect_view(V_MENU, M_ADV);
  row(M_SETTINGS, DT_MENU_ROW_H); expect_view(V_SETTINGS, 0);
  keyl("MENU"); expect_view(V_MENU, M_SETTINGS);
  keyl("DOWN"); expect("DOWN wraps to top", U.sel == M_CHECK);
  keyl("UP"); expect("UP wraps to bottom", U.sel == M_SETTINGS);
  tap(160, DT_STATUS_H + M_COUNT * DT_MENU_ROW_H + 20); expect("tap below the list does nothing", U.view == V_MENU);

  printf("13. Long-press back from every screen\n");
  dt_band = 5;                                     // a band is in use
  int views[] = {V_CHECK, V_MULTI, V_GROUPS, V_BANDS, V_CAL_SETUP, V_CAL_STEP, V_CAL_DONE, V_SETTINGS, V_ABOUT, V_SAVED, V_TUNE, V_CHART, V_COAXT, V_ADV};
  int expect_after[] = {V_MENU, V_MENU, V_CHECK, V_GROUPS, V_MENU, V_CAL_SETUP, V_MENU, V_MENU, V_SETTINGS, V_MENU, V_MENU, V_ADV, V_ADV, V_MENU};
  _Static_assert(sizeof expect_after == sizeof views, "one expected result for each screen");
  for (unsigned i = 0; i < sizeof views / sizeof views[0]; i++) {
    dt_go(views[i], 0); long_push();
    char b[64]; snprintf(b, sizeof b, "%s -> %s", view_name[views[i]], view_name[expect_after[i]]);
    expect(b, U.view == expect_after[i]);
  }

  printf("14. Every screen fits its display list\n");
  for (int v = V_MENU; v <= V_ADV; v++) {
    dt_go(v, 0); dt_render();
    char b[48]; snprintf(b, sizeof b, "%s: %d items, no overflow", view_name[v], dt_gfx_prim_count());
    expect(b, !dt_gfx_overflow());
  }
  // The rating is five squares a row: the fullest lists are 10 rated bands and 10 rated saved results
  { dt_go(V_MULTI, 0); U.multi_group = 0; U.multi_n = dt_groups[0].count < DT_LIST_MAX ? dt_groups[0].count : DT_LIST_MAX; U.multi_busy = 0;
    for (int i = 0; i < U.multi_n; i++) { U.multi_state[i] = 1; U.multi_swr[i] = 1.10f; U.multi_f[i] = 14200000; }
    dt_render();
    char b[64]; snprintf(b, sizeof b, "Multi-band Scan, every band rated: %d items, no overflow", dt_gfx_prim_count());
    expect(b, !dt_gfx_overflow() && U.multi_n >= 10);
    dt_multi_reset();
    while (dt_saved_count() < DT_SAVED_MAX) { dt_go(V_CHECK, 0); loop_once(); if (dt_saved_add() < 0) break; }
    dt_go(V_SAVED, 0); dt_render();
    snprintf(b, sizeof b, "Saved Results, %d rated rows: %d items, no overflow", dt_saved_count(), dt_gfx_prim_count());
    expect(b, !dt_gfx_overflow() && dt_saved_count() == DT_SAVED_MAX); }

  printf("15. Soft keys in every theme\n");
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  for (int t = 0; t < DT_THEME_COUNT; t++) {
    DT_CFG_THEME = t; dt_render();
    char n[24]; snprintf(n, sizeof n, "keys_theme%d", t); shot(n);
    expect("check screen fits", !dt_gfx_overflow());
  }
  DT_CFG_THEME = 0;

  printf("16. A calibration that doesn't save says so\n");
  sim_flash_bad = 1;
  dt_go(V_CAL_SETUP, 0); dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  dt_render(); shot("cal_not_saved");
  expect("flash didn't keep it: Not saved", U.view == V_CAL_DONE && M.cal_save_bad && !dt_gfx_overflow());
  sim_flash_bad = 0;
  dt_go(V_CAL_SETUP, 0); dt_select();
  attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
  dt_build_model();
  expect("saved normally: Calibrated", U.view == V_CAL_DONE && !M.cal_save_bad);

  printf("17. A band's own calibration is used before the wide one (asked in pull request 37)\n");
  { int wide = dt_select_band(4);                  // 30m, with only the wide HF calibration saved above
    expect("30m uses the wide HF calibration when it has none of its own", wide >= 0 && slots[wide]._cal_frequency1 - slots[wide]._cal_frequency0 > 20000000U);
    dt_band = 4; dt_go(V_CAL_SETUP, 0); dt_build_model();
    dt_go(V_CAL_SETUP, M.n_items - 1); dt_select();  // "This band only"
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
    int own = dt_select_band(4);
    expect("after This band only, 30m uses its own calibration", own >= 0 && own != wide && slots[own]._cal_frequency1 - slots[own]._cal_frequency0 < 1000000U);
    expect("the wide calibration is still there", slot_used[wide] && slots[wide]._cal_frequency1 - slots[wide]._cal_frequency0 > 20000000U);
    int other = dt_select_band(5);
    expect("20m still uses the wide one", other == wide); }

  printf("18. Stock screens (touch calibration, touch test, firmware update, message box): landscape and back\n");
  { U.active = true; U.dirty = false; rotation = DT_ROT_PORTRAIT;
    dt_ui_landscape(true);
    expect("turned to landscape", rotation != DT_ROT_PORTRAIT && rotation != DT_ROT_PORTRAIT_ALT);
    dt_ui_landscape(false);
    expect("back to portrait, full redraw asked", rotation == DT_ROT_PORTRAIT && U.dirty);
    U.dirty = false; dt_ui_redraw();
    expect("after the message box a full redraw is asked, still portrait", U.dirty && rotation == DT_ROT_PORTRAIT);
    U.active = false; U.dirty = false; rotation = 0;
    dt_ui_landscape(true); dt_ui_landscape(false);
    expect("the classic screens are left alone", rotation == 0 && !U.dirty);
    U.active = true; }
  printf("19. The way out is the far right key on every screen: MENU goes to the main menu, BACK one step back (issue 100)\n");
  {
#define WAYOUT(what, setup, label, ok) do { setup; loop_once(); dt_build_model(); \
      expect(what ": the far right key is " label, M.keys[0] && !strcmp(M.keys[0], label) && dt_key_at(&M, DT_W - 2) == 0); \
      keyl(label); expect(what ": " label " leads to " #ok, (ok)); } while (0)
    dt_band = 5; dt_select_band(5); U.multi_busy = 0; U.cab_busy = 0; U.cx_busy = 0; U.cal_busy = 0;
    WAYOUT("Main menu",                dt_go(V_MENU, 0),                              "BACK",   U.view == V_CHECK);
    WAYOUT("Advanced",                 dt_go(V_ADV, 0),                               "MENU",   U.view == V_MENU && U.sel == M_ADV);
    WAYOUT("Antenna Check",            dt_go(V_CHECK, 0),                             "MENU",   U.view == V_MENU && U.sel == M_CHECK);
    WAYOUT("Multi-band Scan",          dt_go(V_MULTI, 0),                             "MENU",   U.view == V_MENU && U.sel == M_MULTI);
    WAYOUT("Band groups, band in use", dt_go(V_GROUPS, 0),                            "BACK",   U.view == V_CHECK);
    WAYOUT("Band groups, no band yet", (dt_band = -1, dt_go(V_GROUPS, 0)),            "MENU",   U.view == V_MENU);
    dt_band = 5; dt_select_band(5);
    WAYOUT("Band list",                dt_go(V_BANDS, 0),                             "BACK",   U.view == V_GROUPS);
    WAYOUT("Calibrate",                dt_go(V_CAL_SETUP, 0),                         "MENU",   U.view == V_MENU && U.sel == M_CAL);
    WAYOUT("Calibration step",         (U.cal_warn = 0, U.cal_step = 0, dt_go(V_CAL_STEP, 0)), "BACK", U.view == V_CAL_SETUP);
#ifdef DT_S21
    WAYOUT("THRU step after the three", (U.cal_warn = 0, U.cal_step = 3, U.thru_ret = 0, U.thru_slot = 0, dt_go(V_CAL_STEP, 0)), "SKIP", U.view == V_CAL_DONE);
    WAYOUT("Loss / Gain",              (dt_go(V_ADV, A_LOSS), dt_select()),           "BACK",   U.view == V_ADV && U.sel == A_LOSS);
    WAYOUT("Filter Check",             (dt_go(V_ADV, A_FILTER), dt_select()),         "BACK",   U.view == V_ADV && U.sel == A_FILTER);
    WAYOUT("Choke Check",              (dt_go(V_ADV, A_CHOKE), dt_select()),          "BACK",   U.view == V_ADV && U.sel == A_CHOKE);
#endif
    WAYOUT("Calibrated",               dt_go(V_CAL_DONE, 0),                          "MENU",   U.view == V_MENU);
    WAYOUT("Settings",                 dt_go(V_SETTINGS, 0),                          "MENU",   U.view == V_MENU && U.sel == M_SETTINGS);
    WAYOUT("About",                    dt_go(V_ABOUT, 0),                             "BACK",   U.view == V_SETTINGS);
    WAYOUT("Saved Results",            dt_go(V_SAVED, 0),                             "MENU",   U.view == V_MENU && U.sel == M_SAVED);
    WAYOUT("Tune Mode",                dt_tune_open(),                                "MENU",   U.view == V_MENU && U.sel == M_TUNE);
    WAYOUT("Frequency keypad",         (dt_tune_open(), dt_kp_open()),                "BACK",   U.view == V_TUNE);
    WAYOUT("Target keypad",            (dt_go(V_CHECK, 0), dt_kp_open_target()),      "BACK",   U.view == V_CHECK);
    WAYOUT("Chart from the main menu", (U.chart_adv = 0, U.chart = DT_CHART_SWR, dt_go(V_CHART, 0)), "MENU", U.view == V_MENU && U.sel == M_SWR);
    WAYOUT("Chart from Advanced",      (U.chart_adv = 1, U.chart = DT_CHART_SMITH, dt_go(V_CHART, 0)), "BACK", U.view == V_ADV && U.sel == A_SMITH);
    U.chart_adv = 0; U.chart = DT_CHART_SWR;
    WAYOUT("Cable Check",              dt_go(V_CABLE, 0),                             "MENU",   U.view == V_MENU && U.sel == M_CABLE);
    WAYOUT("Cable Check, coax list",   (dt_go(V_CABLE, 0), dt_coax_open()),           "CANCEL", U.view == V_CABLE && !U.cab_pick);
    WAYOUT("Cable Check, custom VF",   (dt_go(V_CABLE, 0), dt_coax_open(), dt_vf_open()), "CANCEL", U.view == V_CABLE && !U.vf_edit);
    WAYOUT("Cable loss table",         dt_go(V_CABLE_TBL, 0),                         "BACK",   U.view == V_CABLE);
    WAYOUT("Coax Test, length step",   (U.cx_step = 0, dt_go(V_COAXT, 0)),            "BACK",   U.view == V_ADV && U.sel == A_COAXT);
    WAYOUT("Coax Test, open step",     (U.cx_step = 1, dt_go(V_COAXT, 0)),            "BACK",   U.view == V_COAXT && U.cx_step == 0);
    WAYOUT("Coax Test, result",        (U.cx_step = 3, dt_go(V_COAXT, 0)),            "BACK",   U.view == V_ADV && U.sel == A_COAXT);
    WAYOUT("Help",                     (dt_go(V_CHECK, 0), dt_help_open()),           "BACK",   U.view == V_CHECK);
#undef WAYOUT
    U.cx_step = 0; dt_go(V_MENU, 0); loop_once();
  }
  printf("Coax Test: which sweep reads the open step (found with issue #113)\n");
  {
    static const double m[] = {0.6, 3, 8, 9.5, 11, 13, 14.9, 15.24, 16.5, 30};
    attached = PART_CABLE; cab_vf = 0.66; cab_k = 0.173; cab_z0 = 50; cab_end = 1; cab_disp = 0;
    for (unsigned i = 0; i < sizeof m / sizeof *m; i++) {
      dt_cable_t c; cab_len = m[i];
      int s = dt_coaxtest_open(&c);
      float got = 299792458.0f * 0.66f * c.delay / 2;
      char name[64]; sprintf(name, "%g m of RG-58, far end open, reads right", m[i]);
      expect(name, s >= 0 && (c.flags & (DT_CABLE_VALID | DT_CABLE_ALIAS | DT_CABLE_SHORT | DT_CABLE_LOADED)) == DT_CABLE_VALID && fabsf(got - (float)m[i]) < 0.02f * (float)m[i] + 0.03f);
    }
    attached = PART_ANTENNA;
  }

  printf("12. Numbers too long for their text buffers\n");
  { char b[40];
    dt_fmt_fixed(b, INFINITY, 2); expect("an infinite value is capped at 99999.00 (the cast was undefined)", !strcmp(b, "99999.00"));
    dt_fmt_fixed(b, 1e7f, 1); expect("ten million ohms shows as 99999.0", !strcmp(b, "99999.0"));
    dt_fmt_fixed(b, -1.236f, 2); expect("ordinary values are unchanged", !strcmp(b, "-1.24")); }
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once();
  for (int i = 0; i < sweep_points; i++) { measured[0][i][0] = 0.995f; measured[0][i][1] = 0; }   // both band edges unreadable,
  measured[0][sweep_points / 2][0] = 0.2f;                                                          // one point a real load
  dt_sweep_fresh = true; dt_ui_draw(REDRAW_PLOT); dt_build_model();
  expect("Antenna Check with both band edges unreadable draws", M.swr_edge_lo > 99 && M.swr_edge_hi > 99);
  dt_go(V_CHART, 0); U.chart = DT_CHART_SWR; loop_once();
  { float complex z = 1e6f + 1e6f * I, g = (z - 50) / (z + 50);   // just short of an open, at 45 degrees
    U.mk_set = 1; U.mk = 0; measured[0][0][0] = crealf(g); measured[0][0][1] = cimagf(g);
    dt_build_model(); expect("chart marker at about a million ohms R and X", M.r > 1e5f && M.x > 1e5f);
    dt_render(); U.mk_set = 0; }
  memset(fake_flash, 0xFF, sizeof fake_flash);
  attached = PART_LOAD;
  dt_select_band(17); dt_band = 17; dt_go(V_CHECK, 0); loop_once(); int sa = dt_saved_add();
  dt_select_band(5); dt_band = 5; dt_go(V_CHECK, 0); loop_once(); int sb = dt_saved_add();
  dt_go(V_SAVED, 0); dt_build_model();
  expect("two results saved", sa >= 0 && sb >= 0 && M.n_items == 2);
  expect("Saved Results row 1 reads \"#1  LoRa 868\"", !strcmp(M.items[0].label, "#1  LoRa 868"));
  expect("row 2 reads \"#2  20m\"", !strcmp(M.items[1].label, "#2  20m"));
  for (int i = 0; i < 98; i++) dt_saved_add();           // the number only grows: on to #100
  dt_go(V_CHECK, 0); U.cmp_seq = 100; dt_build_model();
  expect("COMPARE #100 fits its title", M.title && !strcmp(M.title, "COMPARE #100"));
  U.cmp_seq = 0; attached = PART_ANTENNA;

  printf("12b. DELETE in Saved Results asks before it deletes\n");
  { int m = M_SAVED; dt_go(V_MENU, m); push(); expect_view(V_SAVED, -1);
    int n0 = dt_saved_count();
    keyl("DELETE"); dt_build_model();
    expect("one tap: nothing deleted yet", dt_saved_count() == n0);
    expect("...and the key now asks \"CONFIRM\"", M.keys[1] && !strcmp(M.keys[1], "CONFIRM"));
    keyl("CONFIRM"); expect("a second tap deletes one", dt_saved_count() == n0 - 1); }
  printf("20. This band only keeps the other calibrations\n");
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX];
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used);
    for (int i = 3; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    slots[6] = slots[0]; slots[6]._reserved = DT_CAL_IMPORTED;                 // what the stock import leaves
    slots[6]._cal_frequency0 = 50000; slots[6]._cal_frequency1 = 900000000; slot_used[6] = true;
    #define BAND_ONLY(b) (dt_select_band(b), dt_band = (b), dt_go(V_CAL_SETUP, 0), dt_build_model(), \
                          dt_go(V_CAL_SETUP, M.n_items - 1), dt_select(), \
                          (U.view == V_CAL_SETUP ? dt_select() : (void)0),   /* START again if it asked */ \
                          attached = PART_OPEN, push(), \
                          attached = PART_SHORT, push(), attached = PART_LOAD, push())
    #define OWN_SLOTS(b) ({ freq_t lo_, hi_; dt_view_range(b, &lo_, &hi_); int n_ = 0; \
                          for (int i_ = 0; i_ < SAVEAREA_MAX; i_++) n_ += slot_used[i_] && slots[i_]._cal_frequency0 == lo_ && slots[i_]._cal_frequency1 == hi_; n_; })
    BAND_ONLY(3);                                                              // 40m: was slot 3 + (3 & 3) = 6
    expect("40m band calibration saved", U.view == V_CAL_DONE && OWN_SLOTS(3) == 1);
    expect("the imported calibration is still there", slot_used[6] && slots[6]._reserved == DT_CAL_IMPORTED && slots[6]._cal_frequency1 == 900000000);
    BAND_ONLY(11);                                                             // 2m: was slot 3 + (11 & 3) = 6 too
    expect("2m band calibration saved", OWN_SLOTS(11) == 1);
    expect("40m's is still there", OWN_SLOTS(3) == 1);
    expect("and so is the imported one", slot_used[6] && slots[6]._reserved == DT_CAL_IMPORTED);
    BAND_ONLY(3);
    expect("calibrating 40m again replaces its own copy (one 40m slot)", OWN_SLOTS(3) == 1 && OWN_SLOTS(11) == 1);
    printf("20b. ...also when the stock import filled every band slot (DT-1.17 test 2, line 15)\n");
    // Stock firmware with four or more saved calibrations: the import fills slots 6 to 3 from the top,
    // so stock slot 0, the factory calibration, lands lowest (slot 3). Then the starters, as at power-on.
    // The narrower imports are replaced first and the factory calibration last, so four band
    // calibrations fit; a fifth takes its band's old fixed slot.
    #define IMPORT(i, lo, hi) (slots[i] = keep[0], slots[i]._reserved = DT_CAL_IMPORTED, slots[i]._cal_status |= CALSTAT_APPLY, \
                               slots[i]._cal_frequency0 = (lo), slots[i]._cal_frequency1 = (hi), slot_used[i] = true)
    #define FACTORY(i) (slot_used[i] && slots[i]._reserved == DT_CAL_IMPORTED && slots[i]._cal_frequency0 == 50000 && slots[i]._cal_frequency1 == 900000000)
    { static const int8_t band[] = {3, 11, 10, 14, 15};                       // 40m, 2m, 6m, 33cm, 23cm
      static const int8_t want[] = {6, 4, 5, 3, 6};                         // narrowest import first, factory last, then 23cm's old slot
      char b[160];
      for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
      IMPORT(3, 50000, 900000000); IMPORT(4, 1000000, 60000000); IMPORT(5, 100000000, 200000000); IMPORT(6, 430000000, 440000000);
      dt_install_starters();
      expect("as the firmware leaves it: slots 3 to 6 imported, one starter (LoRa/33cm, slot 2)",
             !slot_used[0] && !slot_used[1] && slot_used[2] && slots[2]._reserved == DT_CAL_STARTER &&
             FACTORY(3) && slots[4]._reserved == DT_CAL_IMPORTED && slots[5]._reserved == DT_CAL_IMPORTED && slots[6]._reserved == DT_CAL_IMPORTED);
      // Every band, by its own range and its old fixed slot 3 + (band & 3): with narrower imports left, none picks the factory one
      { int bad = 0; char list[80] = "";
        for (int bb = 0; bb < DT_BAND_COUNT; bb++) {
          dt_band = bb; dt_view_range(bb, &cal_frequency0, &cal_frequency1);
          if (dt_band_only_slot(cal_frequency0, cal_frequency1) == 3 && ++bad <= 4) { strcat(list, bad == 1 ? "; it would for " : ", "); strcat(list, dt_bands[bb].name); }
        }
        snprintf(b, sizeof b, "while narrower imports are left, none of the %d bands would replace the factory calibration%s%s",
                 DT_BAND_COUNT, list, bad > 4 ? "..." : "");
        expect(b, bad == 0); }
      for (int k = 0; k < 5; k++) {
        BAND_ONLY(band[k]);
        int held = 0, own = 0, at = dt_band_cal_slot(band[k]);
        for (int j = 0; j <= k; j++) held += OWN_SLOTS(band[j]) == 1;
        for (int i = 3; i < SAVEAREA_MAX; i++) own += slot_used[i] && slots[i]._reserved == 0;
        snprintf(b, sizeof b, "%s goes to slot %d (saved to slot %d)", dt_bands[band[k]].name, want[k], at);
        expect(b, at == want[k] && OWN_SLOTS(band[k]) == 1);
        if (k < 4) {
          snprintf(b, sizeof b, "after %s: every band calibration made so far is still there (%d of %d)", dt_bands[band[k]].name, held, k + 1);
          expect(b, held == k + 1);
        } else {
          snprintf(b, sizeof b, "after %s: four band calibrations in slots 3 to 6 (%d); 40m's old fixed slot went to it", dt_bands[band[k]].name, own);
          expect(b, own == 4 && OWN_SLOTS(3) == 0);
        }
        if (k < 3) expect("...and the factory calibration is still in slot 3", FACTORY(3));
      }
      expect("20m and 1.25m, which only the factory calibration covered, have no calibration now",
             dt_band_cal_slot(5) < 0 && dt_band_cal_slot(12) < 0);
      dt_install_starters();                                                 // the next power-on
      expect("after the next power-on they measure with starters (HF in slot 0, VHF/UHF in slot 1)",
             slot_used[0] && slots[0]._reserved == DT_CAL_STARTER && slot_used[1] && slots[1]._reserved == DT_CAL_STARTER &&
             dt_band_cal_slot(5) == 0 && dt_band_cal_slot(12) == 1);
      expect("...and the four band calibrations are untouched", OWN_SLOTS(11) == 1 && OWN_SLOTS(10) == 1 && OWN_SLOTS(14) == 1 && OWN_SLOTS(15) == 1);
      for (int k = 0; k < 5; k++) {
        int at = dt_band_cal_slot(band[k]);
        if (OWN_SLOTS(band[k]) != 1) continue;
        BAND_ONLY(band[k]);
        snprintf(b, sizeof b, "calibrating %s again reuses its own slot %d", dt_bands[band[k]].name, at);
        expect(b, dt_band_cal_slot(band[k]) == at && OWN_SLOTS(band[k]) == 1);
      }
    }
    printf("20c. ...and when the import filled all seven slots, the factory calibration in slot 0\n");
    { static const int8_t band[] = {3, 11, 10, 15};                           // 40m, 2m, 6m, 23cm
      char b[160]; int n = 0;
      for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
      IMPORT(0, 50000, 900000000); IMPORT(1, 1000000, 30000000); IMPORT(2, 100000000, 500000000);
      IMPORT(3, 3500000, 4000000); IMPORT(4, 14000000, 14350000); IMPORT(5, 144000000, 148000000); IMPORT(6, 420000000, 450000000);
      dt_install_starters();
      for (int i = 0; i < SAVEAREA_MAX; i++) n += slot_used[i] && slots[i]._reserved == DT_CAL_IMPORTED;
      expect("no starter goes in: all seven slots still imported", n == SAVEAREA_MAX);
      for (int k = 0; k < 4; k++) {
        BAND_ONLY(band[k]);
        int held = 0;
        for (int j = 0; j <= k; j++) held += OWN_SLOTS(band[j]) == 1;
        snprintf(b, sizeof b, "after %s (saved to slot %d): every band calibration made so far is still there (%d of %d)",
                 dt_bands[band[k]].name, dt_band_cal_slot(band[k]), held, k + 1);
        expect(b, held == k + 1);
      }
      expect("the factory calibration in slot 0 is untouched, and so are slots 1 and 2", FACTORY(0) &&
             slots[1]._reserved == DT_CAL_IMPORTED && slots[1]._cal_frequency1 == 30000000 &&
             slots[2]._reserved == DT_CAL_IMPORTED && slots[2]._cal_frequency1 == 500000000);
    }
    printf("20d. The band list shows each band calibration's own slot\n");
    // dt_slot_name() used one buffer for every "SLOT n", and the list keeps a pointer per row:
    // every row made here showed the last slot written (6m and 2m both "SLOT 4" on an H4).
    { char b[160], want6[8], want2[8];
      for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
      BAND_ONLY(11); BAND_ONLY(10);                                          // 2m, then 6m
      int s2 = dt_band_cal_slot(11), s6 = dt_band_cal_slot(10);
      snprintf(want2, sizeof want2, "SLOT %d", s2); snprintf(want6, sizeof want6, "SLOT %d", s6);
      U.group = 1; dt_go(V_BANDS, 0); dt_build_model();                     // VHF / UHF: 6m is row 0, 2m row 1
      const char *v6 = M.items[10 - DT_BAND_VU_FIRST].value, *v2 = M.items[11 - DT_BAND_VU_FIRST].value;
      expect("2m and 6m are in two different slots made here", s2 >= 0 && s6 >= 0 && s2 != s6 &&
             slots[s2]._reserved == 0 && slots[s6]._reserved == 0);
#ifndef DT_V2
      // DT-2.0 on the H4: a band's own calibration reads BAND ONLY in the list ("SLOT 5" told nobody
      // what it was). The slots still have a name each, for where a slot is named by itself.
      snprintf(b, sizeof b, "6m's and 2m's rows read BAND ONLY (%s, %s)", v6 ? v6 : "-", v2 ? v2 : "-");
      expect(b, v6 && v2 && !strcmp(v6, "BAND ONLY") && !strcmp(v2, "BAND ONLY"));
      v6 = dt_slot_name(s6); v2 = dt_slot_name(s2);
#endif
      snprintf(b, sizeof b, "6m's row shows its own slot (%s, wants %s)", v6 ? v6 : "-", want6);
      expect(b, v6 && strcmp(v6, want6) == 0);
      snprintf(b, sizeof b, "2m's row shows its own slot (%s, wants %s)", v2 ? v2 : "-", want2);
      expect(b, v2 && strcmp(v2, want2) == 0);
    }
    printf("20e. This band only asks before replacing a calibration another band uses\n");
    #define CAL_ONLY_SEL(b) (dt_select_band(b), dt_band = (b), dt_go(V_CAL_SETUP, 0), dt_build_model(), dt_go(V_CAL_SETUP, M.n_items - 1))
    { char b[200];
      for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
      IMPORT(3, 50000, 900000000); IMPORT(4, 1000000, 60000000); IMPORT(5, 100000000, 200000000); IMPORT(6, 430000000, 440000000);
      dt_install_starters();
      // 40m would go to slot 6 (430-440 MHz, the narrowest import), which LoRa 433 is using
      int lora433 = DT_BAND_LORA_FIRST;
      expect("as set up: LoRa 433 uses the 430-440 MHz import in slot 6", dt_band_cal_slot(lora433) == 6);
      CAL_ONLY_SEL(3); dt_select();
      dt_build_model();
      snprintf(b, sizeof b, "first START on 40m only asks (view %d, armed %d), and the row says press again", U.view, U.cal_armed);
      expect(b, U.view == V_CAL_SETUP && U.cal_armed && M.items[DT_CAL_PRESETS].value && !strcmp(M.items[DT_CAL_PRESETS].value, "press again"));
      snprintf(b, sizeof b, "it names the band: \"%s\"", M.note ? M.note : "-");
      expect(b, M.note && strstr(M.note, "LoRa 433 uses.") && strstr(M.note, "START again"));
      expect("nothing replaced yet", slot_used[6] && slots[6]._reserved == DT_CAL_IMPORTED);
      dt_select();
      expect("START again begins the calibration", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      expect("...and 40m is saved in slot 6", dt_band_cal_slot(3) == 6 && slots[6]._reserved == 0);
      // 2m would go to slot 4 (1-60 MHz), which every HF band but 40m uses, and 6m and CB: the first named, "and others"
      CAL_ONLY_SEL(11); dt_select(); dt_build_model();
      snprintf(b, sizeof b, "2m names one band, and others: \"%s\"", M.note ? M.note : "-");
      expect(b, U.cal_armed && M.note && strstr(M.note, "160m and others use"));
      dt_move(+1);
      expect("moving the selection cancels it", !U.cal_armed && U.sel != DT_CAL_PRESETS);
      dt_move(-1); dt_select();
      expect("back on the row, START asks again", U.cal_armed && U.view == V_CAL_SETUP);
      dt_go(V_MENU, M_CAL);
      expect("leaving the screen cancels it", !U.cal_armed);
      // No question: calibrating 40m again (its own slot), or a band into a free slot
      CAL_ONLY_SEL(3); dt_select();
      expect("calibrating 40m again starts at once", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
      CAL_ONLY_SEL(11); dt_select();
      expect("a band into a free slot starts at once", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
    }
    printf("20f. Every band slot holding a band calibration (TrashHauler's DT-1.17 test 4 run, lines 2 and 15)\n");
    // His stock slots 0-5 (50 kHz-900 MHz, 140-450, 144-148, 420-450, 3.5-54, 18-18.2 MHz) land in slots 1-6, slot 0
    // free. Then HF ALL and VHF/UHF, and This band only on 20m, 33cm, 23cm, LoRa 868 and 2m. The import left in the
    // LoRa/33cm slot (140-450 MHz) is then used by no band, since the VHF/UHF made here wins over it.
    #define PRESET(r) (dt_band = -1, dt_go(V_CAL_SETUP, (r)), dt_select(), \
                       attached = PART_OPEN, push(), attached = PART_SHORT, push(), attached = PART_LOAD, push())
    { char b[200];
      for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
      IMPORT(1, 50000, 900000000); IMPORT(2, 140000000, 450000000); IMPORT(3, 144000000, 148000000);
      IMPORT(4, 420000000, 450000000); IMPORT(5, 3500000, 54000000); IMPORT(6, 18000000, 18200000);
      dt_install_starters();
      expect("LoRa/33cm has no calibration and an import holds its slot: its starter goes into the free slot 0",
             slot_used[0] && slots[0]._reserved == DT_CAL_STARTER && slots[0]._cal_frequency0 == 800000000);
      expect("so 33cm and LoRa 915 read on the starter, not NO CAL", dt_band_cal_slot(14) == 0 && dt_band_cal_slot(18) == 0);
      PRESET(0);
      expect("HF ALL replaces the starter in its slot without asking", U.view == V_CAL_DONE && slots[0]._cal_frequency0 == 1500000);
      PRESET(1);
      expect("VHF/UHF replaces the import in its slot without asking", U.view == V_CAL_DONE && slots[1]._cal_frequency0 == 45000000);
      { static const int8_t band[] = {5, 14, 15, 17}, want[] = {6, 3, 4, 5};   // 20m, 33cm, 23cm, LoRa 868: narrowest import first
        for (int k = 0; k < 4; k++) {
          BAND_ONLY(band[k]);
          snprintf(b, sizeof b, "%s goes to slot %d (saved to slot %d)", dt_bands[band[k]].name, want[k], dt_band_cal_slot(band[k]));
          expect(b, dt_band_cal_slot(band[k]) == want[k] && OWN_SLOTS(band[k]) == 1);
        } }
      CAL_ONLY_SEL(11); dt_select();
      expect("2m: every band slot holds a band calibration, and the import in slot 2 is no band's: it starts at once",
             U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      expect("2m goes to slot 2, and 20m keeps its own", dt_band_cal_slot(11) == 2 && OWN_SLOTS(5) == 1 && dt_band_cal_slot(5) == 6);
      BAND_ONLY(3);
      expect("40m takes the old fixed slot 6 (20m back on HF ALL)", dt_band_cal_slot(3) == 6 && dt_band_cal_slot(5) == 0);
      CAL_ONLY_SEL(11); dt_select();
      expect("2m again starts at once, into its own slot", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      snprintf(b, sizeof b, "line 15: 40m and 2m are both still there (40m slot %d, 2m slot %d)", dt_band_cal_slot(3), dt_band_cal_slot(11));
      expect(b, OWN_SLOTS(3) == 1 && OWN_SLOTS(11) == 1 && dt_band_cal_slot(3) == 6 && dt_band_cal_slot(11) == 2);
      // LoRa/33cm would now replace 2m's calibration in its slot: it asks, as This band only does
      dt_band = -1; dt_go(V_CAL_SETUP, 2); dt_select(); dt_build_model();
      snprintf(b, sizeof b, "LoRa/33cm asks before replacing 2m's calibration: \"%s\"", M.note ? M.note : "-");
      expect(b, U.view == V_CAL_SETUP && U.cal_armed && M.note && !strcmp(M.note, "Replaces what 2m uses. START again."));
      expect("...and its row says press again", M.items[2].value && !strcmp(M.items[2].value, "press again"));
      dt_move(1); dt_move(-1); dt_build_model();
      expect("moving away and back cancels it", U.view == V_CAL_SETUP && !U.cal_armed && M.items[2].value && strcmp(M.items[2].value, "press again"));
      dt_select(); dt_select();
#ifdef DT_CAL_EVERYTHING
      // DT-2.0: 33cm and LoRa 868 have calibrations of their own inside LoRa/33cm's range. A whole
      // range replaces those (section 35), and names them first: a second question here
      dt_build_model();
      snprintf(b, sizeof b, "START again: it then names the band calibrations inside its range: \"%s\"", M.note ? M.note : "-");
      expect(b, U.view == V_CAL_SETUP && U.cal_armed == 2 && M.note && !strcmp(M.note, "Replaces your 33cm calibration and 1 more. START again."));
      dt_select();
#endif
      expect("START again begins it", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      expect("LoRa/33cm in its slot, and 2m back on VHF/UHF", slots[2]._cal_frequency0 == 800000000 && dt_band_cal_slot(11) == 1);
#ifdef DT_CAL_EVERYTHING
      snprintf(b, sizeof b, "33cm and LoRa 868 use it now, their own calibrations gone (slots %d, %d); 23cm and 40m keep theirs", dt_band_cal_slot(14), dt_band_cal_slot(17));
      expect(b, dt_band_cal_slot(14) == 2 && dt_band_cal_slot(17) == 2 && OWN_SLOTS(14) == 0 && OWN_SLOTS(17) == 0 && OWN_SLOTS(15) == 1 && OWN_SLOTS(3) == 1);
#endif
      // A preset over a band calibration inside its own range, or over its own range again, starts at once
      slots[2]._cal_frequency0 = 889000000; slots[2]._cal_frequency1 = 941000000;   // a 33cm band calibration
      dt_band = -1; dt_go(V_CAL_SETUP, 2); dt_select();
#ifdef DT_CAL_EVERYTHING
      // DT-2.0: it is one of the calibrations inside the range, wherever it is stored: named first
      dt_build_model();
      snprintf(b, sizeof b, "LoRa/33cm over a 33cm band calibration in its slot names it: \"%s\"", M.note ? M.note : "-");
      expect(b, U.view == V_CAL_SETUP && U.cal_armed == 2 && M.note && !strcmp(M.note, "Replaces your 33cm calibration too. START again."));
      dt_select();
      expect("START again begins it (33cm gets the new one)", U.view == V_CAL_STEP && !U.cal_armed);
#else
      expect("LoRa/33cm over a 33cm band calibration in its slot starts at once (33cm gets the new one)", U.view == V_CAL_STEP && !U.cal_armed);
#endif
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      dt_band = -1; dt_go(V_CAL_SETUP, 0); dt_select();
#ifdef DT_CAL_EVERYTHING
      dt_build_model();
      snprintf(b, sizeof b, "HF ALL again: 40m has its own calibration inside it, so it asks: \"%s\"", M.note ? M.note : "-");
      expect(b, U.view == V_CAL_SETUP && U.cal_armed == 2 && M.note && !strcmp(M.note, "Replaces your 40m calibration too. START again."));
      dt_select();
      expect("START again begins it", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
      expect("HF ALL saved, and 40m uses it", dt_band_cal_slot(3) == 0 && OWN_SLOTS(3) == 0);
#else
      expect("HF ALL again starts at once", U.view == V_CAL_STEP && !U.cal_armed);
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
#endif
    }
    #undef PRESET
    #undef CAL_ONLY_SEL
    #undef IMPORT
    #undef FACTORY
    #undef BAND_ONLY
    #undef OWN_SLOTS
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); attached = PART_ANTENNA; }

#ifdef DT_CUSTOM_RANGE
  printf("21. Custom range: a band the user types (DT-2.0)\n");
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[200];
    uint8_t cfg_band = DT_CFG_BAND; int8_t itu = dt_itu;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    // A unit with HF ALL and VHF/UHF calibrated here, nothing else, and no custom range yet
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    for (int i = 0; i < 2; i++) { dt_band = -1; dt_go(V_CAL_SETUP, i); dt_select();
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); }
    attached = PART_ANTENNA;
    expect("HF ALL and VHF/UHF are calibrated", slot_used[0] && slot_used[1] && slots[0]._cal_frequency1 == 31000000 && slots[1]._cal_frequency0 == 45000000);
    memset(fake_flash, 0xA5, sizeof fake_flash);                  // leftovers in the page, as on a unit new to saved results
    custom_reboot();
    expect("leftovers in the page are no custom range", !dt_custom_lo && !dt_custom_hi && dt_saved_count() == 0);

    // The row in the band list
    dt_go(V_GROUPS, 0); dt_build_model();
    expect("BANDS lists the four groups and Custom range", M.n_items == DT_GROUPS + 1 && !strcmp(M.items[DT_GROUPS].label, "Custom range") && dt_list_len() == DT_GROUPS + 1);
    expect("...which says it is not set yet", M.items[DT_GROUPS].value && !strcmp(M.items[DT_GROUPS].value, "type your own"));
    dt_render(); expect("the list and its note fit", !dt_gfx_overflow());
    shot("groups_custom_unset");
    for (int i = 0; i < DT_GROUPS; i++) jog(1);
    expect("the jog reaches it", U.view == V_GROUPS && U.sel == DT_GROUPS);
    push(); expect_view(V_CUSTOM, 0);
    dt_build_model();
    expect("Custom range: Start, End, Use this range", M.n_items == 3 && !strcmp(M.title, "CUSTOM RANGE") && !strcmp(M.items[0].label, "Start") && !strcmp(M.items[1].label, "End") && !strcmp(M.items[2].label, "Use this range"));
    expect("nothing typed yet", !strcmp(M.items[0].value, "not set") && !strcmp(M.items[1].value, "not set") && !M.items[2].value && M.note && strstr(M.note, "Type where the sweep starts"));
    expect("it has a help page", M.help);
    shot("custom_unset");

    // Use with nothing typed, the keypad, and what it refuses
    jog(1); jog(1); push(); dt_build_model();
    expect("Use this range with nothing typed: says what is missing, stays", U.view == V_CUSTOM && U.cu_err == 1 && !strcmp(M.note, "Type a start and an end first.") && M.items[2].value_warn);
    row(0, list_row_h()); expect_view(V_KEYPAD, 0); dt_build_model();
    expect("the number pad says START, with kHz and MHz", U.kp_target == 2 && !strcmp(M.title, "ENTER START") && !strcmp(M.keys[1], "kHz") && !strcmp(M.keys[2], "MHz") && !M.keys[3]);
    shot("custom_keypad_start");
    strcpy(U.kp, "5"); keyl("kHz"); dt_build_model();
    expect("5 kHz refused with a reason", U.view == V_KEYPAD && M.kp_err && !strcmp(M.kp_err, "Too low: 10 kHz or more") && !U.cu_lo);
    strcpy(U.kp, "9000"); keyl("MHz"); expect("9 GHz refused", U.view == V_KEYPAD && U.kp_err && !U.cu_lo);
    U.kp[0] = 0; keyl("MHz"); expect("nothing typed: back, nothing changed", U.view == V_CUSTOM && U.sel == 0 && !U.cu_lo);
    row(0, list_row_h()); keyl("BACK"); expect("BACK from the pad: back on Start", U.view == V_CUSTOM && U.sel == 0 && !U.cu_lo);
    row(0, list_row_h()); long_push(); expect("...and so does a long press", U.view == V_CUSTOM && U.sel == 0);
    row(0, list_row_h()); strcpy(U.kp, "14.5"); keyl("MHz");
    expect("Start typed: 14.5 MHz, and the highlight moves on to End", U.view == V_CUSTOM && U.cu_lo == 14500000 && U.sel == 1 && !U.cu_err);
    push(); dt_build_model(); expect("a push on End opens its pad", U.view == V_KEYPAD && U.kp_target == 3 && !strcmp(M.title, "ENTER END"));
    strcpy(U.kp, "13500"); keyl("kHz");
    expect("End typed in kHz: 13.5 MHz, the highlight moves on to Use this range", U.view == V_CUSTOM && U.cu_hi == 13500000 && U.sel == 2);
    push(); dt_build_model();
    expect("the end below the start: refused, and it says why", U.view == V_CUSTOM && U.cu_err == 2 && !strcmp(M.note, "The end has to be above the start.") && !dt_custom_hi);
    shot("custom_end_below_start");
    custom_type("13.5", "13.505"); push(); dt_build_model();
    expect("5 kHz wide: refused as too narrow", U.view == V_CUSTOM && U.cu_err == 3 && strstr(M.note, "10 kHz or more") && !dt_custom_hi);
    row(1, list_row_h()); strcpy(U.kp, "14.5"); keyl("MHz"); dt_build_model();
    expect("typing a new end clears the message", U.view == V_CUSTOM && !U.cu_err && !strcmp(M.items[0].value, "13.500 MHz") && !strcmp(M.items[1].value, "14.500 MHz"));
    expect("Use this range names the calibration it will measure with", M.items[2].value && !strcmp(M.items[2].value, "HF ALL") && !M.items[2].value_warn);
    expect("nothing is kept until it is used", !dt_custom_lo && !dt_custom_hi);
    shot("custom_typed");

    // Use it: Antenna Check on exactly that range
    { int w0 = flash_writes, c0 = config_saves;
      push();
      expect("Use this range: Antenna Check", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM);
      expect("swept exactly as typed, no half band added", frequency0 == 13500000 && frequency1 == 14500000);
      expect("kept with one flash write", dt_custom_lo == 13500000 && dt_custom_hi == 14500000 && flash_writes == w0 + 1);
      expect("the power-on band is the custom range (stored as 31, never as a list index)", DT_BAND_NUM == 31 && config_saves == c0 + 1); }
    loop_once(); dt_build_model();
    expect("the HF ALL calibration covers it", dt_cal_ok() && M.cal == 1 && !M.uncal);
    expect("it is named Custom, edges at both ends of the sweep", M.band && !strcmp(M.band, "Custom") && M.band_lo == 13500000 && M.band_hi == 14500000 && M.f0 == 13500000 && M.f1 == 14500000);
    snprintf(b, sizeof b, "the antenna's dip is found in it (%.3f MHz, SWR %.2f)", U.res.f_dip / 1e6, U.res.swr);
    expect(b, U.have && (U.res.flags & DTM_VALID) && U.res.f_dip > 13950000 && U.res.f_dip < 14150000 && U.res.swr < 1.5f);
    expect("TARGET starts in the middle, MODE says BAND", M.target == 14000000 && M.mode && !strcmp(M.mode, "BAND"));
    expect("the screen fits", !dt_gfx_overflow());
    shot("custom_check");
    push(); dt_build_model(); expect("the jog push (MODE) finds no band plan and leaves the target in the middle", dt_mode == DT_MODE_BAND && M.target == 14000000);
    tap(160, DT_CHECK_TARGET_Y + 10); strcpy(U.kp, "14.2"); keyl("MHz"); dt_build_model();
    expect("a typed TARGET inside the range is taken", U.view == V_CHECK && M.target == 14200000);
    tap(160, DT_CHECK_TARGET_Y + 10); strcpy(U.kp, "3000"); keyl("MHz");
    expect("...and one the H4 cannot reach refused (one outside the range goes there: section 23)", U.view == V_KEYPAD && U.kp_err); keyl("BACK");

    // It shows where a band does
    keyl("MENU"); dt_build_model();
    expect("the main menu names it", U.view == V_MENU && M.items[M_CHECK].value && !strcmp(M.items[M_CHECK].value, "Custom") && !strcmp(M.items[M_SWR].value, "Custom"));
    dt_go(V_MENU, M_SWR); push(); loop_once(); dt_build_model();
    expect("SWR Chart draws the same range", U.view == V_CHART && M.f0 == 13500000 && M.f1 == 14500000 && M.band && !strcmp(M.band, "Custom") && M.chart_n && !dt_gfx_overflow());
    shot("custom_chart");
    keyl("MENU"); dt_go(V_MENU, M_TUNE); push(); loop_once();
    expect("Tune Mode starts on the dip in it", U.view == V_TUNE && U.tune_f > 13950000 && U.tune_f < 14150000 && U.tune_cal >= 0);
    keyl("MENU"); expect("leaving Tune Mode sweeps the custom range again", dt_band == DT_BAND_CUSTOM && frequency0 == 13500000 && frequency1 == 14500000 && sweep_points == SWEEP_POINTS_MAX);
    dt_go(V_GROUPS, 0); dt_build_model();
    dt_render();
    expect("BANDS shows what was typed", M.items[DT_GROUPS].value && !strcmp(M.items[DT_GROUPS].value, "13.500\x83" "14.500 MHz") && !dt_gfx_overflow());
    shot("groups_custom_set");
    row(DT_GROUPS, list_row_h());
    expect("opening it again: the range is filled in and the highlight is on Use this range", U.view == V_CUSTOM && U.sel == 2 && U.cu_lo == 13500000 && U.cu_hi == 14500000);
    { int w0 = flash_writes; push(); expect("used unchanged: no flash write", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && flash_writes == w0); }
    dt_go(V_GROUPS, 0); row(DT_GROUPS, list_row_h()); keyl("BACK"); expect("BACK from Custom range: the band list, on its row", U.view == V_GROUPS && U.sel == DT_GROUPS);
    row(DT_GROUPS, list_row_h()); long_push(); expect("...and a long press too", U.view == V_GROUPS && U.sel == DT_GROUPS);
    row(DT_GROUPS, list_row_h()); row(0, list_row_h()); strcpy(U.kp, "10"); keyl("MHz"); keyl("BACK"); keyl("BACK"); long_push();
    expect("a range typed but not used changes nothing", dt_custom_lo == 13500000 && dt_custom_hi == 14500000);
    dt_open_band(DT_BAND_CUSTOM); loop_once();

    // The arrows
    keyl(DT_KEY_UP); expect("the up arrow goes to the amateur band above its start (20m)", U.view == V_CHECK && dt_band == 5);
    dt_open_band(DT_BAND_CUSTOM); loop_once();
    keyl(DT_KEY_DOWN); expect("the down arrow to the one below (30m)", dt_band == 4);
    expect("the custom range itself is untouched", dt_custom_lo == 13500000 && dt_custom_hi == 14500000);
    expect("a preset still stores its own number", (sim_now += 6000, loop_once(), DT_BAND_NUM == 5));

    // Power off and on
    dt_open_band(DT_BAND_CUSTOM); loop_once();
    custom_reboot(); dt_build_model();
    expect("after a power cycle it starts in Antenna Check on the custom range", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_custom_lo == 13500000 && dt_custom_hi == 14500000 && frequency0 == 13500000 && frequency1 == 14500000);
    shot("custom_poweron");

    // Saved results
    { int n0 = dt_saved_count();
      keyl("SAVE"); dt_build_model();
      expect("SAVE keeps a result of it", U.view == V_SAVED && dt_saved_count() == n0 + 1 && DT_SAVED_AREA[n0].band == 0xFE && DT_SAVED_AREA[n0].f0 == 13500000 && DT_SAVED_AREA[n0].f1 == 14500000);
      expect("...listed as Custom", strstr(M.items[n0].label, "Custom") != NULL && !dt_gfx_overflow());
      shot("custom_saved");
      custom_reboot();
      expect("the range rides along when the page is rewritten", dt_custom_lo == 13500000 && dt_custom_hi == 14500000 && dt_saved_count() == n0 + 1);
      dt_go(V_SAVED, n0); keyl("COMPARE"); loop_once(); dt_build_model();
      expect("COMPARE lays it under a live sweep of the same range", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && U.cmp_seq && M.ref_curve && M.ref_f0 == 13500000);
      shot("custom_compare");
      // another range typed since: COMPARE brings the saved one's range back
      keyl("CLEAR"); custom_type("7", "7.3"); push(); loop_once();
      expect("a new range replaces the old one", dt_band == DT_BAND_CUSTOM && frequency0 == 7000000 && frequency1 == 7300000 && dt_custom_lo == 7000000);
      U.cmp_seq = DT_SAVED_AREA[n0].seq; dt_build_model();
      expect("a result from another range is not drawn under this one", !M.ref_curve && !U.cmp_seq);
      dt_go(V_SAVED, n0); keyl("COMPARE"); loop_once(); dt_build_model();
      expect("COMPARE puts the custom range back to the saved result's", U.view == V_CHECK && dt_custom_lo == 13500000 && dt_custom_hi == 14500000 && frequency0 == 13500000 && M.ref_curve);
      keyl("CLEAR");
      // ten more results: the page is full, the oldest go, the range stays
      dt_select_band(5); loop_once();
      for (int i = 0; i < DT_SAVED_MAX; i++) { dt_go(V_CHECK, 0); loop_once(); dt_saved_add(); }
      custom_reboot();
      expect("a full page of results still carries the range", dt_saved_count() == DT_SAVED_MAX && dt_custom_lo == 13500000 && dt_custom_hi == 14500000);
      dt_saved_delete(0); custom_reboot();
      expect("...and deleting one keeps it", dt_saved_count() == DT_SAVED_MAX - 1 && dt_custom_lo == 13500000); }

    // A range no calibration covers: Calibrate, with This band only for exactly that range
    custom_type("40", "41"); dt_build_model();
    expect("40 to 41 MHz sits between HF and VHF/UHF: Use this range says NO CAL", M.items[2].value && !strcmp(M.items[2].value, "NO CAL") && M.items[2].value_warn);
    dt_render(); shot("custom_no_cal");
    push(); dt_build_model();
    expect("...and opens Calibrate on This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_PRESETS && dt_band == DT_BAND_CUSTOM);
    expect("...which names it Custom", M.n_items == DT_CAL_PRESETS + 1 && !strcmp(M.items[DT_CAL_PRESETS].value, "Custom"));
    shot("custom_cal_setup");
    push(); expect("START begins the steps", U.view == V_CAL_STEP && !strcmp(dt_cal_name, "Custom"));
    expect("calibrating exactly the typed range", frequency0 == 40000000 && frequency1 == 41000000);
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    dt_build_model();
    { int sl = dt_band_cal_slot(DT_BAND_CUSTOM);
      snprintf(b, sizeof b, "saved in a band slot (slot %d), HF ALL and VHF/UHF kept", sl);
      expect(b, U.view == V_CAL_DONE && sl >= DT_CAL_WIDE && slots[sl]._cal_frequency0 == 40000000 && slots[sl]._cal_frequency1 == 41000000 &&
                slots[0]._cal_frequency1 == 31000000 && slots[1]._cal_frequency0 == 45000000); }
    expect("the done screen lists Custom as ready", M.cal_band_n == 1 && !strcmp(M.cal_band_list[0], "Custom") && M.cal_bands && !strcmp(M.cal_bands, "Custom") && !dt_gfx_overflow());
    shot("custom_cal_done");
    keyl("ANTENNA CHECK"); loop_once(); dt_build_model();
    expect("Antenna Check on it, calibrated", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && frequency0 == 40000000 && frequency1 == 41000000 && dt_cal_ok() && M.cal == 1);
    custom_reboot();
    expect("it comes back after a power cycle with its calibration", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && frequency0 == 40000000 && dt_cal_ok());
    // HF ALL again: the done screen adds nothing for a range outside it
    dt_band = -1; dt_go(V_CAL_SETUP, 0); dt_select(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    dt_build_model(); expect("HF ALL's done screen does not list a range outside it", U.view == V_CAL_DONE && M.cal_band_n == 11 && strcmp(M.cal_band_list[M.cal_band_n - 1], "Custom"));
    custom_type("3.5", "4"); push(); dt_band = -1; dt_go(V_CAL_SETUP, 0); dt_select(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    dt_build_model(); expect("...and lists one inside it, after the bands", M.cal_band_n == 12 && !strcmp(M.cal_band_list[11], "Custom") && !strcmp(M.cal_bands, "160m \x83 CB") && !dt_gfx_overflow());

    // Ranges the wide calibrations cover need nothing new
    custom_type("149", "149.2"); push(); loop_once();
    expect("149.0 to 149.2 MHz: straight to Antenna Check on the VHF/UHF calibration", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && frequency0 == 149000000 && frequency1 == 149200000 && dt_cal_ok() && dt_band_cal_slot(DT_BAND_CUSTOM) == 1);
    dt_go(V_GROUPS, 0); dt_build_model();
    expect("its row reads to the kHz above 100 MHz", !strcmp(M.items[DT_GROUPS].value, "149.000\x83" "149.200 MHz") && !dt_gfx_overflow());
    custom_type("446.00625", "446.2"); dt_build_model();
    expect("446.00625 MHz shows as 446.006 MHz", !strcmp(M.items[0].value, "446.006 MHz") && U.cu_lo == 446006250);
    push(); loop_once(); expect("and is swept from exactly what was typed", U.view == V_CHECK && frequency0 == 446006250 && frequency1 == 446200000 && dt_cal_ok());
    custom_type("30", "50"); push();
    expect("30 to 50 MHz crosses the gap between the calibrations: Calibrate, This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_PRESETS);
    keyl("MENU");

    // This band only for another band asks before it takes the slot the custom range uses
    custom_type("40", "41"); push(); loop_once();
    expect("40 to 41 MHz still has its own calibration", U.view == V_CHECK && dt_cal_ok());
    { int sl = dt_band_cal_slot(DT_BAND_CUSTOM);
      // every other band slot holds a band calibration made here, so the next This band only has to replace one
      for (int i = DT_CAL_PRESETS; i < SAVEAREA_MAX; i++) if (i != sl) { slots[i] = slots[sl]; slots[i]._cal_frequency0 = 100000000 + i; slots[i]._cal_frequency1 = 100100000 + i; slot_used[i] = true; }
      int band = -1;                                              // a preset whose This band only would take that slot
      for (int k = DT_BAND_SVC_FIRST; k < DT_BAND_COUNT && band < 0; k++) {
        freq_t lo_, hi_; dt_band = (int8_t)k; dt_view_range(k, &lo_, &hi_);
        if (dt_band_only_slot(lo_, hi_) == sl) band = k;
      }
      snprintf(b, sizeof b, "a preset whose This band only would take the custom range's slot %d (%s)", sl, band >= 0 ? dt_bands[band].name : "none found");
      expect(b, band >= 0);
      if (band >= 0) {
        dt_select_band(band); dt_band = (int8_t)band; dt_go(V_CAL_SETUP, DT_CAL_PRESETS); dt_select(); dt_build_model();
        expect("it asks first, naming Custom", U.view == V_CAL_SETUP && U.cal_armed && M.note && !strcmp(M.note, "Replaces what Custom uses. START again."));
        dt_render(); shot("custom_replace_asks");
      }
      keyl("MENU"); }

    // The kept record: a damaged one is no range, and a preset's number is never taken for it
    custom_type("13.5", "14.5"); push(); loop_once();
    fake_flash[DT_RESULTS_SIZE / 2 - 1] ^= 1; custom_reboot();
    expect("a record that does not add up is ignored: no custom range, no power-on band", !dt_custom_hi && dt_band == -1 && U.view == V_MENU);
    dt_go(V_GROUPS, 0); dt_build_model(); expect("...and BANDS offers to type one", !strcmp(M.items[DT_GROUPS].value, "type your own"));
    DT_SET_BAND(25); custom_type("13.5", "14.5"); push(); DT_SET_BAND(25); custom_reboot();
    expect("a stored band number past the presets is not taken for the custom range", dt_band == -1 && dt_custom_lo == 13500000);
    dt_itu_apply(DT_ITU_R1); dt_open_band(DT_BAND_CUSTOM); loop_once();
    expect("the ITU region does not move it", frequency0 == 13500000 && frequency1 == 14500000);
    dt_itu_apply(itu);

    // Long-press back and help
    dt_go(V_CUSTOM, 0); long_push(); expect("long press backs out of Custom range", U.view == V_GROUPS);
    dt_go(V_CUSTOM, 0); tap(60, 8); expect_view(V_HELP, 0);
    dt_render(); shot("help_custom");                             // (here, not in help_pages(): the screenshots before this keep their numbers)
    expect("help page for CUSTOM: all of it shows", !dt_gfx_overflow() && !dt_help_clipped);
    keyl("BACK"); expect("help and back", U.view == V_CUSTOM);

    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif

#ifdef DT_CAL_EVERYTHING
  printf("22. Everything: one rough calibration for any frequency (DT-2.0)\n");
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[200];
    uint8_t cfg_band = DT_CFG_BAND;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    preset_cal(0); preset_cal(1);
    custom_reboot();
    expect("a unit with HF ALL and VHF/UHF calibrated here, the LoRa starter, and nothing else", slot_used[0] && slot_used[1] && slot_used[2] && slots[2]._reserved == DT_CAL_STARTER && !slot_used[3] && !dt_custom_hi);

    // The row
    dt_band = -1; dt_go(V_CAL_SETUP, 0); dt_build_model();
    expect("Calibrate lists Everything under the three ranges", M.n_items == 4 && !strcmp(M.items[3].label, "Everything") && !strcmp(M.items[3].value, "1.5\x83" "1000 MHz"));
    jog(1); jog(1); jog(1); dt_build_model();
    expect("its note says what it is for", U.sel == 3 && M.note && strstr(M.note, "rough") && strstr(M.note, "custom ranges") && !dt_gfx_overflow());
    dt_render(); shot("cal_setup_everything");

    // Until it is calibrated its slot is a band's slot: four band calibrations still fit
    { static const int8_t bands[] = {3, 5, 10, 12};               // 40m, 20m, 6m, 1.25m
      int seen = 0;
      for (int k = 0; k < 4; k++) { band_only_cal(bands[k]); seen |= 1 << band_own_slot(bands[k]); }
      snprintf(b, sizeof b, "four This band only calibrations take the four band slots, 3 to 6 (slots used: %s%s%s%s)",
               seen & 8 ? "3 " : "", seen & 16 ? "4 " : "", seen & 32 ? "5 " : "", seen & 64 ? "6" : "");
      expect(b, seen == (8 | 16 | 32 | 64));
      expect("each band is on its own", band_own_slot(3) >= 3 && band_own_slot(5) >= 3 && band_own_slot(10) >= 3 && band_own_slot(12) >= 3 &&
                                       dt_band_cal_slot(3) == band_own_slot(3) && dt_band_cal_slot(12) == band_own_slot(12)); }

    // Everything goes to slot 3 and asks before it takes it from the band that has it
    { int owner = -1; static const int8_t bands[] = {3, 5, 10, 12};
      for (int k = 0; k < 4; k++) if (band_own_slot(bands[k]) == 3) owner = bands[k];
      dt_band = -1; dt_go(V_CAL_SETUP, 3); dt_select(); dt_build_model();
      snprintf(b, sizeof b, "Everything asks before it replaces the band calibration in its slot: \"%s\"", M.note ? M.note : "-");
      expect(b, owner >= 0 && U.view == V_CAL_SETUP && U.cal_armed && M.note && strstr(M.note, "Replaces what ") && strstr(M.note, dt_bands[owner].name));
      dt_select();
      expect("START again begins it, over the whole range", U.view == V_CAL_STEP && frequency0 == 1500000 && frequency1 == 1000000000 && !strcmp(dt_cal_name, "EVERYTHING"));
      attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
      dt_build_model();
      expect("saved in slot 3", U.view == V_CAL_DONE && slot_used[3] && slots[3]._cal_frequency0 == 1500000 && slots[3]._cal_frequency1 == 1000000000 && slots[3]._reserved == 0);
      expect("the done screen says it is the rough one, for any range", M.cal_rough && M.cal_band_n == 0 && !strcmp(M.cal_bands, "any, roughly") && !dt_gfx_overflow());
      dt_render(); shot("cal_done_everything");
      expect("HF ALL, VHF/UHF and the other three band calibrations are untouched", slots[0]._cal_frequency1 == 31000000 && slots[1]._cal_frequency0 == 45000000 &&
             slot_used[4] && slot_used[5] && slot_used[6] && slots[4]._cal_frequency1 < 1000000000 && slots[5]._cal_frequency1 < 1000000000 && slots[6]._cal_frequency1 < 1000000000);
      snprintf(b, sizeof b, "%s lost its own calibration and is measured with the next best (slot %d)", dt_bands[owner].name, dt_band_cal_slot(owner));
      expect(b, band_own_slot(owner) < 0 && dt_band_cal_slot(owner) >= 0 && dt_band_cal_slot(owner) != band_own_slot(3)); }

    // The narrowest calibration still wins: the accurate ones where they reach, Everything elsewhere
    expect("20m is on its own calibration or HF ALL, not on Everything", dt_band_cal_slot(5) != 3);
    expect("2m is on VHF/UHF", dt_band_cal_slot(11) == 1);
    expect("LoRa 868 had only the starter, another unit's calibration: now it is on Everything, made on this one", dt_band_cal_slot(17) == 3);
    expect("23cm is past 1 GHz: still none", dt_band_cal_slot(15) < 0);
    dt_go(V_GROUPS, 2); push(); dt_build_model();
    expect("the band list names it", U.view == V_BANDS && M.items[1].value && !strcmp(M.items[1].value, "EVERYTHING") && !M.items[1].value_warn && !dt_gfx_overflow());
    dt_render(); shot("bands_on_everything");

    // What it is for: custom ranges open without calibrating
    custom_type("40", "45"); dt_build_model();
    expect("40 to 45 MHz, between HF and VHF/UHF: Use this range says EVERYTHING", !strcmp(M.items[2].value, "EVERYTHING") && !M.items[2].value_warn);
    dt_render(); shot("custom_on_everything");
    push(); loop_once(); dt_build_model();
    expect("...and it opens Antenna Check, calibrated, with nothing to do first", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && frequency0 == 40000000 && frequency1 == 45000000 && dt_cal_ok() && M.cal == 1);
    custom_type("39", "46"); push(); loop_once();
    expect("a wider one, 39 to 46 MHz: the same, no calibrating", U.view == V_CHECK && frequency0 == 39000000 && frequency1 == 46000000 && dt_cal_ok());
    custom_type("600", "700"); push(); loop_once();
    expect("600 to 700 MHz, between VHF/UHF and LoRa: the same", U.view == V_CHECK && dt_cal_ok() && dt_band_cal_slot(DT_BAND_CUSTOM) == 3);
    custom_type("26", "28"); dt_build_model();
    expect("26 to 28 MHz is inside HF ALL: Use this range says HF ALL", !strcmp(M.items[2].value, "HF ALL"));
    push(); loop_once();
    expect("...and HF ALL is what it is measured with", U.view == V_CHECK && dt_cal_ok() && dt_band_cal_slot(DT_BAND_CUSTOM) == 0 && cal_frequency1 == 31000000);
    custom_type("30", "50"); push(); loop_once();
    expect("30 to 50 MHz crosses from HF into VHF: one sweep on Everything", U.view == V_CHECK && dt_cal_ok() && cal_frequency0 == 1500000 && cal_frequency1 == 1000000000);
    custom_type("1100", "1200"); dt_build_model();
    expect("1100 to 1200 MHz is past it: NO CAL", !strcmp(M.items[2].value, "NO CAL") && M.items[2].value_warn);
    push(); expect("...and Calibrate opens on This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_PRESETS);
    keyl("MENU");

    // With Everything in its slot, This band only keeps to the other three
    band_only_cal(7); band_only_cal(8); band_only_cal(9); band_only_cal(13);     // 15m, 12m, 10m, 70cm
    expect("four more band calibrations never take Everything's slot", slot_used[3] && slots[3]._cal_frequency0 == 1500000 && slots[3]._cal_frequency1 == 1000000000 &&
           band_own_slot(13) >= 4);
    dt_band = -1; dt_go(V_CAL_SETUP, 3); dt_select();
    expect("Everything again starts at once", U.view == V_CAL_STEP && !U.cal_armed); keyl("BACK"); keyl("MENU");

    // A band nothing reaches is still sent to This band only, and one inside a range to that range
    dt_go(V_GROUPS, 1); push(); for (int i = 0; i < 5; i++) jog(1); push();
    expect("23cm: Calibrate opens on This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_PRESETS && dt_band == 15);
    keyl("MENU");

    // The lists name the calibration a band is measured with. One made for a custom range can cover
    // a band's own edges and not the half band each side that is swept with it.
    custom_type("14", "14.35"); push(); loop_once(); band_only_cal(DT_BAND_CUSTOM);
    { int own = band_own_slot(DT_BAND_CUSTOM), bad = -1;
      expect("a custom range on 20m's own edges, calibrated with This band only", own >= 4 && slots[own]._cal_frequency0 == 14000000 && slots[own]._cal_frequency1 == 14350000);
      expect("the custom range is measured with it", dt_band_cal_slot(DT_BAND_CUSTOM) == own && dt_select_band(DT_BAND_CUSTOM) == own);
      for (int k = 0; k < DT_BANDS_ALL; k++) { int named = dt_band_cal_slot(k); if (named != dt_select_band(k) && bad < 0) bad = k; }
      snprintf(b, sizeof b, "every band's list entry names the calibration that band is swept with%s%s", bad >= 0 ? ": not " : "", bad >= 0 ? dt_bands[bad].name : "");
      expect(b, bad < 0);
      expect("20m is swept half a band wider than that calibration: it is not measured with it, and its list entry does not name it",
             dt_band_cal_slot(5) != own && dt_select_band(5) != own); }
    keyl("MENU");
    custom_reboot();
    expect("after a power cycle Everything is still there", slot_used[3] && dt_band_cal_slot(17) == 3);

    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif

#ifdef DT_CUSTOM_RANGE
  printf("23. A TARGET typed outside the sweep takes Antenna Check there (DT-2.0)\n");
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2];
    uint8_t cfg_band = DT_CFG_BAND;
    int cb = -1;
    for (int k = 0; k < DT_BAND_COUNT; k++) if (!strcmp(dt_bands[k].name, "CB")) cb = k;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    preset_cal(0); preset_cal(1); preset_cal(3);          // HF ALL, VHF/UHF and Everything, made here
    custom_reboot();
    #define TYPE_TARGET(txt, unit) do { tap(160, DT_CHECK_TARGET_Y + 10); strcpy(U.kp, txt); keyl(unit); loop_once(); dt_build_model(); } while (0)
    dt_open_band(5); loop_once();
    expect("Antenna Check on 20m", U.view == V_CHECK && dt_band == 5 && dt_cal_ok());
    TYPE_TARGET("14.3", "MHz");
    expect("14.3 MHz is in the sweep on screen: the band stays and the target moves, as before", U.view == V_CHECK && dt_band == 5 && dt_target_freq == 14300000);
    TYPE_TARGET("7.1", "MHz");
    expect("7.1 MHz: Antenna Check goes to 40m", U.view == V_CHECK && dt_band == 3 && dt_cal_ok() && frequency0 < 7100000 && frequency1 > 7100000);
    expect("...with the target on 7.100", dt_target_freq == 7100000 && M.target == 7100000);
    expect("...and 40m is the band it powers up on", DT_BAND_NUM == dt_band_cfg(3));
    dt_render(); shot("target_to_band");
    TYPE_TARGET("490", "MHz");
    expect("490 MHz is in no band: a custom range 5% either side of it, 465.5 to 514.5 MHz", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM &&
           dt_custom_lo == 465500000 && dt_custom_hi == 514500000 && frequency0 == 465500000 && frequency1 == 514500000);
    expect("...measured with Everything, with nothing to calibrate, the target on 490.000", dt_cal_ok() && dt_band_cal_slot(DT_BAND_CUSTOM) == 3 &&
           dt_target_freq == 490000000 && M.target == 490000000 && M.band && !strcmp(M.band, "Custom"));
    dt_render(); shot("target_to_custom");
    TYPE_TARGET("27.3", "MHz");
    expect("27.3 MHz is inside CB and beside 10m: CB", cb >= 0 && U.view == V_CHECK && dt_band == cb && dt_target_freq == 27300000);
    TYPE_TARGET("30.4", "MHz");
    expect("30.4 MHz is in the half band swept above 10m: 10m", U.view == V_CHECK && dt_band == 9 && dt_target_freq == 30400000);
    TYPE_TARGET("26.5", "MHz");
    expect("26.5 MHz, between the bands: a range around it, measured with HF ALL", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_custom_lo == 25175000 &&
           dt_custom_hi == 27825000 && dt_band_cal_slot(DT_BAND_CUSTOM) == 0 && dt_cal_ok() && dt_target_freq == 26500000);
    TYPE_TARGET("28", "MHz");
    expect("28 MHz from there: 10m", U.view == V_CHECK && dt_band == 9 && dt_target_freq == 28000000);
    TYPE_TARGET("1270", "MHz");
    expect("1270 MHz is 23cm, which nothing calibrated reaches: Calibrate opens on This band only", U.view == V_CAL_SETUP && dt_band == 15 && U.sel == DT_CAL_PRESETS);
    keyl("MENU"); dt_open_band(5); loop_once();
    TYPE_TARGET("5", "kHz");
    expect("5 kHz is refused: too low", U.view == V_KEYPAD && U.kp_err && !strcmp(U.kp_err, "Too low: 10 kHz or more") && dt_band == 5);
    keyl("BACK");
    TYPE_TARGET("0", "MHz");
    expect("0 is too low, not too high", U.view == V_KEYPAD && U.kp_err && !strcmp(U.kp_err, "Too low: 10 kHz or more"));
    keyl("BACK");
    TYPE_TARGET("99999", "MHz");
    expect("99999 MHz is too high", U.view == V_KEYPAD && U.kp_err && !strcmp(U.kp_err, "Too high for the H4") && dt_band == 5);
    keyl("BACK"); expect("BACK: still on 20m", U.view == V_CHECK && dt_band == 5);
    TYPE_TARGET("40", "kHz");
    expect("40 kHz: a range 10 kHz wide (5% would be 4 kHz); nothing calibrated that low, so Calibrate opens for it", U.view == V_CAL_SETUP && dt_band == DT_BAND_CUSTOM &&
           dt_custom_lo == 38000 && dt_custom_hi == 48000 && U.sel == DT_CAL_PRESETS);
    keyl("MENU");
    custom_reboot();
    expect("the range is kept over a power cycle", dt_custom_lo == 38000 && dt_custom_hi == 48000);
    // Tune Mode and Custom range: a typed zero is too low there too
    dt_tune_open(); dt_kp_open(); strcpy(U.kp, "0"); keyl("MHz");
    expect("Tune Mode: 0 is too low, not too high", U.view == V_KEYPAD && U.kp_err && !strcmp(U.kp_err, "Too low: 10 kHz or more"));
    keyl("BACK"); keyl("MENU");
    #undef TYPE_TARGET
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif

#ifdef DT_CAL_EVERYTHING
  printf("24. Everything calibrated while the custom range has its own calibration in slot 3\n");
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[200];
    uint8_t cfg_band = DT_CFG_BAND;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    preset_cal(0); preset_cal(1);
    custom_reboot();
    custom_type("40", "45"); push();                       // nothing covers it: Calibrate, This band only
    expect("40 to 45 MHz: Calibrate opens on This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_PRESETS);
    push(); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    snprintf(b, sizeof b, "its own calibration is saved in slot %d", band_own_slot(DT_BAND_CUSTOM));
    expect(b, U.view == V_CAL_DONE && band_own_slot(DT_BAND_CUSTOM) == 3);
    keyl("ANTENNA CHECK"); loop_once();
    expect("Antenna Check on the custom range", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_cal_ok());
    custom_reboot();                                       // as after installing a new build
    expect("it powers up there", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_cal_ok());
    keyl("BAND"); row(DT_GROUPS, list_row_h()); dt_build_model();
    expect("Custom range: Use this range reads BAND ONLY for a calibration of its own, not a slot number", U.view == V_CUSTOM && M.items[2].value && !strcmp(M.items[2].value, "BAND ONLY"));
    keyl("BACK"); keyl("BACK"); expect("back in Antenna Check", U.view == V_CHECK);
    keyl("MENU"); dt_go(V_MENU, M_CAL); push(); dt_build_model();
    expect("Calibrate lists five rows", U.view == V_CAL_SETUP && M.n_items == 5);
    expect("what is calibrated on this unit shows in green: HF all bands, VHF/UHF and This band only (the custom range has its own)",
           M.items[0].value_good && M.items[1].value_good && M.items[4].value_good);
    expect("LoRa / 33cm (a starter) and Everything (not done) do not", !M.items[2].value_good && !M.items[3].value_good);
    expect("the note says so for the highlighted row", M.note && strstr(M.note, "Calibrated on this unit") && !dt_gfx_overflow());
    jog(1); jog(1); dt_build_model();
    expect("on LoRa / 33cm the note is the usual one", U.sel == 2 && M.note && strstr(M.note, "You need the OPEN"));
    dt_go(V_CAL_SETUP, 3); push(); dt_build_model();
    snprintf(b, sizeof b, "Everything asks first: \"%s\"", M.note ? M.note : "-");
    expect(b, U.view == V_CAL_SETUP && U.cal_armed && M.note && strstr(M.note, "Custom"));
    push();
    expect("START again begins it", U.view == V_CAL_STEP);
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    expect("Everything is saved in slot 3", U.view == V_CAL_DONE && slot_used[3] && slots[3]._cal_frequency0 == 1500000 && slots[3]._cal_frequency1 == 1000000000);
    keyl("MENU"); expect("MENU", U.view == V_MENU);
    dt_go(V_MENU, M_CAL); push(); dt_go(V_CAL_SETUP, 3); dt_build_model();
    expect("Calibrate now shows Everything in green, and says it is calibrated", M.items[3].value_good && M.note && strstr(M.note, "Calibrated on this unit") && !dt_gfx_overflow());
    expect("This band only is no longer green: the custom range's own calibration made way for it", !M.items[4].value_good);
    dt_render(); shot("cal_setup_done_marks");
    keyl("MENU");
    dt_go(V_MENU, M_CHECK); push(); loop_once(); dt_build_model();
    snprintf(b, sizeof b, "Antenna Check from the menu: on the custom range, calibrated (view %d band %d cal %d)", U.view, dt_band, M.cal);
    expect(b, U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_cal_ok() && M.cal == 1);
    keyl("BAND"); expect("BAND opens the list", U.view == V_GROUPS);
    row(DT_GROUPS, list_row_h()); dt_build_model();
    snprintf(b, sizeof b, "Custom range: Use this range says %s", M.items[2].value ? M.items[2].value : "(nothing)");
    expect(b, U.view == V_CUSTOM && M.items[2].value && !strcmp(M.items[2].value, "EVERYTHING"));
    push(); loop_once(); dt_build_model();
    expect("...and opens Antenna Check, calibrated", U.view == V_CHECK && dt_cal_ok() && M.cal == 1 && !M.uncal);
    custom_reboot(); dt_build_model();
    expect("after a power cycle: still calibrated", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_cal_ok());
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif

#ifdef DT_S21
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[240];
    static float osl[3][SWEEP_POINTS_MAX][2];
    uint8_t cfg_band = DT_CFG_BAND;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    thru_auto_skip = 0;
    custom_reboot();                                       // a new unit: the three starters

    printf("25. Calibration steps: a tap on the highlighted step measures (DT-2.0)\n");
    dt_band = -1; dt_go(V_CAL_SETUP, 0); push();
    expect("HF all bands: step 1", U.view == V_CAL_STEP && U.cal_step == 0);
    attached = PART_OPEN;
    tap(160, DT_CAL_ROWS_Y + DT_CAL_ROW_H + 10);
    expect("a tap on a row that is not the step in hand does nothing", U.view == V_CAL_STEP && U.cal_step == 0 && !U.cal_done);
    tap(160, 140);
    expect("nor does a tap on the title", U.cal_step == 0 && !U.cal_done);
    tap(160, DT_CAL_ROWS_Y + 10);
    expect("a tap on the highlighted OPEN row measures it", U.cal_step == 1 && U.cal_done == 1 && !U.cal_warn);
    attached = PART_SHORT; tap(160, DT_CAL_ROWS_Y + DT_CAL_ROW_H + 10);
    expect("the SHORT row the same", U.cal_step == 2 && U.cal_done == 3);
    tap(160, DT_CAL_ROWS_Y + 2 * DT_CAL_ROW_H + 10);
    expect("the SHORT left on at the LOAD step is caught as before", U.cal_step == 2 && U.cal_warn == 2);
    attached = PART_LOAD; tap(160, DT_CAL_ROWS_Y + 2 * DT_CAL_ROW_H + 10);
    expect("...and a tap measures again", U.view == V_CAL_STEP && !U.cal_warn && U.cal_done == 7);

    printf("26. The THRU step: optional, after the calibration is saved (DT-2.0)\n");
    expect("LOAD done: the calibration is saved, complete, with no THRU step in it", U.cal_step == 3 && slot_used[0] && (slots[0]._cal_status & CALSTAT_APPLY) &&
           !(slots[0]._cal_status & CALSTAT_ET) && slots[0]._reserved == 0 && slots[0]._cal_frequency1 == 31000000);
    dt_build_model();
    expect("the THRU step is offered: SKIP and MEASURE, a fourth row", M.screen == DT_SCR_CAL_STEP && M.cal_thru && M.cal_step == 3 && !strcmp(M.cal_name, "HF ALL") &&
           !strcmp(M.keys[0], "SKIP") && !strcmp(M.keys[1], "MEASURE") && !M.keys[2]);
    dt_render(); expect("the THRU step fits its display list", !dt_gfx_overflow()); shot("cal_thru_step");
    keyl("MEASURE"); dt_build_model();                     // the LOAD is still on PORT 1 and nothing is on PORT 2
    expect("MEASURE with no cable to PORT 2: it says PORT 2 hears nothing", U.view == V_CAL_STEP && U.cal_step == 3 && U.cal_warn == 6 && M.cal_warn == 6 && !strcmp(M.keys[1], "MEASURE AGAIN"));
    expect("...and the calibration stays as it was saved", !(slots[0]._cal_status & CALSTAT_ET) && (cal_status & CALSTAT_APPLY) && !(cal_status & CALSTAT_ET));
    dt_render(); expect("the warning fits", !dt_gfx_overflow()); shot("cal_thru_no_signal");
    attached = PART_THRU; tap(160, DT_CAL_ROWS_Y + 3 * DT_CAL_ROW_H + 10); dt_build_model();
    expect("with the cable on both ports (a tap on the THRU row measures too): saved again, with the THRU step", U.view == V_CAL_DONE && (slots[0]._cal_status & CALSTAT_ET) &&
           (slots[0]._cal_status & CALSTAT_APPLY) && slots[0]._reserved == 0 && !U.cal_save_bad && M.cal_thru);
    dt_render(); expect("the end of the steps fits", !dt_gfx_overflow()); shot("cal_done_thru");
    keyl("MENU");
    dt_band = -1; dt_go(V_CAL_SETUP, 1); push();
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
    expect("VHF / UHF: the THRU step again", U.view == V_CAL_STEP && U.cal_step == 3);
    keyl("SKIP"); dt_build_model();
    expect("SKIP: the end of the steps, and the calibration is the one that was saved, without it", U.view == V_CAL_DONE && slot_used[1] && !(slots[1]._cal_status & CALSTAT_ET) &&
           (cal_status & CALSTAT_APPLY) && cal_frequency0 == 45000000 && !M.cal_thru);
    keyl("REDO"); attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push();
    long_push();
    expect("holding the push at the THRU step skips it too", U.view == V_CAL_DONE && !(slots[1]._cal_status & CALSTAT_ET));
    attached = PART_ANTENNA; keyl("MENU");

    printf("27. PORT 2 screens ask for the THRU step when the calibration has none (DT-2.0)\n");
    dt_open_band(11); loop_once();                         // 2m: VHF/UHF, made here, no THRU step
    memcpy(osl, slots[1]._cal_data, sizeof osl);
    dt_go(V_ADV, A_FILTER); push(); dt_build_model();
    expect("Filter Check on 2m: needs the THRU step, and names the calibration it would be added to", U.view == V_FILTER && M.screen == DT_SCR_FILTER && M.s21_need == 1 &&
           M.s21_cal && !strcmp(M.s21_cal, "VHF/UHF") && !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[1], "THRU") && !M.keys[2]);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_needs_thru");
    keyl("THRU"); dt_build_model();
    expect("THRU: the THRU step for VHF/UHF, over its own range and points", U.view == V_CAL_STEP && U.cal_step == 3 && M.cal_thru && !strcmp(M.cal_name, "VHF/UHF") &&
           frequency0 == 45000000 && frequency1 == 475000000 && sweep_points == 201 && (cal_status & CALSTAT_APPLY));
    expect("opened from a PORT 2 screen its way out reads BACK, not SKIP: there is nothing to skip", M.keys[0] && !strcmp(M.keys[0], "BACK") && dt_key_at(&M, DT_W - 2) == 0);
    dt_render(); expect("it fits, and the note under the steps names BACK as well", !dt_gfx_overflow()); shot("thru_from_port2");
    { int was = attached; attached = PART_OPEN; keyl("MEASURE"); dt_build_model();
      expect("with nothing joining the ports the reading is not kept, and the note names this screen's way out", U.view == V_CAL_STEP && U.cal_warn == 6 &&
             !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[1], "MEASURE AGAIN") && !(slots[1]._cal_status & CALSTAT_ET));
      dt_render(); expect("it fits", !dt_gfx_overflow()); shot("thru_from_port2_nothing");
      attached = was; }
    keyl("BACK");
    expect("BACK: back in Filter Check, still asking", U.view == V_FILTER && U.s21_need == 1 && !(slots[1]._cal_status & CALSTAT_ET));
    expect("...with 2m swept as Antenna Check has it", dt_band == 11 && frequency0 == 142000000 && frequency1 == 150000000 && (cal_status & CALSTAT_APPLY));
    push(); expect("a push is the THRU key", U.view == V_CAL_STEP && U.cal_step == 3);
    attached = PART_THRU; keyl("MEASURE"); dt_build_model();
    expect("measured: back in Filter Check, ready to measure", U.view == V_FILTER && !U.s21_need && !M.s21_need && (slots[1]._cal_status & CALSTAT_ET) && slots[1]._reserved == 0 &&
           !strcmp(M.keys[1], "CHART") && !strcmp(M.keys[2], "MEASURE"));
    expect("the three PORT 1 terms of that calibration are what they were", !memcmp(osl, slots[1]._cal_data, sizeof osl));
    keyl("BACK");
    attached = PART_ANTENNA; dt_open_band(17); loop_once(); // LoRa 868: only the built-in starter
    dt_go(V_ADV, A_LOSS); push(); dt_build_model();
    expect("Loss / Gain on LoRa 868: the starter can take the THRU step", U.view == V_CHART && U.chart == DT_CHART_LOSS && M.s21_need == 1 && M.s21_cal && !strcmp(M.s21_cal, "STARTER") &&
           !strcmp(M.keys[1], "THRU") && !M.keys[2] && !M.chart_n);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("loss_needs_thru");
    keyl("THRU"); attached = PART_THRU; keyl("MEASURE"); loop_once(); dt_build_model();
    expect("added: Loss / Gain is live, and the slot is still a starter for PORT 1", U.view == V_CHART && !U.s21_need && (slots[2]._cal_status & CALSTAT_ET) &&
           slots[2]._reserved == DT_CAL_STARTER && M.chart_n == DT_CHART_MAX);
    expect("the cable that was the THRU reads 0.0 dB", fabsf(M.loss_mk) < 0.05f && fabsf(M.loss_pk) < 0.05f);
    keyl("BACK");
    dt_band = 15;                                          // 23cm: nothing calibrated reaches it
    dt_go(V_ADV, A_FILTER); push(); dt_build_model();
    expect("Filter Check on 23cm: not calibrated, CAL", U.view == V_FILTER && M.s21_need == 2 && !strcmp(M.keys[1], "CAL") && !M.keys[2]);
    dt_render(); expect("it fits", !dt_gfx_overflow());
    keyl("CAL"); expect("CAL: Calibrate, on This band only", U.view == V_CAL_SETUP && U.sel == DT_CAL_PRESETS);
    keyl("MENU");

    printf("28. Loss / Gain (DT-2.0)\n");
    attached = PART_BPF; dt_open_band(3); loop_once();     // 40m, with a 40m band-pass between the ports
    dt_go(V_MENU, M_ADV); push(); dt_build_model();
    dt_go(V_ADV, A_LOSS); dt_build_model();
    expect("Advanced: Loss / Gain has a note", M.note && strstr(M.note, "PORT 1 to PORT 2") && !dt_gfx_overflow());
    push(); loop_once(); dt_build_model();
    expect("Loss / Gain on 40m: live, on HF ALL with its THRU step, the band as Antenna Check sweeps it", U.view == V_CHART && M.chart == DT_CHART_LOSS && !M.s21_need &&
           cal_frequency1 == 31000000 && (cal_status & CALSTAT_ET) && frequency0 == 6850000 && frequency1 == 7450000 && M.chart_n == DT_CHART_MAX && !strcmp(M.title, "LOSS / GAIN"));
    snprintf(b, sizeof b, "the marker sits on the middle of the band and reads the filter's loss (%.3f MHz, %.2f dB)", M.mk_f / 1e6, M.loss_mk);
    expect(b, abs((int)M.mk_f - 7150000) < 10000 && fabsf(M.loss_mk + 0.6f) < 0.05f);
    expect("keys: BACK, the band arrows, FILTER and WIDE", !strcmp(M.keys[0], "BACK") && M.keys[1][0] == DT_KEY_DOWN[0] && M.keys[2][0] == DT_KEY_UP[0] && !strcmp(M.keys[3], "FILTER") && !strcmp(M.keys[4], "WIDE"));
    dt_render(); expect("it fits its display list", !dt_gfx_overflow()); shot("loss_band");
    keyl("WIDE"); loop_once(); dt_build_model();
    expect("WIDE: from a third of the band's frequency to a little past three times it", frequency0 == 2383333 && frequency1 == 22343750 && !strcmp(M.keys[4], "BAND"));
    snprintf(b, sizeof b, "the skirts fall away (%.0f and %.0f dB at the ends) and the marker is still on the band (%.2f MHz)", M.ca[0], M.ca[DT_CHART_MAX - 1], M.mk_f / 1e6);
    expect(b, M.ca[0] < -40 && M.ca[DT_CHART_MAX - 1] < -40 && abs((int)M.mk_f - 7150000) < 150000 && M.loss_mk > -3);
    expect("the least loss is found in the passband", fabsf(M.loss_pk + 0.6f) < 0.3f && abs((int)M.loss_pk_f - 7150000) < 300000);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("loss_wide");
    { uint32_t f = M.mk_f; jog(-1); dt_build_model(); expect("wheel up moves the marker up", U.mk_set && M.mk_f > f); }
    tap(DT_CHART_PX + 40, DT_CHART_PY + 100); dt_build_model();
    expect("a tap on the chart puts it there", M.mk_f < 6000000);
    push(); loop_once(); dt_build_model();
    expect("a push goes back to the band, the marker to its middle", !U.s21_wide && frequency0 == 6850000 && abs((int)M.mk_f - 7150000) < 10000);
    keyl(DT_KEY_UP); loop_once(); dt_build_model();
    expect("the up arrow: 30m, set up the same way", U.view == V_CHART && U.chart == DT_CHART_LOSS && dt_band == 4 && !U.s21_need && frequency0 == 10075000 && frequency1 == 10175000 && (cal_status & CALSTAT_ET));
    keyl(DT_KEY_DOWN); loop_once();
    expect("the down arrow: 40m again", dt_band == 3 && frequency0 == 6850000);
    help_fits("Loss / Gain", V_CHART); dt_render(); shot("help_loss");
    U.view = V_CHART; U.dirty = true; loop_once();
    keyl("FILTER"); expect("FILTER: Filter Check", U.view == V_FILTER);
    keyl("CHART"); loop_once();
    expect("...and its CHART key comes back, wide", U.view == V_CHART && U.chart == DT_CHART_LOSS && U.s21_wide && frequency0 == 2383333);
    keyl("BACK");
    expect("BACK: Advanced, on its row, and the band is swept for Antenna Check again", U.view == V_ADV && U.sel == A_LOSS && frequency0 == 6850000 && frequency1 == 7450000);
    attached = PART_FLAT; flat_db = 15; push(); loop_once(); keyl("BAND"); loop_once(); dt_build_model();
    snprintf(b, sizeof b, "an amplifier: a gain, read as one (%.1f dB)", M.loss_mk);
    expect(b, fabsf(M.loss_mk - 15.0f) < 0.05f && fabsf(M.loss_pk - 15.0f) < 0.05f);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("loss_gain");
    // Past 60 dB the H4 cannot tell a loss from nothing connected. Loss / Gain then says "LOSS, AT
    // LEAST 60 dB", as Filter Check says "60 dB or more": the marker reads the same at 61 dB and
    // at 75 dB, and differently at 59 dB. (KJ5HST, #147: 73 dB on 70cm with nothing connected.)
    { uint32_t h75, h61, h59;
      flat_db = -75; loop_once(); dt_build_model(); dt_render(); h75 = area_hash(160, DT_STATUS_H, DT_STATUS_H + 58);
      snprintf(b, sizeof b, "a 75 dB loss is measured as one (%.1f dB at the marker)", M.loss_mk);
      expect(b, fabsf(M.loss_mk + 75.0f) < 0.5f);
      expect("it fits", !dt_gfx_overflow());
      flat_db = -61; loop_once(); dt_build_model(); dt_render(); h61 = area_hash(160, DT_STATUS_H, DT_STATUS_H + 58);
      flat_db = -59; loop_once(); dt_build_model(); dt_render(); h59 = area_hash(160, DT_STATUS_H, DT_STATUS_H + 58);
      expect("the marker reads the same at 61 dB and at 75 dB (at least 60 dB), and 59 dB reads as itself", h75 == h61 && h59 != h61); }
    flat_db = -10; keyl("BACK");

    printf("29. Filter Check (DT-2.0)\n");
    attached = PART_BPF;
    dt_go(V_ADV, A_FILTER); push(); dt_build_model();
    expect("Filter Check opens asking for the filter", U.view == V_FILTER && !M.s21_need && !M.fl_state && !strcmp(M.title, "FILTER CHECK") && M.band && !strcmp(M.band, "40m") &&
           !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[1], "CHART") && !strcmp(M.keys[2], "MEASURE") && !M.keys[3]);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_idle");
    keyl("MEASURE"); dt_build_model();
    expect("a 40m band-pass is called a band-pass", M.fl_state == 1 && M.fl_type == DTM_FILT_BAND);
    snprintf(b, sizeof b, "it passes %.3f to %.3f MHz (6.876 to 7.435 at 3 dB) and loses %.2f dB across 40m (0.65)", M.fl_lo / 1e6, M.fl_hi / 1e6, -M.fl_loss);
    expect(b, fabs(M.fl_lo - 6875500.0) < 8000 && fabs(M.fl_hi - 7435400.0) < 8000 && fabsf(M.fl_loss + 0.65f) < 0.06f && M.fl_inside);
    snprintf(b, sizeof b, "half, twice and three times 40m are named and read: \"%s\" %.0f, \"%s\" %.0f, \"%s\" %.0f dB", M.fl_blk_name[0], M.fl_blk[0], M.fl_blk_name[1], M.fl_blk[1], M.fl_blk_name[2], M.fl_blk[2]);
    expect(b, !strcmp(M.fl_blk_name[0], "80m  3.575 MHz") && !strcmp(M.fl_blk_name[1], "20m  14.300 MHz") && !strcmp(M.fl_blk_name[2], "15m  21.450 MHz") &&
           M.fl_blk[0] < -60 && M.fl_blk[1] < -60 && M.fl_blk[2] < -60);
    expect("afterwards the band is swept for Antenna Check again", dt_band == 3 && frequency0 == 6850000 && frequency1 == 7450000);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_bandpass");
    help_fits("Filter Check", V_FILTER); dt_render(); shot("help_filter");
    keyl("BACK");
    expect("BACK from the help page: Filter Check, the result still there", U.view == V_FILTER && U.fl_state == 1);
    keyl("CHART"); loop_once(); keyl("FILTER"); dt_build_model();
    expect("CHART and back on 40m: the result still there", U.view == V_FILTER && dt_band == 3 && M.fl_state == 1 && M.fl_type == DTM_FILT_BAND);
    keyl("CHART"); loop_once(); keyl(DT_KEY_UP); loop_once(); keyl("FILTER"); dt_build_model();   // Loss / Gain, up one band, FILTER
    snprintf(b, sizeof b, "from Loss / Gain on the next band (%s): 40m's result is gone, it asks for the filter", M.band);
    expect(b, U.view == V_FILTER && dt_band == 4 && !M.fl_state);
    keyl("BACK"); dt_open_band(5); loop_once();            // the same filter, asked about on 20m
    dt_go(V_ADV, A_FILTER); push(); dt_build_model();
    expect("opened on 20m: not 40m's result under 20m's name", U.view == V_FILTER && !M.fl_state);
    push(); dt_build_model();
    snprintf(b, sizeof b, "on 20m (a push measures): the same band-pass, and 20m is not in it (%.0f dB there)", M.fl_loss);
    expect(b, M.fl_type == DTM_FILT_BAND && !M.fl_inside && M.fl_loss < -50 && fabs(M.fl_lo - 6875500.0) < 8000);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_band_blocked");
    keyl("BACK"); dt_open_band(3); loop_once(); dt_go(V_ADV, A_FILTER); push();
    attached = PART_LPF; lpf_fc = 16e6; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "a 16 MHz low-pass: passes up to %.3f MHz, 40m is in it, three times 40m is %.0f dB down", M.fl_hi / 1e6, M.fl_blk[2]);
    expect(b, M.fl_type == DTM_FILT_LOW && fabs(M.fl_hi - 16e6) < 40000 && M.fl_inside && fabsf(M.fl_loss + 0.2f) < 0.05f && fabsf(M.fl_blk[2] + 18.0f) < 1.0f);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_lowpass");
    attached = PART_HPF; hpf_fc = 5e6; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "a 5 MHz high-pass: passes from %.3f MHz, 40m is in it, half of 40m is %.0f dB down", M.fl_lo / 1e6, M.fl_blk[0]);
    expect(b, M.fl_type == DTM_FILT_HIGH && fabs(M.fl_lo - 5e6) < 15000 && M.fl_inside && fabsf(M.fl_blk[0] + 14.9f) < 1.0f);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_highpass");
    attached = PART_FLAT; flat_db = -10; keyl("MEASURE"); dt_build_model();
    expect("a 10 dB attenuator: no filter shape, 10.0 dB", M.fl_type == DTM_FILT_FLAT && fabsf(M.fl_loss + 10.0f) < 0.05f);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_flat");
    attached = PART_ANTENNA; keyl("MEASURE"); dt_build_model();
    expect("nothing between the ports: No signal", M.fl_type == DTM_FILT_NOSIG);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_no_signal");
    keyl("BACK"); dt_open_band(5); loop_once(); dt_go(V_ADV, A_FILTER); push();
    attached = PART_NOTCH; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "a 14.2 MHz trap on 20m: a notch, %.3f to %.3f MHz (13.62 to 14.80), %.0f dB at %.3f MHz, and 20m is in it", M.fl_lo / 1e6, M.fl_hi / 1e6, M.fl_peak, M.fl_f / 1e6);
    expect(b, M.fl_type == DTM_FILT_NOTCH && fabs(M.fl_lo - 13.62e6) < 30000 && fabs(M.fl_hi - 14.80e6) < 30000 && M.fl_peak < -38.0f && M.fl_peak > -46.0f &&   // (45 dB deep, between two points 18 kHz apart)
           abs((int)M.fl_f - 14200000) < 30000 && M.fl_inside);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("filter_notch");
    attached = PART_ANTENNA; keyl("BACK");

    printf("30. Choke Check (DT-2.0)\n");
    dt_go(V_ADV, A_CHOKE); push(); dt_build_model();
    expect("Choke Check lists 160m to 10m, then 6m and 2m, nothing measured", U.view == V_CHOKE && !M.s21_need && M.n_items == 12 && !strcmp(M.items[0].label, "160m") &&
           !strcmp(M.items[9].label, "10m") && !strcmp(M.items[10].label, "6m") && !strcmp(M.items[11].label, "2m") && !strcmp(M.items[5].value, "-") && !strcmp(M.title, "CHOKE CHECK"));
    expect("keys: BACK, UP, DOWN, MEASURE, and a note that says what to do", !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[3], "MEASURE") && M.note && strstr(M.note, "press MEASURE"));
    dt_render(); expect("it fits, note and all", !dt_gfx_overflow()); shot("choke_idle");
    attached = PART_CHOKE; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "a choke that peaks on 20m: 160m %s, 20m %s, 10m %s", M.items[0].value, M.items[5].value, M.items[9].value);
    expect(b, !strcmp(M.items[0].value, "\x81" "17 dB") && !strcmp(M.items[5].value, "\x81" "36 dB") && !strcmp(M.items[9].value, "\x81" "29 dB"));
    expect("squares and colors: 20m five and green (good), 10m three and yellow (okay), 160m one and red (not effective)",
           M.items[5].stars == 5 && M.items[5].value_good && M.items[5].value_warn == 4 && M.items[9].stars == 3 && !M.items[9].value_good &&
           M.items[9].value_warn == 2 && M.items[0].stars == 1 && !M.items[0].value_good && M.items[0].value_warn == 3);
    expect("one sweep did it, and the band is back as Antenna Check has it", dt_band == 5 && frequency0 == 13825000 && frequency1 == 14525000);
    for (int i = 0; i < 5; i++) jog(1);
    dt_build_model();
    snprintf(b, sizeof b, "the note gives the highlighted band's impedance: \"%s\"", M.note ? M.note : "-");
    expect(b, U.sel == 5 && M.note && !strcmp(M.note, "20m: about 6.0 k" OHM ". 30 dB or more is good."));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_measured");
    help_fits("Choke Check", V_CHOKE); dt_render(); shot("help_choke");
    keyl("BACK");
    row(9, DT_CHOKE_ROW_H); loop_once(); dt_build_model();
    expect("a tap on a band's row: Loss / Gain there, wide", U.view == V_CHART && U.chart == DT_CHART_LOSS && dt_band == 9 && U.s21_wide && frequency1 == 31000000 && M.chart_n);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("loss_choke");
    attached = PART_ANTENNA; keyl("BACK");

    // 6m and 2m: their own sweep, on VHF/UHF with its own THRU step
    cal_with(1, 0);                                        // VHF/UHF without the THRU step
    dt_go(V_ADV, A_CHOKE); push(); attached = PART_CHOKE; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "VHF/UHF has no THRU step: HF measured (20m %s), 6m %s and 2m %s", M.items[5].value, M.items[10].value, M.items[11].value);
    expect(b, !strcmp(M.items[5].value, "\x81" "36 dB") && !strcmp(M.items[10].value, "-") && !strcmp(M.items[11].value, "-"));
    for (int i = 0; i < 10; i++) jog(1);
    dt_build_model();
    expect("on 6m: THRU for VHF/UHF, and UP and DOWN still there", U.sel == 10 && M.s21_need == 1 && !strcmp(M.keys[3], "THRU") && !strcmp(M.keys[1], "UP") &&
           M.note && strstr(M.note, "VHF/UHF"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_vhf_thru");
    keyl("THRU"); expect("THRU: the step, for VHF/UHF", U.view == V_CAL_STEP && U.cal_step == 3 && !strcmp(dt_cal_name, "VHF/UHF") && frequency0 == 45000000);
    attached = PART_THRU; push();
    expect("measured: back in Choke Check", U.view == V_CHOKE && (slots[1]._cal_status & CALSTAT_ET));
    for (int i = 0; i < 10; i++) jog(1);
    dt_build_model();
    expect("on 6m, before anything: MEASURE here reads the leads first, and there is no JIG key", U.sel == 10 && !M.keys[4] && !strcmp(M.keys[3], "MEASURE") &&
           M.note && strstr(M.note, "reads the leads first"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_vhf_before");
    for (int i = 0; i < 10; i++) jog(-1);
    attached = PART_CHOKE; keyl("MEASURE"); dt_build_model();    // from an HF row: every row, the leads left in
    snprintf(b, sizeof b, "the same choke: 20m %s, 6m %s, 2m %s (-23 and -14 dB)", M.items[5].value, M.items[10].value, M.items[11].value);
    expect(b, !strcmp(M.items[5].value, "\x81" "36 dB") && !strcmp(M.items[10].value, "\x81" "23 dB") && !strcmp(M.items[11].value, "leads?") && U.multi_swr[11] < -13.5f && U.multi_swr[11] > -14.5f);
    for (int i = 0; i < 11; i++) jog(1);
    dt_build_model();
    // The THRU cable's 0.8 ns, which the choke does not have, is 42 degrees of phase on 2m: the dB
    // stays right, but R comes out below zero (|Z| 552, really 482), so it says the jig is in the way
    snprintf(b, sizeof b, "on 2m R is below zero, and the note says why: \"%s\"", M.note ? M.note : "-");
    expect(b, U.sel == 11 && (U.ck_bad >> 11 & 1) && M.items[11].value_warn && M.note && !strcmp(M.note, "2m: the leads upset this. Shorten them, or BACK and redo."));
    dt_render(); expect("twelve rows fit, note and all", !dt_gfx_overflow()); shot("choke_vhf_measured");
    // A warning is about its own reading: the next one starts without it. And with nothing joined the
    // sign of R is only noise, so it says nothing about the jig
    jog(-1); jog(-1); attached = PART_NOISE; keyl("MEASURE"); dt_build_model();   // (MEASURE from 10m: on 6m and 2m it would read the leads)
    int neg = 0, good = 0;
    for (int i = 0; i < 12; i++) {
      double f = (dt_band_lo(DT_CHOKE_FIRST + i) / 2 + dt_band_hi(DT_CHOKE_FIRST + i) / 2);
      neg += creal(1.0 / part_s21(PART_NOISE, f)) < 0; good += M.items[i].value_good && M.items[i].stars == 5;
    }
    snprintf(b, sizeof b, "nothing joined: R reads below zero on %d bands, no row warns (bits %03x), all %d green", neg, U.ck_bad, good);
    expect(b, neg >= 3 && !U.ck_bad && good == 12 && M.note && strstr(M.note, "30 dB or more is good"));
    dt_render(); expect("it fits", !dt_gfx_overflow());
    attached = PART_CHOKE; keyl("MEASURE");
    expect("the choke again: 2m warns, and only 2m", U.ck_bad == 1 << 11);
    attached = PART_FLAT; flat_db = -10; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "then 10 dB, R above zero on every band: 2m %s, no warning left (bits %03x)", M.items[11].value, U.ck_bad);
    expect(b, !U.ck_bad && !strcmp(M.items[11].value, "\x81" "10 dB") && M.items[11].value_warn == 3 && M.items[11].stars == 1);
    jog(1); jog(1); dt_build_model();
    expect("on 2m, measured with the leads in: the note says so", U.sel == 11 && M.note && strstr(M.note, "leads are still in this reading"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_vhf_leads_in");
    jog(-1); jog(-1);

    // The jig: leads of 0.15 uH, and 0.4 pF across the gap between them
    attached = PART_CHOKE_JIG; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "in the jig, nothing taken out: 20m %s %u, 6m %s %u, 2m %s %u ohm", M.items[5].value, (unsigned)U.multi_f[5],
             M.items[10].value, (unsigned)U.multi_f[10], M.items[11].value, (unsigned)U.multi_f[11]);
    expect(b, !M.keys[4]);
    jog(1); jog(1); keyl("MEASURE"); dt_build_model();
    expect("MEASURE on 2m: step 1, clip the leads together; only BACK and MEASURE", U.sel == 11 && U.ck_step == 1 && M.note && strstr(M.note, "step 1 of 2") &&
           !strcmp(M.keys[0], "BACK") && !strcmp(M.keys[1], "MEASURE") && !M.keys[2]);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_jig_join");
    keyl("MEASURE"); dt_build_model();                     // the choke still between them
    expect("not joined: it says so and stays on step 1", U.ck_step == 1 && U.ck_err == 1 && !(U.ck_jig & 2) && M.note && strstr(M.note, "did not read as joined"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_jig_not_joined");
    attached = PART_JIG; keyl("MEASURE"); dt_build_model();
    expect("joined, both groups: step 2, part them", U.ck_step == 2 && !U.ck_err && (U.ck_jig & 3) == 3 && M.note && strstr(M.note, "Step 2 of 2"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_jig_apart");
    keyl("MEASURE"); dt_build_model();
    expect("still joined: it says so and stays on step 2", U.ck_step == 2 && U.ck_err == 2 && !U.ck_done && M.note && strstr(M.note, "still read as joined"));
    dt_render(); expect("it fits", !dt_gfx_overflow());
    keyl("BACK"); dt_build_model();
    expect("BACK gives the steps up: still Choke Check, nothing kept", U.view == V_CHOKE && !U.ck_step && !U.ck_jig && !U.ck_done && !strcmp(M.keys[3], "MEASURE"));
    attached = PART_JIG; keyl("MEASURE"); keyl("MEASURE"); attached = PART_JIG_APART; keyl("MEASURE"); dt_build_model();
    expect("both steps: done, nothing amiss, and it asks for the choke", U.ck_step == 0 && U.ck_done && (U.ck_jig & 3) == 3 && dt_ck_jig[11][2][0] != 0 && !U.ck_bad &&
           !strcmp(M.items[11].value, "-") && M.note && strstr(M.note, "Leads read. Now put the choke"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_jig_ready");
    attached = PART_CHOKE_JIG; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "the jig taken out: 20m %s %u, 6m %s %u, 2m %s %u ohm (true 6.0 k, 1409, 482)", M.items[5].value, (unsigned)U.multi_f[5],
             M.items[10].value, (unsigned)U.multi_f[10], M.items[11].value, (unsigned)U.multi_f[11]);
    expect(b, !strcmp(M.items[5].value, "\x81" "36 dB") && !strcmp(M.items[10].value, "\x81" "23 dB") && !strcmp(M.items[11].value, "\x81" "14 dB") &&
           abs((int)U.multi_f[5] - 6000) < 30 && abs((int)U.multi_f[10] - 1409) < 5 && abs((int)U.multi_f[11] - 482) < 3);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_jig_measured");
    expect("MEASURE on 2m again is the choke, not the steps", U.ck_done && !U.ck_step && U.multi_state[11] == 1);
    // Long leads: 0.5 uH and 3 pF
    jig_l = 0.5e-6; jig_c = 3e-12;
    U.ck_done = 0; keyl("MEASURE"); attached = PART_JIG; keyl("MEASURE"); attached = PART_JIG_APART; keyl("MEASURE");
    attached = PART_CHOKE_JIG; keyl("MEASURE"); dt_build_model();
    snprintf(b, sizeof b, "long leads: the rows it warns on (bits %03x), on 2m among them, and says so", U.ck_bad);
    expect(b, (U.ck_bad >> 11 & 1) && !(U.ck_bad & 0x1ff) && M.items[11].value_warn && !M.items[11].stars && M.note && strstr(M.note, "2m: the leads upset this"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("choke_jig_long");
    for (int th = 1; th < DT_THEME_COUNT; th++) {          // the four ratings in every theme
      static const char *tn[] = {"", "choke_theme_night", "choke_theme_day", "choke_theme_phosphor", "choke_theme_cb"};
      DT_CFG_THEME = (DT_CFG_THEME & 0xF0) | th; dt_build_model(); dt_render(); expect("it fits", !dt_gfx_overflow()); shot(tn[th]);
    }
    DT_CFG_THEME &= 0xF0; dt_build_model();
    attached = PART_NOISE; keyl("MEASURE"); dt_build_model();
    expect("what the lead readings found stays for the next MEASURE", (U.ck_bad >> 11 & 1) && M.items[11].value_warn == 5 && !M.items[11].stars);
    jig_l = 0.15e-6; jig_c = 0.4e-12;
    keyl("BACK"); dt_go(V_ADV, A_CHOKE); push(); dt_build_model();
    expect("leaving and opening Choke Check again forgets the leads", U.view == V_CHOKE && !U.ck_done && !U.ck_jig && !U.ck_bad);
    for (int i = 0; i < 11; i++) jog(1);
    keyl("MEASURE"); attached = PART_JIG; keyl("MEASURE"); attached = PART_JIG_APART; keyl("MEASURE"); attached = PART_CHOKE_JIG; keyl("MEASURE"); dt_build_model();
    expect("...and with short leads read again, 2m is rated", U.sel == 11 && !U.ck_bad && M.items[11].stars);
    attached = PART_ANTENNA; keyl("BACK");
    slots[0]._cal_status &= (uint16_t)~CALSTAT_ET;         // HF ALL without the THRU step
    dt_go(V_ADV, A_CHOKE); push(); dt_build_model();
    expect("without the THRU step in HF ALL it asks for it", U.view == V_CHOKE && M.s21_need == 1 && !strcmp(M.keys[3], "THRU") && M.note && strstr(M.note, "HF ALL"));
    dt_render(); expect("it fits", !dt_gfx_overflow());
    keyl("THRU"); expect("THRU: the step, for HF ALL", U.view == V_CAL_STEP && U.cal_step == 3 && !strcmp(dt_cal_name, "HF ALL") && frequency0 == 1500000 && frequency1 == 31000000);
    attached = PART_THRU; push();
    expect("measured: back in Choke Check, ready", U.view == V_CHOKE && !U.s21_need && (slots[0]._cal_status & CALSTAT_ET));
    attached = PART_ANTENNA; keyl("BACK");
    slot_used[0] = false; slot_used[3] = false;
    dt_go(V_ADV, A_CHOKE); push(); dt_build_model();
    expect("with nothing calibrated over HF: CAL", M.s21_need == 2 && !strcmp(M.keys[3], "CAL") && M.note && strstr(M.note, "Calibrate HF ALL"));
    keyl("CAL"); expect("...which opens Calibrate on HF all bands", U.view == V_CAL_SETUP && U.sel == 0);
    keyl("MENU");

    printf("31. Everything with the THRU step serves a custom range on PORT 2 (DT-2.0)\n");
    cal_with(0, 1); cal_with(3, 1);                        // HF all bands and Everything, both with the THRU step
    expect("both saved with it", (slots[0]._cal_status & CALSTAT_ET) && (slots[3]._cal_status & CALSTAT_ET) && slots[3]._cal_frequency1 == 1000000000);
    keyl("MENU"); custom_type("40", "45"); push(); loop_once();
    expect("a custom 40 to 45 MHz, on Everything", U.view == V_CHECK && dt_band == DT_BAND_CUSTOM && dt_band_cal_slot(DT_BAND_CUSTOM) == 3);
    attached = PART_FLAT; flat_db = -3;
    dt_go(V_ADV, A_LOSS); push(); loop_once(); dt_build_model();
    expect("Loss / Gain sweeps it as typed, wide or not, and has no WIDE key", U.view == V_CHART && !U.s21_need && frequency0 == 40000000 && frequency1 == 45000000 && !strcmp(M.keys[3], "FILTER") && !M.keys[4]);
    expect("a 3 dB pad reads 3.0 dB", fabsf(M.loss_mk + 3.0f) < 0.05f);
    push(); loop_once(); expect("a push changes nothing there", frequency0 == 40000000 && frequency1 == 45000000);
    keyl("BACK");
    dt_open_band(9); loop_once(); dt_go(V_ADV, A_LOSS); push(); loop_once();
    if (!U.s21_wide) { keyl("WIDE"); loop_once(); }
    expect("10m, wide: Everything shows more of it than HF ALL can, so it is the one used", (cal_status & CALSTAT_ET) && cal_frequency1 == 1000000000 && frequency0 == 9616666 && frequency1 == 90156250);
    keyl("BAND"); loop_once();
    expect("10m, the band: HF ALL, the finer of the two", cal_frequency1 == 31000000 && frequency0 == 27150000 && frequency1 == 30550000);
    attached = PART_ANTENNA; flat_db = -10; keyl("BACK"); keyl("MENU");

    printf("32. Spike repair covers the THRU term (DT-2.0)\n");
    for (int k = 0; k < 4; k++) for (int i = 0; i < 201; i++) {
      current_props._cal_data[k][i][0] = (k == 3 ? 1.2f : 0.1f * k) + 0.0005f * i; current_props._cal_data[k][i][1] = -0.4f + 0.002f * i; }
    cal_sweep_points = 201;
    current_props._cal_data[3][150][0] *= 3; current_props._cal_data[3][150][1] *= 3;
    cal_status &= (uint16_t)~CALSTAT_ET;
    expect("without the THRU step that term is not looked at", dt_cal_repair() == 0 && current_props._cal_data[3][150][0] > 3.0f);
    cal_status |= CALSTAT_ET;
    expect("with it, a spike in the THRU term is taken out", dt_cal_repair() == 1 && fabsf(current_props._cal_data[3][150][0] - (1.2f + 0.0005f * 150)) < 1e-3f);
    expect("...and a clean one is left alone", dt_cal_repair() == 0);
    memset(current_props._cal_data, 0, sizeof current_props._cal_data);

    help_fits("Advanced", V_ADV);
    thru_auto_skip = 1;
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif

#ifdef DT_CAL_EVERYTHING
  printf("33. Calibrate: CLEAR removes one calibration (DT-2.0)\n");
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[200];
    uint8_t cfg_band = DT_CFG_BAND;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    preset_cal(0); preset_cal(3);                          // HF all bands and Everything, made here
    custom_reboot();
    band_only_cal(5);                                      // and 20m on its own
    int own = band_own_slot(5);
    keyl("MENU"); dt_open_band(5); loop_once();
    expect("20m has a calibration of its own and uses it", own >= 4 && dt_band_cal_slot(5) == own && U.view == V_CHECK && dt_cal_ok() && cal_frequency0 == 13825000);
    U.group = 0; dt_go(V_BANDS, 0); dt_build_model();
    snprintf(b, sizeof b, "the HF list says so: 20m %s, 40m %s", M.items[5].value, M.items[3].value);
    expect(b, !strcmp(M.items[5].value, "BAND ONLY") && !strcmp(M.items[3].value, "HF ALL"));
    dt_render(); shot("bands_band_only");
    dt_go(V_MENU, M_CAL); push(); dt_build_model();
    expect("Calibrate, HF all bands highlighted: green, with a CLEAR key before START", U.view == V_CAL_SETUP && M.items[0].value_good && !strcmp(M.keys[3], "CLEAR") && !strcmp(M.keys[4], "START"));
    jog(1); dt_build_model();
    expect("VHF / UHF is a starter: nothing to clear, the four keys as before", U.sel == 1 && !M.items[1].value_good && !strcmp(M.keys[3], "START") && !M.keys[4]);
    dt_go(V_CAL_SETUP, 4); dt_build_model();
    expect("This band only (20m): green, with CLEAR", M.items[4].value_good && !strcmp(M.items[4].value, "20m") && !strcmp(M.keys[3], "CLEAR"));
    keyl("CLEAR"); dt_build_model();
    expect("CLEAR asks first: press again, and nothing is removed yet", U.clr_armed && slot_used[own] && !strcmp(M.items[4].value, "press again") && M.items[4].value_warn && M.note && strstr(M.note, "CLEAR again"));
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("cal_clear_asks");
    jog(-1); dt_build_model();
    expect("moving away forgets it", !U.clr_armed && U.sel == 3 && slot_used[own]);
    jog(1); keyl("CLEAR"); keyl("CLEAR"); loop_once(); dt_build_model();
    expect("CLEAR twice: 20m's own calibration is gone", !slot_used[own] && !U.clr_armed && U.view == V_CAL_SETUP);
    expect("the row is no longer green and has no CLEAR key", !M.items[4].value_good && !strcmp(M.keys[3], "START") && !M.keys[4]);
    expect("20m, the band in use, is on HF ALL now and still calibrated", dt_band_cal_slot(5) == 0 && dt_cal_ok() && cal_frequency0 == 1500000 && cal_frequency1 == 31000000);
    U.group = 0; dt_go(V_BANDS, 0); dt_build_model();
    expect("the HF list says HF ALL for it", !strcmp(M.items[5].value, "HF ALL"));
    dt_go(V_CAL_SETUP, 3); keyl("CLEAR"); push();
    expect("START (or a push) after one CLEAR starts the calibration steps, it does not clear", U.view == V_CAL_STEP && slot_used[3] && !U.clr_armed);
    keyl("BACK");
    dt_go(V_CAL_SETUP, 3); keyl("CLEAR"); keyl("CLEAR"); dt_build_model();
    expect("Everything cleared: its slot is free again", !slot_used[3] && !M.items[3].value_good);
    dt_go(V_CAL_SETUP, 0); keyl("CLEAR"); keyl("CLEAR"); loop_once(); dt_build_model();
    expect("HF all bands cleared: the built-in starter is back in its place, so HF still reads, roughly", slot_used[0] && slots[0]._reserved == DT_CAL_STARTER && !M.items[0].value_good &&
           dt_band_cal_slot(5) == 0 && dt_cal_ok() && M.cal == 2);
    keyl("MENU");
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif
#ifndef DT_V2
  printf("34. A band with no calibration: a number, and no verdict on it (DT-2.0)\n");
  // TrashHauler, #147: 23cm with nothing calibrated read "1.42 GOOD" in green. An uncalibrated
  // reading can be low or high whatever the antenna is, so it is shown in gray, with NO CAL where
  // the verdict (GOOD, OK, HIGH) would be.
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[200];
    uint8_t cfg_band = DT_CFG_BAND;
    double fr = res[0].fr, rr = res[0].rr, q = res[0].q; int n = n_res;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    custom_reboot();                                       // the starters only: none of them reaches 23cm
    n_res = 1; res[0].fr = 1268e6; res[0].rr = 68; res[0].q = 16;   // a good 23cm antenna
    band_only_cal(15);
    int own = band_own_slot(15);
    keyl("MENU"); dt_open_band(15); loop_once(); loop_once(); dt_build_model(); dt_render();
    snprintf(b, sizeof b, "23cm calibrated, a good antenna: %.2f, and a verdict in green (%d green pixels)", M.t_swr, green_px(DT_STATUS_H, DT_STATUS_H + 100));
    expect(b, own >= 0 && U.view == V_CHECK && !M.uncal && M.t_swr < 1.5f && green_px(DT_STATUS_H, DT_STATUS_H + 100) > 50);
    dt_go(V_MENU, M_CAL); push(); dt_go(V_CAL_SETUP, 4); keyl("CLEAR"); keyl("CLEAR"); loop_once();
    expect("its calibration cleared: nothing covers 23cm now", !slot_used[own] && dt_band_cal_slot(15) < 0);
    dt_go(V_CHECK, 0); loop_once(); loop_once(); dt_build_model(); dt_render();
    snprintf(b, sizeof b, "Antenna Check there: still a low number (%.2f), nothing green beside it (%d green pixels), no stars", M.t_swr, green_px(DT_STATUS_H, DT_STATUS_H + 100));
    expect(b, U.view == V_CHECK && dt_band == 15 && M.uncal && M.t_swr < 1.5f && !M.stars && green_px(DT_STATUS_H, DT_STATUS_H + 100) == 0);
    expect("it fits", !dt_gfx_overflow()); shot("check_uncal_low");
    keyl("MENU"); dt_go(V_MENU, M_TUNE); push(); loop_once(); loop_once(); dt_build_model(); dt_render();
    snprintf(b, sizeof b, "Tune Mode there (%u Hz): not calibrated (%d), SWR %.2f, nothing green on it, the meter bar included (%d green pixels)", (unsigned)M.tune_f, M.uncal, M.swr, green_px(DT_STATUS_H, DT_KEYS_Y));
    expect(b, U.view == V_TUNE && M.uncal && M.swr < 1.5f && green_px(DT_STATUS_H, DT_KEYS_Y) == 0);
    expect("it fits", !dt_gfx_overflow()); shot("tune_uncal_low");
    keyl("MENU");
    n_res = n; res[0].fr = fr; res[0].rr = rr; res[0].q = q;
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif
#ifdef DT_CAL_EVERYTHING
  printf("35. A whole range replaces the older band calibrations inside it (DT-2.0)\n");
  // A band with a calibration of its own keeps using it after its whole range is calibrated again:
  // the narrowest wins. Made another day, with other cables, it then gives readings nobody can
  // explain. So HF all bands, VHF / UHF and LoRa / 33cm replace the calibrations made on this unit
  // inside them, naming them first. Everything, the rough one, replaces nothing.
  { properties_t keep[SAVEAREA_MAX]; bool used[SAVEAREA_MAX]; uint16_t page[DT_RESULTS_SIZE / 2]; char b[200];
    uint8_t cfg_band = DT_CFG_BAND;
    memcpy(keep, slots, sizeof keep); memcpy(used, slot_used, sizeof used); memcpy(page, fake_flash, sizeof page);
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = false;
    memset(fake_flash, 0xFF, sizeof fake_flash);
    preset_cal(0); preset_cal(3);                          // HF all bands and Everything, made here
    custom_reboot();
    band_only_cal(5); band_only_cal(3); band_only_cal(11); // then 20m, 40m and 2m, each on its own
    int s20 = band_own_slot(5), s40 = band_own_slot(3), s2m = band_own_slot(11);
    snprintf(b, sizeof b, "as set up: 20m, 40m and 2m each use a calibration of their own (slots %d, %d, %d)", s20, s40, s2m);
    expect(b, s20 > 3 && s40 > 3 && s2m > 3 && dt_band_cal_slot(5) == s20 && dt_band_cal_slot(3) == s40 && dt_band_cal_slot(11) == s2m);
    keyl("MENU"); dt_open_band(5); loop_once();
    dt_go(V_MENU, M_CAL); push(); dt_go(V_CAL_SETUP, 0); keyl("START"); dt_build_model();
    snprintf(b, sizeof b, "START on HF all bands asks first, naming them: \"%s\"", M.note ? M.note : "-");
    expect(b, U.view == V_CAL_SETUP && U.cal_armed == 2 && M.note && !strcmp(M.note, "Replaces your 40m calibration and 1 more. START again.") &&
           !strcmp(M.items[0].value, "press again") && M.items[0].value_warn);
    expect("nothing is removed yet", slot_used[s20] && slot_used[s40]);
    dt_render(); expect("it fits", !dt_gfx_overflow()); shot("cal_range_replaces");
    jog(1); jog(-1); dt_build_model();
    expect("moving away and back cancels it", U.sel == 0 && !U.cal_armed && strcmp(M.items[0].value, "press again"));
    keyl("START"); keyl("START");
    expect("START, and START again, begins the steps", U.view == V_CAL_STEP && U.cal_step == 0 && U.cal_inner == ((1 << s20) | (1 << s40)));
    attached = PART_OPEN; push(); keyl("BACK");
    expect("leaving before the last step removes nothing", U.view == V_CAL_SETUP && slot_used[s20] && slot_used[s40] && dt_band_cal_slot(5) == s20);
    dt_go(V_CAL_SETUP, 0); keyl("START"); keyl("START");
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    expect("the three steps done: HF ALL is saved, and 20m's and 40m's own calibrations are gone",
           slot_used[0] && slots[0]._reserved == 0 && slots[0]._cal_frequency0 == 1500000 && !slot_used[s20] && !slot_used[s40] && !U.cal_inner);
    expect("20m and 40m use the new HF ALL; 2m, outside HF, keeps its own", dt_band_cal_slot(5) == 0 && dt_band_cal_slot(3) == 0 && slot_used[s2m] && dt_band_cal_slot(11) == s2m);
    expect("the calibration in use is the new one", dt_cal_ok() && cal_frequency0 == 1500000 && cal_frequency1 == 31000000);
    keyl("MENU"); dt_go(V_CAL_SETUP, 0); keyl("START");
    expect("HF all bands again, with nothing of its own inside: starts at once", U.view == V_CAL_STEP && !U.cal_inner);
    keyl("BACK");
    band_only_cal(5); s20 = band_own_slot(5);
    keyl("MENU"); dt_go(V_CAL_SETUP, 0); keyl("START"); dt_build_model();
    snprintf(b, sizeof b, "one calibration inside is named alone: \"%s\"", M.note ? M.note : "-");
    expect(b, U.cal_armed == 2 && M.note && !strcmp(M.note, "Replaces your 20m calibration too. START again."));
    jog(1); jog(1); jog(1); dt_build_model();
    expect("Everything highlighted: nothing armed", U.sel == 3 && !U.cal_armed);
    keyl("START");
    expect("Everything, the rough one, does not ask and will replace nothing", U.view == V_CAL_STEP && !U.cal_inner);
    attached = PART_OPEN; push(); attached = PART_SHORT; push(); attached = PART_LOAD; push(); attached = PART_ANTENNA;
    expect("Everything calibrated: 20m and 2m keep their own", slot_used[s20] && slot_used[s2m] && dt_band_cal_slot(5) == s20 && dt_band_cal_slot(11) == s2m);
    // One that is no band's own: made for a custom range that has since been changed
    slots[s20]._cal_frequency0 = 5000000; slots[s20]._cal_frequency1 = 6000000;
    keyl("MENU"); dt_go(V_CAL_SETUP, 0); keyl("START"); dt_build_model();
    snprintf(b, sizeof b, "one inside HF that is no band's own is called older: \"%s\"", M.note ? M.note : "-");
    expect(b, U.cal_armed == 2 && M.note && !strcmp(M.note, "Replaces your older calibration too. START again."));
    jog(1); jog(-1);
    // A band calibration from the card or from the stock firmware is not one made here: left alone
    slots[s20]._reserved = DT_CAL_FROM_SD;
    dt_go(V_CAL_SETUP, 0); keyl("START");
    expect("one restored from the card is not replaced, and is not asked about", U.view == V_CAL_STEP && !U.cal_inner);
    keyl("BACK"); keyl("MENU");
    memcpy(slots, keep, sizeof keep); memcpy(slot_used, used, sizeof used); memcpy(fake_flash, page, sizeof page);
    DT_CFG_BAND = cfg_band; attached = PART_ANTENNA;
    custom_reboot();
  }
#endif
#ifdef DT_RES_MARK
  printf("36. Smith and R + jX charts: where X crosses zero (#76)\n");
  { char b[160];
    #define RES_SNAP(n) (dt_build_model(), dt_render(), expect(n " fits its display list", !dt_gfx_overflow()), shot(n))
    attached = PART_ANTENNA; n_res = 1; res[0] = (typeof(res[0])){14.05e6, 60, 12};
    dt_select_band(5); dt_band = 5;
    U.chart_adv = 1; U.chart = DT_CHART_SMITH; U.mk_set = 0; dt_go(V_CHART, 0); loop_once(); dt_build_model();
    snprintf(b, sizeof b, "the 20m dipole: one resonance, %.4f MHz, R %.1f, SWR %.2f, Smith at %.3f", M.res_f / 1e6, M.res_r, M.res_swr, M.res_x[0]);
    expect(b, M.cal && M.res_n == 1 && M.res_sel == 0 && fabs((double)M.res_f - 14.05e6) < 5e3 && fabsf(M.res_r - 60) < 1 &&
           fabsf(M.res_swr - 1.2f) < 0.02f && fabsf(M.res_x[0] - 10.0f / 110) < 0.01f);
    RES_SNAP("res_smith");
    keyl("CHART"); loop_once(); dt_build_model();
    expect("R + jX: the same one, a third of the way along the 20m view", U.chart == DT_CHART_RX && M.res_n == 1 && fabs((double)M.res_f - 14.05e6) < 5e3 &&
           fabsf(M.res_x[0] - (14.05f - 13.825f) / 0.7f) < 0.01f);
    RES_SNAP("res_rx");
    keyl("CHART"); loop_once(); dt_build_model();
    expect("the SWR chart has no marks", U.chart == DT_CHART_SWR && !M.res_n);
    // A 40m / 20m fan dipole on a typed range, 5 to 16 MHz: two series resonances, a parallel one between
    { freq_t lo0 = dt_custom_lo, hi0 = dt_custom_hi;
      n_res = 2; res[0] = (typeof(res[0])){7.10e6, 55, 14}; res[1] = (typeof(res[1])){14.20e6, 65, 14};
      dt_custom_lo = 5000000; dt_custom_hi = 16000000; dt_open_band(DT_BAND_CUSTOM); loop_once();
      U.chart_adv = 1; U.chart = DT_CHART_RX; U.mk_set = 1; dt_go(V_CHART, 0); loop_once();
      U.mk = (uint8_t)((14.2 - 5.0) / 11.0 * (DT_CHART_MAX - 1) + 0.5); dt_build_model();
      snprintf(b, sizeof b, "three crossings (%d), the line under the chart is the one nearest the marker: %.4f MHz", M.res_n, M.res_f / 1e6);
      expect(b, M.cal && M.res_n == 3 && M.res_sel == 2 && fabs((double)M.res_f - 14.2e6) < 60e3);
      RES_SNAP("res_rx_fan");
      U.chart = DT_CHART_SMITH; loop_once(); dt_build_model();
      expect("the parallel one sits out to the right on the Smith chart", M.res_n == 3 && M.res_x[1] > 0.5f && M.res_x[0] < 0.2f && M.res_x[2] < 0.2f);
      U.mk = 15; dt_build_model();
      expect("marker moved low: the line describes the 7.1 MHz one", M.res_sel == 0 && fabs((double)M.res_f - 7.1e6) < 60e3);
      RES_SNAP("res_smith_fan");
      keyl("BACK"); dt_custom_lo = lo0; dt_custom_hi = hi0; U.chart_adv = 1; U.chart = DT_CHART_RX;
    }
    // A flat X, as on the user's 40m vertical (H4, 2026-12-17): a hump that peaks only a little
    // past the dead band. The crossings are where the raw values cross, not a line across the gap.
    { dt_select_band(3); dt_band = 3; U.chart = DT_CHART_RX; U.mk_set = 1; dt_go(V_CHART, 0); loop_once();
      int np = sweep_points; double h = (np - 1) / 2.0, w = 0.23 * (np - 1);   // X = 0 at h +- w
      for (int i = 0; i < np; i++) {
        double complex z = 50 + I * 2.5 * (1 - (i - h) * (i - h) / (w * w));   // X peaks at +2.5 ohm
        double complex g = (z - 50) / (z + 50);
        measured[0][i][0] = (float)creal(g); measured[0][i][1] = (float)cimag(g);
      }
      U.mk = 0; dt_build_model();
      double want = (h - w) / (np - 1), got = M.res_n ? M.res_x[M.res_sel] : -1;
      snprintf(b, sizeof b, "a flat 2.5 ohm hump: %d crossings, the first at %.4f of the sweep (true %.4f)", M.res_n, got, want);
      expect(b, M.res_n == 2 && fabs(got - want) < 0.5 / (np - 1));
      U.chart = DT_CHART_SMITH; dt_build_model();
      expect("on the Smith chart, both at the centre", M.res_n == 2 && fabsf(M.res_x[0]) < 0.01f && fabsf(M.res_x[1]) < 0.01f);
      U.chart = DT_CHART_RX; U.mk_set = 0; loop_once();
    }
    // The 20m dipole on 40m: X is negative across the sweep
    n_res = 1; res[0] = (typeof(res[0])){14.05e6, 60, 12};
    dt_select_band(3); dt_band = 3; U.mk_set = 0; dt_go(V_CHART, 0); loop_once(); dt_build_model();
    expect("on 40m: no mark, and the usual note under the chart", M.cal && !M.res_n && M.note);
    RES_SNAP("res_above");
    keyl("BACK"); expect_view(V_ADV, -1);
    dt_select_band(5); dt_band = 5; U.chart = DT_CHART_SWR; U.chart_adv = 0;
    #undef RES_SNAP
  }
#endif
#ifdef DTAPI
  printf("20. Restricted DTAPI DipStick interface\n");
  {
    char *status_args[] = {"status", "AP+STA", "80", "busy", "webgui"};
    char *invalid_rssi[] = {"status", "AP+STA", "81", "busy", "webgui"};
    char *invalid_mode[] = {"status", "STA+AP", "80", "busy", "webgui"};
    char *idle_args[] = {"status", "STA", "0", "idle", "none"};
    char *ap_args[] = {"status", "AP", "0", "idle", "none"};
    char *legacy_args[] = {"status", "connected", "AP+STA", "4669656c642054657374", "80",
                           "disabled", "not_initialized", "busy", "webgui", "192.168.4.1"};
    dt_api_esp32_status_t status;
    expect("ESP32 status is unavailable until first update", dt_api_status_get(&status) < 0);
    dt_build_model();
    expect("Wi-Fi icon is hidden until an ESP32 status is received", M.wifi_state == DT_WIFI_HIDDEN);
    dt_render();
    expect("hidden Wi-Fi icon renders without display-list overflow", !dt_gfx_overflow());
    int stored = dt_api_status_store(5, status_args);
    expect("ESP32 DTAPI status stores the retained fields in RAM",
           stored == 0 && dt_api_status_get(&status) == 0 && status.valid &&
           status.wifi_mode == DT_API_WIFI_AP_STA && status.rssi_percent == 80 &&
           status.serial_state == DT_API_SERIAL_BUSY && status.serial_source == DT_API_SOURCE_WEBGUI);
    dt_build_model();
    expect("Wi-Fi status reaches the display model as connected based on RSSI",
           M.wifi_state == DT_WIFI_CONNECTED && M.wifi_rssi == 80);
    dt_render();
    expect("connected Wi-Fi signal renders without display-list overflow", !dt_gfx_overflow());
    wifi_layout_test();
    expect("invalid ESP32 status is rejected without replacing the last snapshot",
           dt_api_status_store(5, invalid_rssi) < 0 && dt_api_status_get(&status) == 0 &&
           status.rssi_percent == 80 && status.serial_state == DT_API_SERIAL_BUSY);
    expect("invalid Wi-Fi mode is rejected without replacing the last snapshot",
           dt_api_status_store(5, invalid_mode) < 0 && dt_api_status_get(&status) == 0 &&
           status.wifi_mode == DT_API_WIFI_AP_STA && status.rssi_percent == 80);
    expect("legacy status payload with removed metadata is rejected",
           dt_api_status_store(10, legacy_args) < 0 && dt_api_status_get(&status) == 0 &&
           status.wifi_mode == DT_API_WIFI_AP_STA && status.rssi_percent == 80);
    expect("ESP32 status accepts idle station state",
           dt_api_status_store(5, idle_args) == 0 && dt_api_status_get(&status) == 0 &&
           status.wifi_mode == DT_API_WIFI_STA && status.rssi_percent == 0 &&
           status.serial_state == DT_API_SERIAL_IDLE && status.serial_source == DT_API_SOURCE_NONE);
    dt_build_model();
    expect("unassociated station status reaches the display model as disconnected",
           M.wifi_state == DT_WIFI_DISCONNECTED && M.wifi_rssi == 0);
    dt_render();
    expect("disconnected Wi-Fi indicator renders without display-list overflow", !dt_gfx_overflow());
    expect("ESP32 AP mode status is accepted", dt_api_status_store(5, ap_args) == 0);
    dt_build_model();
    expect("AP mode reaches the display model independently of station RSSI",
           M.wifi_state == DT_WIFI_AP && M.wifi_rssi == 0);
    dt_render();
    expect("AP Wi-Fi indicator renders without display-list overflow", !dt_gfx_overflow());
    sim_now += MS2ST(30000) - 1;
    dt_ui_draw(0);
    expect("ESP32 status remains valid one tick before the 30-second timeout", dt_api_status_get(&status) == 0);
    dt_build_model();
    expect("idle keeps the Wi-Fi icon while status updates are fresh", M.wifi_state == DT_WIFI_AP && M.wifi_rssi == 0);
    sim_now++;
    dt_ui_draw(0);
    expect("ESP32 status is rejected at the 30-second timeout", dt_api_status_get(&status) < 0);
    dt_build_model();
    expect("stale ESP32 status changes the Wi-Fi icon to disconnected", M.wifi_state == DT_WIFI_DISCONNECTED);
    dt_render();
    expect("stale Wi-Fi indicator renders without display-list overflow", !dt_gfx_overflow());
    expect("a fresh ESP32 update restores the reported status", dt_api_status_store(5, ap_args) == 0 &&
           dt_api_status_get(&status) == 0 && status.wifi_mode == DT_API_WIFI_AP);
    dt_build_model();
    expect("fresh AP status restores the blue Wi-Fi icon", M.wifi_state == DT_WIFI_AP && M.wifi_rssi == 0);
  }
  {
    int32_t theme = dt_api_config(DT_API_CFG_THEME, 0, false);
    int32_t brightness = dt_api_config(DT_API_CFG_BRIGHTNESS, 0, false);
    int saves = config_saves;
    expect("DTAPI configuration reports current theme", theme >= 0 && theme < DT_THEME_COUNT);
    expect("DTAPI configuration applies theme and persists it",
           dt_api_config(DT_API_CFG_THEME, (theme + 1) % DT_THEME_COUNT, true) == (theme + 1) % DT_THEME_COUNT &&
           config_saves == saves + 1);
    expect("DTAPI configuration reports brightness only when supported",
           brightness == (int32_t)config._brightness || brightness < 0);
#ifdef __LCD_BRIGHTNESS__
    expect("DTAPI configuration rejects out-of-range brightness without changing it",
           dt_api_config(DT_API_CFG_BRIGHTNESS, 101, true) < 0 && config._brightness == brightness);
#else
    expect("DTAPI configuration rejects unsupported brightness", dt_api_config(DT_API_CFG_BRIGHTNESS, 70, true) < 0);
#endif
    expect("DTAPI configuration applies 75-ohm reference", dt_api_config(DT_API_CFG_REFERENCE, 75, true) == 75 && (DT_CFG_FLAGS_RAW & DT_FLAG_Z75));
    dt_api_config(DT_API_CFG_REFERENCE, 50, true);
    expect("DTAPI configuration applies screen rotation", dt_api_config(DT_API_CFG_SCREEN, 1, true) == 1 && rotation == DT_ROT_PORTRAIT_ALT);
    dt_api_config(DT_API_CFG_SCREEN, 0, true);
    expect("DTAPI configuration applies generator selection", dt_api_config(DT_API_CFG_GENERATOR, 1, true) == 1 && band_mode_set == 1);
    dt_api_config(DT_API_CFG_GENERATOR, 0, true);
    expect("DTAPI configuration controls the serial connection", dt_api_config(DT_API_CFG_CONNECTION, 0, true) == 0 && !sim_serial);
    dt_api_config(DT_API_CFG_CONNECTION, 1, true);
#ifdef DT_H4_PCLINK
    expect("DTAPI configuration applies a supported serial speed", dt_api_config(DT_API_CFG_SERIAL_SPEED, 115200, true) == 115200 && sim_uart_speed == 115200);
    expect("DTAPI configuration rejects unsupported serial speeds", dt_api_config(DT_API_CFG_SERIAL_SPEED, 100000, true) < 0 && sim_uart_speed == 115200);
#else
    expect("DTAPI configuration omits serial speed without PCLINK", dt_api_config(DT_API_CFG_SERIAL_SPEED, 0, false) < 0);
#endif
    dt_api_config(DT_API_CFG_THEME, theme, true);
    dt_api_config(DT_API_CFG_BRIGHTNESS, brightness, true);
  }
  {
    dt_api_choke_result_t result[12];
    int count = dt_api_choke(result);
    expect("DTAPI Choke Check returns one result per supported band", count > 0 && count <= 12 && result[0].band == 0 && result[0].valid <= 1);
    expect("DTAPI Choke Check rejects a missing result buffer", dt_api_choke(NULL) < 0);
  }
  {
    bool used[SAVEAREA_MAX];
    for (int i = 0; i < SAVEAREA_MAX; i++) { used[i] = slot_used[i]; slot_used[i] = false; }
    expect("valid band selection without calibration is reported as uncalibrated",
           dt_api_select_band(5, DT_ITU_R2, DT_MODE_BAND) == -1 && !(cal_status & CALSTAT_APPLY));
    dt_api_calibration_t cal;
    expect("calibration API begins at the preset range", dt_api_cal_begin(0) == 0);
    dt_api_cal_status(&cal);
    expect("calibration API reports active range and expected OPEN step",
           cal.active && cal.range == 0 && cal.step == 0 && cal.start == 1500000 && cal.stop == 31000000);
    expect("calibration API rejects an out-of-order SHORT",
           dt_api_cal_collect(1, &cal) < 0 && cal.step == 0);
    dt_api_cal_abort();
    for (int i = 0; i < SAVEAREA_MAX; i++) slot_used[i] = used[i];
    expect("band selection rejects unsupported modes", dt_api_select_band(5, DT_ITU_R2, DT_MODE_FM) == -2);
    expect("band selection restores the existing calibration",
           dt_api_select_band(5, DT_ITU_R2, DT_MODE_BAND) >= 0 && (cal_status & CALSTAT_APPLY));
  }
  {
    dt_api_saved_result_t saved = {0};
    uint16_t swr100, seq;
    dt_select_band(5); dt_band = 5; attached = PART_ANTENNA; loop_once();
    int count = dt_api_saved_count();
    int index = dt_api_saved_add(&seq);
    expect("Saved Results API saves the live analysis", index >= 0 && dt_api_saved_count() == count + 1);
    expect("Saved Results API reads a record and its sequence",
           index >= 0 && dt_api_saved_read(index, &saved) == 0 && saved.seq == seq && dt_api_saved_find(seq) == index);
    expect("Saved Results API exposes the stored curve",
           saved.curve_n > 0 && dt_api_saved_curve(index, 0, &swr100) == 0);
    expect("Saved Results API rejects invalid curve indices",
           dt_api_saved_curve(index, saved.curve_n, &swr100) < 0);
    expect("Saved Results API deletes by sequence",
           index >= 0 && dt_api_saved_delete(seq) == 0 && dt_api_saved_count() == count);
  }
#endif
  dt_go(V_SETTINGS, 0); dt_build_model();
  int settings_ok = M.screen == DT_SCR_LIST && list_has_labels(DT_SIM_SETTINGS_COUNT);
  dt_render();
  expect("Settings rows render without a blank list or overflow", settings_ok && !dt_gfx_overflow());
  fails += golden_finish(argc, argv);
  printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails != 0;
#endif
}
