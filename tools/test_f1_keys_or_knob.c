/* Host test for the original NanoVNA-F's keys-or-knob check (issue #339). It takes enc_sample() and
 * its variables straight out of NANOVNA_F_V2/hw.c and runs them against a model of both boards: a
 * knob whose contacts go to ground, and keys that go to 3.3 V, with pins that take a few
 * milliseconds to follow the processor's weak pull. Build and run:
 *   python3 -c "s=open('NANOVNA_F_V2/hw.c').read();open('/tmp/enc_extract.h','w').write(s[s.index('static volatile uint8_t enc_on;'):s.index('void SysTick_Handler(void)')])"
 *   gcc -O1 -I/tmp -o /tmp/t tools/test_f1_keys_or_knob.c && /tmp/t
 * GPL v3 or later, like DipStick. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint32_t bsrr_w, syst_csr = 7; static int pull7 = 1, pull9 = 1;   /* pulls: 1 up, 0 down */
static int lag;                 /* ms an open pin takes to follow its pull */
static int key7, key9;          /* key board: key pressed drives the pin high */
static int gnd7, gnd9;          /* knob board: contact closed to ground */
static int v7 = 1, v9 = 1, age7, age9;
static uint32_t pins_idr(void) { return ((uint32_t)v7 << 7) | ((uint32_t)v9 << 9); }
#define GPIOC 0
#define G_BSRR(x) bsrr_w
#define G_IDR(x) pins_idr()
#define SYST_CSR syst_csr
#include "enc_extract.h"
static void pins(void) {
  if (bsrr_w) { if (bsrr_w & (1u<<7)) pull7 = 1; if (bsrr_w & (1u<<23)) pull7 = 0; if (bsrr_w & (1u<<9)) pull9 = 1; if (bsrr_w & (1u<<25)) pull9 = 0; bsrr_w = 0; }
  int t7 = key7 ? 1 : gnd7 ? 0 : pull7, t9 = key9 ? 1 : gnd9 ? 0 : pull9;
  int hard7 = key7 || gnd7, hard9 = key9 || gnd9;
  if (t7 != v7) { if (hard7 || ++age7 > lag) { v7 = t7; age7 = 0; } } else age7 = 0;
  if (t9 != v9) { if (hard9 || ++age9 > lag) { v9 = t9; age9 = 0; } } else age9 = 0;
}
static int steps;
static void tick(void) { pins(); if (syst_csr & 2) enc_sample(); if (enc_pending) { steps += enc_pending; enc_pending = 0; } }
static void reset(int l) { lag = l; pull7 = pull9 = v7 = v9 = 1; key7 = key9 = gnd7 = gnd9 = 0; enc_on = 1; enc_prev = 3; enc_acc = 0; enc_pending = 0; enc_knob_seen = enc_key_hits = enc_probe_t = 0; syst_csr = 7; steps = 0; bsrr_w = 0; age7 = age9 = 0; }
static void run(int ms) { while (ms--) tick(); }
static void click(int dir, int ph) { /* one detent: A then B to ground, released in the same order */
  int *a = dir > 0 ? &gnd7 : &gnd9, *b = dir > 0 ? &gnd9 : &gnd7;
  *a = 1; run(ph); *b = 1; run(ph); *a = 0; run(ph); *b = 0; run(ph);
}
int main(void) {
  int bad = 0;
  for (int l = 0; l <= 12; l += 4) {
    reset(l); run(1000); for (int i = 0; i < 5; i++) { click(1, 5); run(60); }
    printf("knob, lag %2d ms: idle 1 s then 5 clicks right: steps %+d, knob_seen %d, enc_on %d\n", l, steps, enc_knob_seen, enc_on);
    if (!enc_on || !enc_knob_seen || steps < 4) bad++;
    int s0 = steps; for (int i = 0; i < 20; i++) { click(-1, 3); run(50); }
    printf("                 then 20 clicks left: steps %+d (want -20)\n", steps - s0); if (steps - s0 != -20) bad++;
    reset(l); for (int i = 0; i < 5; i++) { click(1, 5); run(60); }
    printf("knob, lag %2d ms: 5 clicks right straight after switch-on: steps %+d\n", l, steps); if (!enc_on || steps < 4) bad++;
    reset(l); run(5000);
    printf("keys, lag %2d ms: 5 s untouched: enc_on %d, knob_seen %d, steps %d\n", l, enc_on, enc_knob_seen, steps); if (enc_knob_seen || steps) bad++;
    for (int hold = 100; hold <= 400; hold += 100) { reset(l); run(777); key7 = 1; int t = 0; while (t < hold && enc_on) { tick(); t++; } int on = enc_on; run(hold - t); key7 = 0; run(300);
      printf("keys, lag %2d ms: right key held %3d ms: %s after %d ms, steps %d, pull7 %d\n", l, hold, on ? "NOT seen" : "seen as keys", t, steps, pull7); if (steps) bad++; if (hold >= 300 && on) bad++; }
    reset(l); run(500); key9 = 1; run(600); key9 = 0; run(100);
    printf("keys, lag %2d ms: left key held 600 ms: enc_on %d, pulls %d %d, sample irq %s\n", l, enc_on, pull7, pull9, syst_csr & 2 ? "on" : "off"); if (enc_on || pull7 || pull9 || (syst_csr & 2)) bad++;
  }
  printf(bad ? "FAILED: %d\n" : "ALL PASSED\n", bad); return bad != 0;
}
