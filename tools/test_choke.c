/*
 * Host unit test for the DipStick Lite Choke Check arithmetic in vna_modules/dtl_choke.h:
 * Z = 100 * (1 / S21 - 1), the DT-2.0 rounded-dB star thresholds, the fixture limits
 * (weak units, issue #45), ISOLN subtraction and the negative-R lead check.
 * The screen, its number formats and the ZERO / ISOLN steps are tested in tools/sim/dtl_sim.c.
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

#include "../vna_modules/dtl_choke.h"   // what the firmware runs (dtl_ui.c)

static float ck_db(float re, float im) {        // the firmware has vna_log10f_x_10() for this
  float p = re * re + im * im;
  return p < 1e-12f ? -120.0f : 10.0f * log10f(p);
}

int main(void) {
  // 1. Pure resistors across 50 ohm to 10 k ohm
  static const double rs[] = {50.0, 220.0, 500.0, 1000.0, 3000.0, 4500.0, 10000.0};
  for (unsigned i = 0; i < sizeof rs / sizeof rs[0]; i++) {
    double complex s21 = 100.0 / (100.0 + rs[i]);
    float r, x;
    l_ck_z((float)creal(s21), (float)cimag(s21), &r, &x);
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
    l_ck_z((float)creal(s_ind), (float)cimag(s_ind), &r, &x);
    expect("inductive 1200+j800 recovers +X", fabsf(r - 1200.0f) < 1.0f && fabsf(x - 800.0f) < 1.0f);

    double complex z_cap = 1200.0 - I * 800.0;
    double complex s_cap = 100.0 / (100.0 + z_cap);
    l_ck_z((float)creal(s_cap), (float)cimag(s_cap), &r, &x);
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
    l_ck_z((float)creal(s0), (float)cimag(s0), &r, &x);
    expect("parallel RLC at self-resonance: R=4500, X~0", fabsf(r - 4500.0f) < 2.0f && fabsf(x) < 2.0f);
    expect("parallel RLC at resonance: 5 stars (-33.3 dB)", l_ck_stars(ck_db((float)creal(s0), (float)cimag(s0))) == 5);
  }

  // 4. Zero / noise-floor guard (no NaN or Inf)
  {
    float r, x;
    l_ck_z(0.0f, 0.0f, &r, &x);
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
      ok &= l_ck_stars(cases[i].db) == cases[i].stars;
    expect("DT-2.0 rounded-dB star scale (33/30/25/20/10 dB)", ok);
  }

  // 6. Fixture limits: a weak unit (issue #45) joined reads about 0.085 raw, leads apart far less
  expect("weak unit joined (0.085) gets through", l_ck_through(0.085f, 0.0f) && l_ck_through(0.0f, -0.085f));
  expect("leads apart (0.003) do not", !l_ck_through(0.003f, 0.0f));
  expect("ISOLN: a normal unit's joined leads (0.9) are seen, leakage (0.004) is not", l_ck_joined(0.6f, -0.6f) && !l_ck_joined(0.004f, 0.0f));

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
    l_ck_z((float)creal(s_cal), (float)cimag(s_cal), &r, &x);
    expect("ISOLN + THRU calibration recovers 10 k ohm under 3e-3 leakage", fabsf(r - 10000.0f) < 10.0f && fabsf(x) < 10.0f);
  }

  // 8. Negative-R lead sanity check
  expect("negative R (-300+j200 at -20 dB) flags leads?", l_ck_leads_bad(-300.0f, 200.0f, -20.0f));
  expect("tiny negative R (-2+j500 at -15 dB) does not false-flag", !l_ck_leads_bad(-2.0f, 500.0f, -15.0f));
  expect("noise floor (-500+j100 at -50 dB) does not false-flag", !l_ck_leads_bad(-500.0f, 100.0f, -50.0f));

  printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails != 0;
}
