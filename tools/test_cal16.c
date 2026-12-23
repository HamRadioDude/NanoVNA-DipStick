/* Host test for NANOVNA_F_V2/cal16.h, the 16-bit floats the Rev.C keeps its calibrations in (#369).
 *
 *   gcc -O1 -I NANOVNA_F_V2 -o test_cal16 tools/test_cal16.c -lm && ./test_cal16
 *
 * 1. Every 16-bit value converts to a float and back to itself.
 * 2. Floats round to the nearest 16-bit value, ties to even: checked against exact rounding worked
 *    out in double precision, over every float exponent the conversion can meet.
 * 3. What a calibration should never hold stays harmless: too large stores the largest value,
 *    NaN stores zero.
 * 4. What it does to readings: a model calibration from 1 MHz to 3 GHz, kept in 16 bits, against
 *    the same kept in 32. The readings it corrects must agree within 0.01 dB (S21) and 0.1 dB
 *    (S11 down to a 40 dB return loss, where it is about 0.05 dB): the screens show 0.1 dB.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>
#include "cal16.h"

static int failed;
static void expect(const char *what, int ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) failed = 1; }

/* The 16-bit value nearest x, ties to even, worked out independently in double precision */
static uint16_t ref_f2h(float xf) {
  double x = xf;
  uint16_t s = signbit(x) ? 0x8000u : 0;
  x = fabs(x);
  if (isnan(x)) return s;
  if (x >= 65520.0) return (uint16_t)(s | 0x7BFFu);
  double q = x < ldexp(1, -14) ? ldexp(1, -24) : ldexp(1, ilogb(x) - 10);   /* spacing of halves near x */
  double n = floor(x / q), r = x / q - n;
  if (r > 0.5 || (r == 0.5 && fmod(n, 2) != 0)) n++;
  double v = n * q;
  /* encode v */
  if (v == 0) return s;
  if (v < ldexp(1, -14)) return (uint16_t)(s | (uint16_t)(v / ldexp(1, -24)));
  int e = ilogb(v);
  return (uint16_t)(s | (uint16_t)((e + 15) << 10) | (uint16_t)(ldexp(v, -e) * 1024 - 1024));
}

static float q16(float x) { return dt_h2f(dt_f2h(x)); }

int main(void) {
  /* 1 */
  int bad = 0;
  for (uint32_t h = 0; h < 0x10000u; h++) {
    if ((h & 0x7C00u) == 0x7C00u) continue;                 /* infinity and NaN: never stored */
    if (dt_f2h(dt_h2f((uint16_t)h)) != h) bad++;
  }
  expect("every 16-bit value converts to a float and back to itself", bad == 0);

  /* 2 */
  bad = 0;
  srand(1);
  long n = 0;
  for (int e = -27; e <= 16; e++)
    for (int k = 0; k < 20000; k++, n++) {
      uint32_t m = ((uint32_t)rand() << 8 ^ (uint32_t)rand()) & 0x7FFFFFu;
      if (k < 8) m = (k & 1 ? 0x1000u : 0x0FFFu) << (k / 2 * 3);   /* include exact ties and near-ties */
      float x = ldexpf(1.0f + m / 8388608.0f, e) * (k & 2 ? -1 : 1);
      if (dt_f2h(x) != ref_f2h(x)) { if (bad < 5) printf("     %.9g -> %04x, expected %04x\n", x, dt_f2h(x), ref_f2h(x)); bad++; }
    }
  for (uint32_t h = 0; h < 0x7BFFu; h++) {                   /* exact midpoints between neighbours: ties to even */
    float a = dt_h2f((uint16_t)h), b = dt_h2f((uint16_t)(h + 1)), mid = (float)(((double)a + b) / 2);
    if ((double)mid != ((double)a + b) / 2) continue;
    if (dt_f2h(mid) != ref_f2h(mid)) bad++;
    n++;
  }
  printf("     %ld floats checked\n", n);
  expect("floats round to the nearest 16-bit value, ties to even", bad == 0);

  /* 3 */
  expect("too large stores the largest value, not infinity",
         dt_f2h(1e6f) == 0x7BFFu && dt_f2h(-1e6f) == 0xFBFFu && dt_f2h(INFINITY) == 0x7BFFu && dt_h2f(0x7BFFu) == 65504.0f);
  expect("NaN stores zero", (dt_f2h(NAN) & 0x7FFFu) == 0);
  expect("tiny values keep their size (subnormals) or become zero",
         dt_h2f(dt_f2h(1e-6f)) > 0.9e-6f && dt_h2f(dt_f2h(1e-6f)) < 1.1e-6f && dt_f2h(1e-9f) == 0);
  {
    float worst = 0;
    for (float x = 6.2e-5f; x < 60000.0f; x *= 1.0137f) { float r = fabsf(q16(x) - x) / x; if (r > worst) worst = r; }
    printf("     largest relative error for normal values: %.3g (1/2048 = %.3g)\n", worst, 1.0 / 2048);
    expect("a stored value is within half a step: 1 part in 2048", worst <= 1.0f / 2048 * 1.0001f);
  }

  /* 4: as DipStick stores them: the raw OPEN, SHORT and LOAD readings, and the THRU */
  {
    enum { N = 301 };
    double worst11 = 0, worst11_db = 0, worst21_db = 0, worst21_deg = 0;
    for (int i = 0; i < N; i++) {
      double f = 1e6 + (3e9 - 1e6) * i / (N - 1);
      double complex ph = cexp(-I * 2 * M_PI * f * 1.5e-9);           /* 0.75 ns of cable each way */
      double complex e00 = 0.06 * cexp(I * f / 4e8) + 0.01 * sin(i * 1.7), e11 = 0.12 * cexp(I * f / 7e8),
                     er = 0.7 * ph * (1 - 0.2 * f / 3e9), et = 0.6 * ph * (1 - 0.25 * f / 3e9);
#define RAW(g) (e00 + er * (g) / (1 - e11 * (g)))
      double complex std[3] = {RAW(1.0), RAW(-1.0), RAW(0.0)}, st16[3];
      for (int k = 0; k < 3; k++) st16[k] = q16((float)creal(std[k])) + I * q16((float)cimag(std[k]));
      const double complex dut[3] = {0.01 * cexp(I * f / 3e8), 0.5 * cexp(I * f / 5e8), 0.98 * cexp(I * f / 2e8)};
      for (int d = 0; d < 3; d++) {
        double complex m = RAW(dut[d]), g[2];
        for (int w = 0; w < 2; w++) {
          const double complex *s = w ? st16 : std;
          double complex ed = s[2], es = (s[0] + s[1] - 2 * s[2]) / (s[0] - s[1]), ert = (s[0] - s[2]) * (1 - es);
          g[w] = (m - ed) / (ert + es * (m - ed));
        }
        double err = cabs(g[0] - g[1]), db = fabs(20 * log10(cabs(g[0]) / cabs(g[1])));
        if (err > worst11) worst11 = err;
        if (db > worst11_db) worst11_db = db;
      }
      double complex thru = et, t16 = q16((float)creal(thru)) + I * q16((float)cimag(thru));
      for (double s21 = 1; s21 >= 0.0009; s21 /= 10) {
        double complex m = et * s21 * cexp(I * f / 6e8), a = m / thru, b = m / t16;
        double db = fabs(20 * log10(cabs(a) / cabs(b))), deg = fabs(carg(a / b)) * 180 / M_PI;
        if (db > worst21_db) worst21_db = db;
        if (deg > worst21_deg) worst21_deg = deg;
      }
    }
    printf("     S11: corrected reflection off by at most %.1e; %.4f dB at most\n", worst11, worst11_db);
    printf("     S21: %.4f dB and %.3f degrees at most\n", worst21_db, worst21_deg);
    expect("S11 corrected with a 16-bit calibration agrees within 0.1 dB, down to a 40 dB return loss", worst11_db < 0.1);
    expect("S21 corrected with a 16-bit calibration agrees within 0.01 dB and 0.1 degree", worst21_db < 0.01 && worst21_deg < 0.1);
  }

  printf(failed ? "SOME FAILED\n" : "ALL PASSED\n");
  return failed;
}
