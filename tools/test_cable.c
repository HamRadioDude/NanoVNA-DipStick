/*
 * Host unit test for dt_cable_analyze() (issue #212):
 * Verifies short-cable (13.5", 26", 38") consistency across repeated runs with
 * band-change settling glitches, phase noise, and NaN/zero points, plus open,
 * shorted, loaded, non-50 ohm, dispersive, and aliased long cables.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#define __DT_ANALYZER__
#define __DT_LITE__
#define SWEEP_POINTS_MAX 101
#define SWEEP_POINTS_MIN 21
#define SAVEAREA_MAX 5
#define TRACES_MAX 4
#define CAL_TYPE_COUNT 5
#define CALSTAT_APPLY 0x01
#define VNA_PI 3.14159265358979323846f
#define INFINITY_F INFINITY
#define vna_isinff(x) isinf(x)
#define vna_sqrtf(x) sqrtf(x)
#define vna_fabsf(x) fabsf(x)
#define vna_atan2f(y, x) atan2f(y, x)
#define vna_log10f_x_10(x) (10.0f * log10f(x))
#define DT_LOG(...) ((void)0)

typedef uint32_t freq_t;
typedef struct { freq_t lo, hi; const char *name; } dt_band_t;
#define DT_BAND_COUNT 26
#define DT_MODE_BAND 0
#define DT_MODE_COUNT 6
#define DT_ITU_R1 1
#define DT_ITU_R2 2
#define DT_ITU_R3 3
#define DT_CAL_STARTER 1
#define DT_CAL_IMPORTED 2
#define DT_CAL_FROM_SD 3
#define DT_CABLE_VALID  0x01
#define DT_CABLE_SHORT  0x02
#define DT_CABLE_LOADED 0x04
#define DT_CABLE_ALIAS  0x08
#define DT_CFG_FLAGS_RAW 0
#define DT_FLAG_Z75 0x10
#define TRC_SWR 0
#define MEASURE_DT_ANALYZER 1
#define MEASURE_UPD_SWEEP 1

typedef struct { uint8_t flags; float delay; float loss_lo, loss_hi; freq_t f_lo, f_hi; } dt_cable_t;
typedef struct { uint8_t flags, stamp; float swr, r, x; freq_t f_dip, bw_lo, bw_hi; } dt_result_t;
typedef struct {
  freq_t _cal_frequency0, _cal_frequency1, _frequency0, _frequency1;
  uint16_t _cal_status, _sweep_points, _cal_sweep_points;
  uint8_t _reserved;
  float _cal_data[CAL_TYPE_COUNT][SWEEP_POINTS_MAX][2];
} properties_t;
typedef struct { bool enabled; uint8_t type, channel; } trace_t;

static properties_t current_props;
static trace_t trace[TRACES_MAX];
static float measured[2][SWEEP_POINTS_MAX][2];
#define frequency0 current_props._frequency0
#define frequency1 current_props._frequency1
#define cal_frequency0 current_props._cal_frequency0
#define cal_frequency1 current_props._cal_frequency1
#define cal_status current_props._cal_status
#define sweep_points current_props._sweep_points
#define cal_sweep_points current_props._cal_sweep_points

static inline void vna_sincosf(float a, float *sn, float *cs) {
  a *= 2.0f * VNA_PI;
  *sn = sinf(a);
  *cs = cosf(a);
}
static freq_t getFrequency(int i) {
  return frequency0 + (freq_t)((uint64_t)(frequency1 - frequency0) * (uint32_t)i / (uint32_t)(sweep_points - 1));
}
static freq_t getFrequencyStep(void) { return (frequency1 - frequency0) / (sweep_points - 1); }
static freq_t get_sweep_frequency(int t) { return t ? frequency1 : frequency0; }
static void set_sweep_points(uint16_t n) { sweep_points = n; }
static void set_sweep_frequency(int t, freq_t f) { if (t == 0) frequency0 = f; else frequency1 = f; }
#define ST_START 0
#define ST_STOP  1
#define ST_CW    2
static void set_trace_type(int t, int ty, int ch) { trace[t].type = ty; trace[t].channel = ch; }
static void set_trace_enable(int t, bool en) { trace[t].enabled = en; }
static void plot_set_measure_mode(int m) { (void)m; }
static const properties_t *get_properties(uint32_t id) { (void)id; return NULL; }
static int load_properties(uint32_t id) { (void)id; return 0; }
static void dt_sweep_now(freq_t lo, freq_t hi, uint16_t pts) { frequency0 = lo; frequency1 = hi; sweep_points = pts; }
static float swr(int i, const float *v) { (void)i; float m = hypotf(v[0], v[1]); return m >= 0.99f ? 99.0f : (1 + m) / (1 - m); }
static float resistance(int i, const float *v) { (void)i; (void)v; return 50.0f; }
static float reactance(int i, const float *v) { (void)i; (void)v; return 0.0f; }

#include "../vna_modules/dt_analyzer.c"

static uint32_t rng = 0xCAFEBABEu;
static double rand01(void) {
  rng = rng * 1664525u + 1013904223u;
  return (double)(rng >> 8) / (double)(1u << 24);
}
static double rand_gauss(void) {
  double s = 0;
  for (int i = 0; i < 6; i++) s += rand01() - 0.5;
  return s * 1.41421356;
}

static double complex cable_gamma(double f, double len_m, double vf, double k_db, double end, double z0, int disp) {
  double loss_db = k_db * sqrt(f / 1e6) * len_m / 10.0;
  double extra = disp * 2.0 * loss_db / 8.686;
  if (z0 != 50.0 && (end == 1.0 || end == -1.0)) {
    double complex gl = loss_db / 8.686 + I * (2.0 * M_PI * f * len_m / (vf * 299792458.0) + extra / 2.0);
    double complex t = ctanh(gl), zin = end > 0 ? z0 / t : z0 * t;
    return (zin - 50.0) / (zin + 50.0);
  }
  return end * pow(10.0, -2.0 * loss_db / 20.0) * cexp(-I * (4.0 * M_PI * f * len_m / (vf * 299792458.0) + extra));
}

static int fails = 0, checks = 0;
static void check(const char *name, int ok) {
  checks++;
  if (!ok) { printf("  FAIL %s\n", name); fails++; }
}

static void fill_sweep(freq_t f0, freq_t f1, int n, double len_m, double vf, double k_db, double end, double z0, int disp) {
  frequency0 = f0; frequency1 = f1; sweep_points = (uint16_t)n;
  for (int i = 0; i < n; i++) {
    double complex g = cable_gamma(getFrequency(i), len_m, vf, k_db, end, z0, disp);
    measured[0][i][0] = (float)creal(g);
    measured[0][i][1] = (float)cimag(g);
  }
}

int main(void) {
  const double c_mps = 299792458.0, in2m = 0.0254, m2ft = 3.28084;
  static const double short_in[] = {13.5, 26.0, 38.0};
  static const double vfs[] = {0.66, 0.78};

  // 1. Issue #212: repeated short-cable measurements under band-change glitches, noise, NaN/zero
  for (unsigned vi = 0; vi < 2; vi++) {
    double vf = vfs[vi];
    for (unsigned li = 0; li < 3; li++) {
      double len_in = short_in[li], len_m = len_in * in2m, want_ft = len_in / 12.0;
      for (int sweep_kind = 0; sweep_kind < 2; sweep_kind++) {
        freq_t f_hi = sweep_kind == 0 ? 475000000U : 295000000U;
        for (int trial = 0; trial < 40; trial++) {
          fill_sweep(45000000U, f_hi, 101, len_m, vf, 0.173, 1.0, 50.0, 0);
          for (int i = 0; i < 101; i++) {
            double f = getFrequency(i);
            double sig = f > 300e6 ? 0.15 : 0.03;
            double complex g = (measured[0][i][0] + I * measured[0][i][1]) * cexp(I * rand_gauss() * sig);
            measured[0][i][0] = (float)creal(g);
            measured[0][i][1] = (float)cimag(g);
          }
          // Multi-point unsettled transients at sweep start + MS5351 band boundaries (120/300/400 MHz)
          static const int bad_475[] = {0, 18, 19, 60, 61, 62, 83, 84};
          static const int bad_295[] = {0, 30, 31, 32};
          const int *bad = sweep_kind == 0 ? bad_475 : bad_295;
          int nbad = sweep_kind == 0 ? 8 : 4;
          for (int b = 0; b < nbad; b++) {
            double ph = (rand01() * 2.0 - 1.0) * M_PI;
            measured[0][bad[b]][0] = (float)(0.5 * cos(ph));
            measured[0][bad[b]][1] = (float)(0.5 * sin(ph));
          }
          if (trial % 8 == 0) {
            measured[0][bad[1]][0] = NAN; measured[0][bad[1]][1] = NAN;
            measured[0][bad[0]][0] = 0.0f; measured[0][bad[0]][1] = 0.0f;
          }
          dt_cable_t cab;
          dt_cable_analyze(&cab, 45000000U, f_hi);
          double got_ft = c_mps * vf * cab.delay / 2.0 * m2ft;
          char msg[96];
          snprintf(msg, sizeof msg, "short %.1f\" vf=%.2f hi=%uM trial=%d (got %.2f' fl=%x)",
                   len_in, vf, (unsigned)(f_hi / 1000000U), trial, got_ft, cab.flags);
          check(msg, (cab.flags & (DT_CABLE_VALID | DT_CABLE_ALIAS | DT_CABLE_LOADED | DT_CABLE_SHORT)) == DT_CABLE_VALID &&
                     fabs(got_ft - want_ft) < 0.12);
        }
      }
    }
  }

  // 2. Shorted far end on short cables with glitches
  for (unsigned li = 0; li < 3; li++) {
    double len_in = short_in[li], len_m = len_in * in2m;
    fill_sweep(45000000U, 295000000U, 101, len_m, 0.66, 0.173, -1.0, 50.0, 0);
    measured[0][30][0] = -measured[0][30][0]; measured[0][30][1] = -measured[0][30][1];
    dt_cable_t cab;
    dt_cable_analyze(&cab, 45000000U, 295000000U);
    double got_in = c_mps * 0.66 * cab.delay / 2.0 / in2m;
    check("shorted short cable", (cab.flags & 0x0F) == (DT_CABLE_VALID | DT_CABLE_SHORT) && fabs(got_in - len_in) < 0.5);
  }

  // 3. Loaded cables: exact 50 ohm load (0 reflection) and resonant antenna (|G| = 0.1, wild phase)
  {
    dt_cable_t cab;
    frequency0 = 1500000U; frequency1 = 31000000U; sweep_points = 101;
    memset(measured[0], 0, sizeof measured[0]);
    dt_cable_analyze(&cab, frequency0, frequency1);
    check("50 ohm dummy load reads VALID|LOADED (not ALIAS)", (cab.flags & 0x0F) == (DT_CABLE_VALID | DT_CABLE_LOADED));

    for (int i = 0; i < 101; i++) {
      double ph = (rand01() * 2.0 - 1.0) * M_PI;
      measured[0][i][0] = (float)(0.1 * cos(ph));
      measured[0][i][1] = (float)(0.1 * sin(ph));
    }
    dt_cable_analyze(&cab, frequency0, frequency1);
    check("resonant loaded far end reads VALID|LOADED (not ALIAS)", (cab.flags & (DT_CABLE_VALID | DT_CABLE_LOADED | DT_CABLE_ALIAS)) == (DT_CABLE_VALID | DT_CABLE_LOADED));
  }

  // 4. Aliased long cables on 45-475 MHz (101 pts) must set DT_CABLE_ALIAS
  static const double alias_m[] = {9.0, 10.0, 12.0, 15.0, 20.0};
  for (unsigned i = 0; i < 5; i++) {
    fill_sweep(45000000U, 475000000U, 101, alias_m[i], 0.66, 0.173, 1.0, 50.0, 0);
    dt_cable_t cab;
    dt_cable_analyze(&cab, 45000000U, 475000000U);
    check("aliased cable sets DT_CABLE_ALIAS", (cab.flags & DT_CABLE_ALIAS) != 0);
  }

  // 5. Non-50 ohm (75 ohm, 100 ohm) medium and dispersive cables at n=101
  static const double z0s[] = {50.0, 75.0, 100.0};
  for (int zi = 0; zi < 3; zi++) {
    for (int disp = 0; disp <= 2; disp++) {
      fill_sweep(45000000U, 295000000U, 101, 2.0, 0.66, 0.08, 1.0, z0s[zi], disp);
      dt_cable_t cab;
      dt_cable_analyze(&cab, 45000000U, 295000000U);
      double got = c_mps * 0.66 * cab.delay / 2.0;
      check("VHF non-50/disp 2m", (cab.flags & 0x0F) == DT_CABLE_VALID && fabs(got - 2.0) < 0.15);

      fill_sweep(1500000U, 31000000U, 101, 20.0, 0.85, 0.05, 1.0, z0s[zi], disp);
      dt_cable_analyze(&cab, 1500000U, 31000000U);
      got = c_mps * 0.85 * cab.delay / 2.0;
      check("HF non-50/disp 20m", (cab.flags & 0x0F) == DT_CABLE_VALID && fabs(got - 20.0) < 1.0);
    }
  }

  // 6. Medium and long non-50 ohm cables (75 and 100 ohm, n=101):
  //    clean medium cables must read accurately without ALIAS/SHORT; long lossy cables
  //    where Pass 2 rejects >1/3 of points must flag DT_CABLE_ALIAS rather than a bogus short/SHORT reading.
  {
    static const struct { freq_t f0, f1; double z0, vf, k, len_m; } med[] = {
      {45000000U, 295000000U,  75.0, 0.66, 0.173,  5.0},
      {45000000U, 295000000U,  75.0, 0.85, 0.050, 10.0},
      {45000000U, 295000000U, 100.0, 0.66, 0.050,  6.0},
      { 1500000U,  31000000U,  75.0, 0.85, 0.050, 50.0},
      { 1500000U,  31000000U, 100.0, 0.66, 0.050, 50.0},
    };
    for (unsigned i = 0; i < sizeof med / sizeof *med; i++) {
      fill_sweep(med[i].f0, med[i].f1, 101, med[i].len_m, med[i].vf, med[i].k, 1.0, med[i].z0, 0);
      dt_cable_t cab;
      dt_cable_analyze(&cab, med[i].f0, med[i].f1);
      double got = c_mps * med[i].vf * cab.delay / 2.0;
      check("medium non-50 ohm cable accurate and clean",
            (cab.flags & 0x0F) == DT_CABLE_VALID && fabs(got - med[i].len_m) < 0.05 * med[i].len_m + 0.1);
    }

    static const struct { freq_t f0, f1; double z0, vf, k, len_m; } lng[] = {
      { 1500000U,  31000000U,  75.0, 0.66, 0.173,  75.0},
      { 1500000U,  31000000U,  75.0, 0.85, 0.120, 100.0},
      { 1500000U,  31000000U,  75.0, 0.85, 0.120, 120.0},
      { 1500000U,  31000000U,  75.0, 0.85, 0.120, 140.0},
      { 1500000U,  31000000U, 100.0, 0.66, 0.173,  50.0},
      { 1500000U,  31000000U, 100.0, 0.66, 0.173,  75.0},
      { 1500000U,  31000000U, 100.0, 0.66, 0.173, 100.0},
      { 1500000U,  31000000U, 100.0, 0.66, 0.173, 120.0},
      { 1500000U,  31000000U, 100.0, 0.85, 0.120, 100.0},
      {45000000U, 295000000U, 100.0, 0.66, 0.173,  15.0},
      {45000000U, 295000000U, 100.0, 0.66, 0.173,  16.0},
    };
    for (unsigned i = 0; i < sizeof lng / sizeof *lng; i++) {
      fill_sweep(lng[i].f0, lng[i].f1, 101, lng[i].len_m, lng[i].vf, lng[i].k, 1.0, lng[i].z0, 0);
      dt_cable_t cab;
      dt_cable_analyze(&cab, lng[i].f0, lng[i].f1);
      char msg[96];
      snprintf(msg, sizeof msg, "long non-50 ohm (z0=%.0f L=%.0fm) flags ALIAS (got fl=%x)", lng[i].z0, lng[i].len_m, cab.flags);
      check(msg, (cab.flags & DT_CABLE_ALIAS) != 0);
    }
  }

  printf("  %d checks run, %d failure(s)\n", checks, fails);
  printf("%s\n", fails ? "SOME TESTS FAILED" : "ALL PASSED");
  return fails != 0;
}
