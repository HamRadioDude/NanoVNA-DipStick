/*
 * Coil / Capacitor meter for the LiteVNA 64: what a part on PORT 1 is worth in henry or farad.
 *
 * Only arithmetic, so the same code runs in the firmware (vna_modules/dt_analyzer.c) and in the
 * host test (tools/sim). The firmware sweeps every calibrated range (HF ALL, VHF/UHF, LoRa/33cm),
 * highest first, and hands each sweep to dt_part_scan(); dt_part_merge() picks what to show.
 *
 * What it does, and what it cannot:
 *  - A coil reads as +X (inductive), a capacitor as -X. L = X / w and C = -1 / (w X), taken at
 *    the points where |X| is between DT_PART_XLO and DT_PART_XHI ohm: a reflection measurement
 *    is blind to a few ohms (the load is nearly 50 ohm off) and to a few kilohms alike.
 *  - Every real part has a self-resonance: a coil has stray capacitance (X turns from + to -),
 *    a capacitor has lead inductance (X turns from - to +). The sweep finds it, the points are
 *    kept below half of it, and the rest is corrected: L = X (1 - (f/fs)^2) / w.
 *  - When the part is too large or too small for every range it says so, with the limit, and no
 *    number. Nothing is shown from a value that is only the instrument's noise.
 *
 * This is free software; you can redistribute it and/or modify it under the terms of the GNU
 * General Public License as published by the Free Software Foundation; either version 3, or
 * (at your option) any later version.
 */
#ifndef DT_PART_H
#define DT_PART_H
#include <stdint.h>
#include <string.h>
#include <math.h>

#define DT_PART_XLO   5.0f       /* ohm: under this |X| the reading is mostly the calibration's error */
#define DT_PART_XHI   800.0f     /* ohm: over this the part is nearly an open */
#define DT_PART_XBIG  12000.0f   /* ohm: over this even the sign of X cannot be trusted */
#define DT_PART_NMAX  201        /* points of a sweep */
#define DT_PART_SRF_K 0.5f       /* points are kept below this part of the self-resonance */

enum { DT_PART_NONE = 0,         /* not measured yet */
       DT_PART_NOCAL,            /* no calibration to measure with */
       DT_PART_OK,               /* a coil or a capacitor, with a value */
       DT_PART_RES,              /* a resistor (val = ohm) */
       DT_PART_SHORT,            /* a short, or a coil too small to read */
       DT_PART_BIG,              /* too large for the lowest frequency calibrated (coil: L, capacitor: C) */
       DT_PART_SMALL };          /* too small for the highest frequency calibrated (nothing connected, for a capacitor) */

#define DT_PARTF_UNSTEADY 0x01   /* the points disagree: the value moves with frequency */
#define DT_PARTF_LOSSY    0x02   /* Q under 2: mostly resistive */
#define DT_PARTF_FEW      0x04   /* fewer than 6 points behind the value */

typedef struct {
  uint8_t state, cap, flags, n;  /* cap: 1 capacitor, 0 coil (for OK, BIG, SMALL) */
  float val;                     /* henry or farad (OK), ohm (RES) */
  float r, x, q, spread;         /* series resistance and |reactance| (ohm) and Q at f; how far the points are apart (fraction) */
  float f;                       /* Hz the value was read at */
  float srf;                     /* Hz of the part's own self-resonance, 0: not in the sweeps */
} dt_part_t;

typedef void (*dt_part_get_t)(int i, float *r, float *x);   /* the sweep's point i: R and X, in ohm */

static float dt_part_med(float *a, int n) {              /* sorts a; the middle */
  for (int i = 1; i < n; i++) {
    float t = a[i]; int j = i;
    while (j > 0 && a[j - 1] > t) { a[j] = a[j - 1]; j--; }
    a[j] = t;
  }
  return n & 1 ? a[n / 2] : 0.5f * (a[n / 2 - 1] + a[n / 2]);
}

/* A point, with what no number can hold (an open: Gamma of exactly 1) made large: R large, X on a capacitor's side */
static void dt_part_pt(dt_part_get_t get, int i, float *r, float *x) {
  get(i, r, x);
  if (!(*r > -1e6f && *r < 1e6f)) *r = 1e6f;
  if (!(*x > -1e6f && *x < 1e6f)) *x = *x > 0 && *x < 1e30f ? 1e6f : -1e6f;
}

/* One sweep of n points from f0 to f1 Hz. srf_coil / srf_cap carry the lowest self-resonance seen so far
   (0: none), found in the ranges above this one: a part's own comes from the lowest range it shows in.
   Past DT_PART_XBIG ohm the sign of X is only the instrument's noise (the part is nearly an open): such a
   point says "large", and nothing about coil or capacitor. */
static int dt_part_sg(float x) { return x >= 2.0f && x <= DT_PART_XBIG ? 1 : x <= -2.0f && x >= -DT_PART_XBIG ? -1 : 0; }

static void dt_part_scan(dt_part_get_t get, int n, float f0, float f1, float *srf_coil, float *srf_cap, dt_part_t *o) {
  float xs[DT_PART_NMAX], tmp[DT_PART_NMAX];
  memset(o, 0, sizeof *o);
  if (n > DT_PART_NMAX) n = DT_PART_NMAX;
  if (n < 8 || f1 <= f0) { o->state = DT_PART_NOCAL; return; }
  float df = (f1 - f0) / (float)(n - 1);
  for (int i = 0; i < n; i++) {
    float r, x;
    dt_part_pt(get, i, &r, &x);
    xs[i] = x;
    tmp[i] = r;
  }
  float mra = dt_part_med(tmp, n);                       /* far more resistance than reactance all over: a resistor (or a lossy thing) */
  for (int i = 0; i < n; i++) tmp[i] = xs[i] < 0 ? -xs[i] : xs[i];
  if (mra >= 1.5f && dt_part_med(tmp, n) < 0.3f * mra) { o->state = DT_PART_RES; o->val = mra; return; }
  /* the part's own self-resonance: where X turns over (between two readable points, a few points apart: a coil's
     turns through "large", a capacitor's through zero). Each side must hold for the next readable point, too. */
  int ic = -1, pj = -1; float fc = 0;
  for (int i = 0; i < n && ic < 0; i++) {
    int s = dt_part_sg(xs[i]);
    if (!s) continue;
    if (pj >= 0 && dt_part_sg(xs[pj]) != s && i - pj <= 24) {
      int ok = 1, pp = pj - 1, nn = i + 1;
      while (pp >= 0 && pj - pp <= 3 && !dt_part_sg(xs[pp])) pp--;
      while (nn < n && nn - i <= 3 && !dt_part_sg(xs[nn])) nn++;
      if (pj >= 2 && !(pp >= 0 && pj - pp <= 3 && dt_part_sg(xs[pp]) == dt_part_sg(xs[pj]))) ok = 0;   /* a second readable point on each side, */
      if (i < n - 3 && !(nn < n && nn - i <= 3 && dt_part_sg(xs[nn]) == s)) ok = 0;                    /* unless the sweep ends there */
      if (ok) {
        float a = xs[pj], b = xs[i];
        float t = a > 0 ? (1.0f / a) / (1.0f / a - 1.0f / b)     /* a coil's X goes through "large": 1/X is the straight one */
                        : a / (a - b);
        ic = pj; fc = f0 + df * ((float)pj + t * (float)(i - pj));
      }
    }
    pj = i;
  }
  int e = ic >= 0 ? ic + 1 : n;                          /* the points that are the part's own: before the turn */
  /* medians over the part's own points: |X|, R, |Z| */
  for (int i = 0; i < e; i++) tmp[i] = xs[i] < 0 ? -xs[i] : xs[i];
  float mx = dt_part_med(tmp, e);
  for (int i = 0; i < e; i++) { float r, x; dt_part_pt(get, i, &r, &x); tmp[i] = sqrtf(r * r + x * x); }
  float mz = dt_part_med(tmp, e);
  /* what kind of part: by the side of its first readable points (a coil is a capacitor again above its own
     resonance, so the end of the sweep does not say). With no readable point: almost no reactance is a coil too
     small or a capacitor too large, and the side of the lowest points tells them apart (a few tenths of an ohm
     is all there is to go by); far too much is an open, a capacitor's. */
  int cap, rd = 0, m = n < 8 ? n : 8;
  for (int i = 0; i < n && rd < 3; i++)
    if (dt_part_sg(xs[i]) && (xs[i] >= DT_PART_XLO || xs[i] <= -DT_PART_XLO)) rd++;
  for (int i = 0; i < m; i++) tmp[i] = xs[i];
  float m8 = dt_part_med(tmp, m);                        /* where the lowest points are */
  if (ic >= 0) cap = xs[ic] < 0;
  else if (mx < DT_PART_XLO) cap = m8 < -0.5f;           /* hardly any reactance: a few tenths of an ohm is all there is to go by */
  else if (m8 > -DT_PART_XBIG && m8 < DT_PART_XBIG) cap = m8 < 0;
  else cap = 1;                                          /* so far off that it is an open, a capacitor's */
  o->cap = (uint8_t)cap;
  if (ic >= 0) { if (cap) { if (*srf_cap == 0 || fc < *srf_cap) *srf_cap = fc; } else { if (*srf_coil == 0 || fc < *srf_coil) *srf_coil = fc; } }
  float sc = cap ? *srf_cap : *srf_coil;                 /* the self-resonance for this kind of part */
  o->srf = sc;
  /* the points a value can be read from: the right sign, the right size, well under the self-resonance */
  int nc = 0;
  float lim = sc > 0 ? sc * DT_PART_SRF_K : 0;
  for (int i = 0; i < e; i++) {
    float x = xs[i], ax = x < 0 ? -x : x, f = f0 + df * (float)i;
    if ((x < 0) != (cap != 0) || ax < DT_PART_XLO || ax > DT_PART_XHI) continue;
    if (lim > 0 && f > lim) continue;
    nc++;
  }
  if (nc < 3) {                                          /* nothing to read a value from */
    if (mx < DT_PART_XLO && cap && !rd) o->state = DT_PART_BIG;   /* hardly any reactance, on a capacitor's side: one too large */
    else if (mz < 1.5f) o->state = DT_PART_SHORT;
    else if (mx < DT_PART_XLO) o->state = cap ? DT_PART_BIG : DT_PART_SMALL;   /* hardly any reactance: a coil too small, a capacitor too large */
    else o->state = (mx > DT_PART_XHI && cap) || !rd ? DT_PART_SMALL : DT_PART_BIG;   /* too much: a capacitor too small, or an open; a coil too large (or too near its resonance) when a reading says so */
    if (o->state == DT_PART_SMALL && !rd && mx >= DT_PART_XLO) o->cap = 1;
    return;
  }
  /* the value at each of the lowest half of the points (the nearest to the true value: a part reads high, or
     low, nearer its own self-resonance), the middle of them, and how far apart they are */
  int h = (nc + 1) / 2; if (h < 3) h = 3;
  int k = 0;
  uint8_t idx[DT_PART_NMAX / 2 + 2];
  for (int i = 0; i < e && k < h; i++) {
    float x = xs[i], ax = x < 0 ? -x : x, f = f0 + df * (float)i;
    if ((x < 0) != (cap != 0) || ax < DT_PART_XLO || ax > DT_PART_XHI) continue;
    if (lim > 0 && f > lim) continue;
    float w = 6.2831853f * f, sf = sc > 0 ? f / sc : 0, corr = 1.0f - sf * sf;
    tmp[k] = cap ? corr / (w * ax) : ax / w * corr;
    idx[k] = (uint8_t)i; k++;
  }
  float sorted[DT_PART_NMAX / 2 + 2];
  for (int i = 0; i < k; i++) sorted[i] = tmp[i];
  float val = dt_part_med(sorted, k);
  float p20 = sorted[(k - 1) / 5], p80 = sorted[(k - 1) * 4 / 5];
  int best = 0; float bd = 1e30f;
  for (int i = 0; i < k; i++) { float d = tmp[i] - val; if (d < 0) d = -d; if (d < bd) { bd = d; best = i; } }
  float r, x;
  dt_part_pt(get, idx[best], &r, &x);
  if (r < 0.01f) r = 0.01f;
  float q = (x < 0 ? -x : x) / r;
  o->state = DT_PART_OK;
  o->val = val; o->f = f0 + df * (float)idx[best]; o->r = r; o->x = x < 0 ? -x : x; o->q = q > 999.0f ? 999.0f : q;
  o->spread = val > 0 ? (p80 - p20) / val : 0; o->n = (uint8_t)k;
  if (o->spread > 0.2f) o->flags |= DT_PARTF_UNSTEADY;
  if (q < 2.0f) o->flags |= DT_PARTF_LOSSY;
  if (k < 6) o->flags |= DT_PARTF_FEW;
}

/* The ranges run lowest first: res[0] is the lowest frequency calibrated, ok[i] says it was swept. The lowest range
   that reads the part wins: a part too large for it is too large, and the ranges above only see its stray effects. */
static void dt_part_merge(const dt_part_t *res, const uint8_t *ok, int n, dt_part_t *out) {
  int first = -1;
  memset(out, 0, sizeof *out);
  for (int i = 0; i < n; i++) if (ok[i] && first < 0) first = i;
  if (first < 0) { out->state = DT_PART_NOCAL; return; }
  if (res[first].state == DT_PART_RES || res[first].state == DT_PART_BIG) { *out = res[first]; return; }   /* a resistor's stray inductance is not a coil */
  for (int i = first; i < n; i++)
    if (ok[i] && res[i].state == DT_PART_OK) { *out = res[i]; return; }
  *out = res[first];
}

#define DT_PART_RANGES 3
typedef struct { float f0, f1; int n; } dt_part_range_t;   /* n 0: no calibration for this range */

/* All ranges, lowest first in rg[]: sweep(k) makes range k's sweep (the firmware loads its calibration and sweeps),
   get() reads it. They run highest first so that a lower range knows the self-resonance a higher one found. */
static void dt_part_run(const dt_part_range_t *rg, int nr, void (*sweep)(int k), dt_part_get_t get, dt_part_t *out) {
  dt_part_t res[DT_PART_RANGES];
  uint8_t ok[DT_PART_RANGES];
  float sc = 0, sk = 0;
  if (nr > DT_PART_RANGES) nr = DT_PART_RANGES;
  for (int k = nr - 1; k >= 0; k--) {
    ok[k] = 0;
    if (rg[k].n < 8) continue;
    sweep(k);
    dt_part_scan(get, rg[k].n, rg[k].f0, rg[k].f1, &sc, &sk, &res[k]);
    ok[k] = 1;
  }
  dt_part_merge(res, ok, nr, out);
}

/* Where each limit is, from the lowest and the highest frequency calibrated (Hz) */
static float dt_part_lmax(float flo) { return DT_PART_XHI / (6.2831853f * flo); }
static float dt_part_lmin(float fhi) { return DT_PART_XLO / (6.2831853f * fhi); }
static float dt_part_cmax(float flo) { return 1.0f / (6.2831853f * flo * DT_PART_XLO); }
static float dt_part_cmin(float fhi) { return 1.0f / (6.2831853f * fhi * DT_PART_XHI); }

#endif /* DT_PART_H */
