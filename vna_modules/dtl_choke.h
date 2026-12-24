// Choke Check arithmetic (make TARGET=F072 CHOKE=1), apart from the screen in dtl_ui.c so that
// tools/test_choke.c tests the code the firmware runs and not a copy of it.
#ifndef DTL_CHOKE_H
#define DTL_CHOKE_H
#include <stdbool.h>

// What sits in series between the two center pins, from the zeroed S21 = re + j im: in that
// 100 ohm loop S21 = 100 / (100 + Z), so Z = 100 (1 / S21 - 1). X has the sign stock NanoVNA-D's
// S21 Xser has: + is inductive.
static void l_ck_z(float re, float im, float *r, float *x) {
  float p = re * re + im * im;
  if (p < 1e-12f) p = 1e-12f;
  *r = 100.0f * (re / p - 1.0f); *x = -100.0f * im / p;
}
static int l_ck_dbr(float d) { return (int)(d < 0 ? d - 0.5f : d + 0.5f); }   // whole dB, rounded
// Stars as on DT-2.0, judged by the rounded whole dB shown on screen:
// 33 dB down (about 4.4 k ohm) 5, 30 (3 k) 4, 25 (1.7 k) 3, 20 (900) 2, 10 (220) 1
static int l_ck_stars(float db) {
  int d = l_ck_dbr(db);
  return d <= -33 ? 5 : d <= -30 ? 4 : d <= -25 ? 3 : d <= -20 ? 2 : d <= -10 ? 1 : 0;
}
// R clearly below zero above the noise floor means the leads upset the reading (as DT-2.0)
static bool l_ck_leads_bad(float r, float x, float db) {
  float ax = x < 0 ? -x : x;
  return db >= -40.0f && r < -5.0f && r < -0.2f * ax;
}
// The two fixture sweeps, raw. Something gets through: |S21| 0.01 (40 dB down) or more. Not 0.25:
// one H reads a full reflection as 0.09 raw (issue #45), and its good zero would be refused.
static bool l_ck_through(float re, float im) { return re * re + im * im >= 1e-4f; }
// ISOLN over 0.1 (20 dB down): the leads are still joined
static bool l_ck_joined(float re, float im) { return re * re + im * im > 0.01f; }

#endif
