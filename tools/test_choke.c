/*
 * Host unit test for DipStick Lite Choke Check math, rating scale, and lead checks.
 * Covers the series-through formula Z = 100 * (1 / S21 - 1), DT-2.0 rounded-dB
 * star thresholds, formatting caps (>10k, <-60 dB), ISOLN subtraction, weak-unit
 * ZERO threshold (issue #45), and negative-R lead sanity check.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <complex.h>

static int fails = 0;
static void expect(const char *label, int cond) {
  printf("  %s %s\n", cond ? "ok  " : "FAIL", label);
  if (!cond) fails++;
}

// Mirror the exact formulas in vna_modules/dtl_ui.c (DT_LITE_CHOKE)
static void ck_zi(float re, float im, float *r, float *x) {
  float p = re * re + im * im;
  if (p < 1e-12f) p = 1e-12f;
  *r = 100.0f * (re / p - 1.0f);
  *x = -100.0f * im / p;
}
static float ck_db(float re, float im) {
  float p = re * re + im * im;
  return p < 1e-12f ? -120.0f : 10.0f * log10f(p);
}
static int ck_dbr(float d) { return (int)(d < 0 ? d - 0.5f : d + 0.5f); }
static int ck_stars(float db) {
  int d = ck_dbr(db);
  return d <= -33 ? 5 : d <= -30 ? 4 : d <= -25 ? 3 : d <= -20 ? 2 : d <= -10 ? 1 : 0;
}
static bool ck_leads_bad(float r, float x, float db) {
  float ax = x < 0 ? -x : x;
  return db >= -40.0f && r < -5.0f && r < -0.2f * ax;
}
static void fmt_ohm(char *b, int n, float z) {
  if (z >= 10000.0f) strcpy(b, ">10k");
  else if (z >= 1000.0f) snprintf(b, (size_t)n, "%.1fk", z / 1000.0f);
  else snprintf(b, (size_t)n, "%d", (int)z);
}
static void fmt_db(char *b, int n, float db) {
  int d = ck_dbr(db);
  if (d < -60) strcpy(b, "<-60 dB");
  else snprintf(b, (size_t)n, "%d dB", d);
}

int main(void) {
  // 1. Pure resistors across 50 ohm to 10 k ohm
  static const double rs[] = {50.0, 220.0, 500.0, 1000.0, 3000.0, 4500.0, 10000.0};
  for (unsigned i = 0; i < sizeof rs / sizeof rs[0]; i++) {
    double complex s21 = 100.0 / (100.0 + rs[i]);
    float r, x;
    ck_zi((float)creal(s21), (float)cimag(s21), &r, &x);
    float d = ck_db((float)creal(s21), (float)cimag(s21));
    double db_true = 20.0 * log10(cabs(s21));
    char msg[96];
    snprintf(msg, sizeof msg, "resistor %.0f ohm -> R=%.1f X=%.2f (%.2f dB)", rs[i], r, x, d);
    expect(msg, fabsf(r - (float)rs[i]) < 0.002f * (float)rs[i] && fabsf(x) < 1e-3f && fabsf(d - (float)db_true) < 0.01f);
  }

  // 2. Complex impedance: inductive (+X) and capacitive (-X)
  {
    double complex z_ind = 1200.0 + I * 800.0;
    double complex s_ind = 100.0 / (100.0 + z_ind);
    float r, x;
    ck_zi((float)creal(s_ind), (float)cimag(s_ind), &r, &x);
    expect("inductive 1200+j800 recovers +X", fabsf(r - 1200.0f) < 1.0f && fabsf(x - 800.0f) < 1.0f);

    double complex z_cap = 1200.0 - I * 800.0;
    double complex s_cap = 100.0 / (100.0 + z_cap);
    ck_zi((float)creal(s_cap), (float)cimag(s_cap), &r, &x);
    expect("capacitive 1200-j800 recovers -X", fabsf(r - 1200.0f) < 1.0f && fabsf(x + 800.0f) < 1.0f);
  }

  // 3. Parallel RLC ferrite choke: peak at f0 = 1 / (2 pi sqrt(L C))
  {
    double L = 60e-6, C = 4e-12, Rp = 4500.0;
    double f0 = 1.0 / (2.0 * M_PI * sqrt(L * C));
    double w0 = 2.0 * M_PI * f0;
    double complex y0 = 1.0 / Rp + 1.0 / (I * w0 * L) + I * w0 * C;
    double complex s0 = 100.0 / (100.0 + 1.0 / y0);
    float r, x;
    ck_zi((float)creal(s0), (float)cimag(s0), &r, &x);
    expect("parallel RLC at self-resonance: R=4500, X~0", fabsf(r - 4500.0f) < 2.0f && fabsf(x) < 2.0f);
    expect("parallel RLC at resonance: 5 stars (-33.3 dB)", ck_stars(ck_db((float)creal(s0), (float)cimag(s0))) == 5);
  }

  // 4. Zero / noise-floor guard (no NaN or Inf)
  {
    float r, x;
    ck_zi(0.0f, 0.0f, &r, &x);
    float d = ck_db(0.0f, 0.0f);
    expect("S21=0 produces finite R, X and -120 dB", isfinite(r) && isfinite(x) && d == -120.0f);
  }

  // 5. DT-2.0 star thresholds on rounded whole dB
  {
    static const struct { float db; int stars; } cases[] = {
      {-40.0f, 5}, {-33.0f, 5}, {-32.6f, 5}, {-32.4f, 4},
      {-30.0f, 4}, {-29.83f, 4}, {-29.4f, 3}, {-25.0f, 3},
      {-24.4f, 2}, {-20.0f, 2}, {-19.4f, 1}, {-10.0f, 1},
      {-9.4f,  0}, {  0.0f, 0},
    };
    int ok = 1;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++)
      ok &= ck_stars(cases[i].db) == cases[i].stars;
    expect("DT-2.0 rounded-dB star scale (33/30/25/20/10 dB)", ok);
  }

  // 6. Formatting caps (>10k ohm, <-60 dB)
  {
    char b[16];
    fmt_ohm(b, sizeof b, 640.0f);   expect("fmt_ohm 640", strcmp(b, "640") == 0);
    fmt_ohm(b, sizeof b, 3062.0f);  expect("fmt_ohm 3.1k", strcmp(b, "3.1k") == 0);
    fmt_ohm(b, sizeof b, 10000.0f); expect("fmt_ohm 10000 -> >10k", strcmp(b, ">10k") == 0);
    fmt_db(b, sizeof b, -29.83f);   expect("fmt_db -29.83 -> -30 dB", strcmp(b, "-30 dB") == 0);
    fmt_db(b, sizeof b, -60.4f);    expect("fmt_db -60.4 -> -60 dB", strcmp(b, "-60 dB") == 0);
    fmt_db(b, sizeof b, -60.6f);    expect("fmt_db -60.6 -> <-60 dB", strcmp(b, "<-60 dB") == 0);
  }

  // 7. ISOLN error-term subtraction recovers 10 k ohm under 10x leakage
  {
    double complex leak = 3e-3 * cexp(I * 0.7);
    double complex path = 0.9 * cexp(-I * 0.4);
    double complex s_thru = path + leak;
    double complex s_isoln = leak;
    double complex et = 1.0 / (s_thru - s_isoln);
    double complex s_dut_raw = path * (100.0 / (100.0 + 10000.0)) + leak;
    double complex s_cal = (s_dut_raw - s_isoln) * et;
    float r, x;
    ck_zi((float)creal(s_cal), (float)cimag(s_cal), &r, &x);
    expect("ISOLN + THRU calibration recovers 10 k ohm under 3e-3 leakage", fabsf(r - 10000.0f) < 10.0f && fabsf(x) < 10.0f);
  }

  // 8. Negative-R lead sanity check
  expect("negative R (-300+j200 at -20 dB) flags leads?", ck_leads_bad(-300.0f, 200.0f, -20.0f));
  expect("tiny negative R (-2+j500 at -15 dB) does not false-flag", !ck_leads_bad(-2.0f, 500.0f, -15.0f));
  expect("noise floor (-500+j100 at -50 dB) does not false-flag", !ck_leads_bad(-500.0f, 100.0f, -50.0f));

  printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails != 0;
}
