/* Host test for the original NanoVNA-F's keys-or-knob check (issue #339). It takes enc_sample() and
 * its variables straight out of NANOVNA_F_V2/hw.c and runs them against models of the boards: a knob
 * whose contacts go to ground (with and without pull-up resistors of its own), and keys that go to
 * 3.3 V, with pins that take a few milliseconds to follow the processor's weak pull. tools/host_tests.sh builds
 * and runs it.
 * GPL v3 or later, like DipStick. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static uint32_t bsrr_w, syst_csr;
static int pull7, pull9;        /* the processor's weak pull: 1 up, 0 down */
static int lag;                 /* ms an open pin takes to follow its pull */
static int key7, key9;          /* key board: a pressed key drives the pin high */
static int gnd7, gnd9;          /* knob board: a closed contact drives it low */
static int own_pullups;         /* knob board with pull-up resistors stronger than the weak pull */
static int v7, v9, age7, age9, steps;
static uint32_t pins_idr(void) { return ((uint32_t)v7 << 7) | ((uint32_t)v9 << 9); }
#define GPIOC 0
#define G_BSRR(x) bsrr_w
#define G_IDR(x) pins_idr()
#define SYST_CSR syst_csr
#include "enc_extract.h"
static void pin(int key, int gnd, int pull, int *v, int *age) {
  int t = key ? 1 : gnd ? 0 : own_pullups ? 1 : pull;
  if (t == *v) { *age = 0; return; }
  if (key || gnd || own_pullups || ++*age > lag) { *v = t; *age = 0; }
}
static void tick(void) {
  if (bsrr_w & (1u << 7)) pull7 = 1;
  if (bsrr_w & (1u << 23)) pull7 = 0;
  if (bsrr_w & (1u << 9)) pull9 = 1;
  if (bsrr_w & (1u << 25)) pull9 = 0;
  bsrr_w = 0;
  pin(key7, gnd7, pull7, &v7, &age7); pin(key9, gnd9, pull9, &v9, &age9);
  if (syst_csr & 2) enc_sample();
  steps += enc_pending; enc_pending = 0;
}
static void run(int ms) { while (ms-- > 0) tick(); }
static void switch_on(int l) {
  lag = l; pull7 = pull9 = v7 = v9 = 1; key7 = key9 = gnd7 = gnd9 = own_pullups = 0; age7 = age9 = 0;
  enc_on = 1; enc_prev = 3; enc_acc = 0; enc_pending = 0; enc_vkey = 0;
  enc_knob_seen = enc_rest = enc_key_hits = enc_probe_t = 0;
  syst_csr = 7; bsrr_w = 0; steps = 0;
}
static void click(int dir, int ph) {              /* one detent: one contact closes, the other, then both open in turn */
  int *a = dir > 0 ? &gnd7 : &gnd9, *b = dir > 0 ? &gnd9 : &gnd7;
  *a = 1; run(ph); *b = 1; run(ph); *a = 0; run(ph); *b = 0; run(ph);
}
static int rnd(int lo, int hi) { return lo + rand() % (hi - lo + 1); }
static int bad;
static void check(int ok, const char *what) { if (!ok && ++bad <= 10) printf("FAIL: %s\n", what); }
int main(void) {
  enum { N = 20000 };
  int worst = 0, missed = 0;
  srand(339);
  for (int i = 0; i < N; i++) {                   /* knobs: never taken for keys, and no click lost once one was seen */
    int own = i & 1;
    switch_on(rnd(0, 2)); own_pullups = own;
    run(rnd(0, 3000));
    int first = steps; click(rnd(0, 1) ? 1 : -1, rnd(3, 25)); run(rnd(20, 400));
    if (steps == first) missed++;
    while (!enc_knob_seen && enc_on) { click(1, rnd(3, 25)); run(rnd(20, 400)); }
    int want = 0, from = steps;
    for (int k = rnd(5, 40); k > 0; k--) { int d = rnd(0, 1) ? 1 : -1; want += d; click(d, rnd(3, 25)); run(rnd(5, 400)); }
    run(50);
    check(enc_on, "a knob was taken for keys"); check(steps - from == want, "clicks were lost or added after the knob was seen");
  }
  printf("knob boards: %d runs, half with their own pull-ups; the very first click was missed in %.1f%%\n", N, 100.0 * missed / N);
  for (int i = 0; i < N; i++) {                   /* keys: found on the first held press, and never read as a knob */
    switch_on(rnd(0, 12));
    int early = i % 10 == 0;                      /* one in ten: the key is already down at switch-on */
    if (early) { key7 = 1; run(rnd(200, 3000)); check(enc_on, "a key down from switch-on decided it"); key7 = 0; }
    run(rnd(600, 5000));
    int *k = rnd(0, 1) ? &key7 : &key9, t = 0;
    *k = 1; while (enc_on && t < 2000) { tick(); t++; }
    if (t > worst) worst = t;
    run(20); check(!enc_on && !pull7 && !pull9 && !(syst_csr & 2), "keys were not found, or not left pulled down");
    check(pins_idr() == (k == &key7 ? 1u << 7 : 1u << 9), "the held key does not read as pressed");
    *k = 0; run(40); check(pins_idr() == 0, "a released key still reads as pressed");
    check(!enc_knob_seen && !steps, "keys were read as a knob");
  }
  printf("key boards: %d runs; the longest first press needed %d ms\n", N, worst);
  for (int i = 0; i < 2000; i++) {                /* a right key stuck down: stays as V0.2 had it, no key runs by itself */
    switch_on(rnd(0, 12)); key7 = 1; run(rnd(500, 3000)); key9 = 1; run(rnd(300, 1500)); key9 = 0; run(500);
    check(enc_on && !steps && !enc_vkey, "a stuck key set something off");
  }
  printf("a key stuck down from switch-on: 2000 runs\n");
  if (bad) printf("FAILED: %d\n", bad); else puts("ALL PASSED");
  return bad != 0;
}
