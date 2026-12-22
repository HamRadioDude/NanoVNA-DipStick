// Host test of the NanoVNA-F V2 receiver sampling (NANOVNA_F_V2/rf.c), built for Rev.C by tools/host_tests.sh.
// The IF is sampled by ADC1; a reading correlates the samples with whole cycles of cos and sin.
// Rev.C runs at 72 MHz (so USB can have 48 MHz): ADC 9 MHz, 14 clocks a sample = 642.857 kHz. Its IF is 12 kHz
// (its receiver is built for a low IF; at 150 kHz weak signals read too weak, #214), so 375 samples hold exactly
// 7 cycles. A harmonic of the IF must not fold onto it (at 4 samples a cycle of 150 kHz the 3rd did).
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#define RF_CONSTANTS_ONLY
#include "../NANOVNA_F_V2/rf.c"

// the sampler, as rf.c's adc_acc sees it: everything already in the buffer
static uint32_t adc_avail(void) { return NBUF; }

static int fails;
static void expect(const char *what, int ok) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }

#define FS (9000000.0 / 14.0)           // the ADC's real rate: 9 MHz, 14 clocks a sample

static void test_cycle(void) {
  expect("the IF is 12 kHz", IF_HZ == 12000u);
  expect("the table is 375 samples: 7 whole IF cycles", CYCLE == 375 && fabs(FS * 7 / CYCLE - 12000.0) < 0.01);
  expect("RF_ADC_HZ is that rate", RF_ADC_HZ == 642857u);
  expect("the buffer holds whole tables", NBUF % CYCLE == 0);
}

static void test_tables_orthogonal(void) {
  double cc = 0, ss = 0, cs = 0;
  for (unsigned i = 0; i < CYCLE; i++) { cc += (double)tab_cos[i] * tab_cos[i]; ss += (double)tab_sin[i] * tab_sin[i]; cs += (double)tab_cos[i] * tab_sin[i]; }
  expect("cos and sin carry the same weight", fabs(cc - ss) <= 0.01 * cc);
  expect("cos and sin are orthogonal (to rounding)", fabs(cs) < 1e-5 * cc);
}

static cf_t demod(double harmonic, double phase_deg) {
  double w = 2 * M_PI * (double)IF_HZ * harmonic / FS, p = phase_deg * M_PI / 180;
  for (unsigned i = 0; i < NBUF; i++) adc_buf[i] = (uint16_t)lround(2048 + 1000 * cos(w * i + p));
  rd = 0; adc_dead = 0;
  cf_t z; int lo, hi;
  adc_acc(RF_NSAMP_SWEEP, &z, &lo, &hi);
  return z;
}
static double demod_deg(double phase_deg) { cf_t z = demod(1, phase_deg); return atan2(z.im, z.re) * 180 / M_PI; }

static void test_harmonics_do_not_fold(void) {
  double one = hypot(demod(1, 30).re, demod(1, 30).im), worst = 0; int at = 0;
  for (int k = 2; k <= 20; k++) for (int ph = 0; ph < 360; ph += 45) {
    cf_t z = demod(k, ph); double r = hypot(z.re, z.im) / one;
    if (r > worst) { worst = r; at = k; }
  }
  printf("  (largest harmonic leak, 2nd to 20th: %.4f at the %dth)\n", worst, at);
  expect("no harmonic from the 2nd to the 20th reads above 1% of the IF", worst < 0.01);
}

static void test_demod_phase(void) {
  double a0 = demod_deg(0), a90 = demod_deg(90), a180 = demod_deg(180);
  double d90 = fmod(a90 - a0 + 540, 360) - 180, d180 = fmod(a180 - a0 + 540, 360) - 180;
  expect("a 90 degree shift reads 90 degrees apart", fabs(fabs(d90) - 90) < 1);
  expect("a 180 degree shift reads 180 degrees apart", fabs(fabs(d180) - 180) < 1);
  expect("a tone at 0 degrees reads 0 degrees (the DC offset does not leak in)", fabs(a0) < 1);
}

static void test_time_per_reading(void) {
  expect("a sweep reading takes about 1.17 ms", fabs(RF_NSAMP_SWEEP / FS - 0.001167) < 0.00001);
  expect("a calibration reading takes about 1.75 ms", fabs(RF_NSAMP_CAL / FS - 0.00175) < 0.00001);
  expect("readings are whole cycles", RF_NSAMP_SWEEP % CYCLE == 0 && RF_NSAMP_CAL % CYCLE == 0);
}

int main(void) {
  test_cycle();
  test_tables_orthogonal();
  test_harmonics_do_not_fold();
  test_demod_phase();
  test_time_per_reading();
  printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
  return fails != 0;
}
