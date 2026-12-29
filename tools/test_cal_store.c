/* Host test for NANOVNA_F_V2/cal_store.h: calibrations saved by the released DT-2.0 still load
 * after the change to 16-bit terms and 301 points (#369), or show as NO CAL.
 *
 *   gcc -O1 -I NANOVNA_F_V2 -o test_cal_store tools/test_cal_store.c -lm && ./test_cal_store
 *
 * The firmware converts each slot at start-up with cal16_old_ok() and cal16_from_old(), then
 * loads only what passes cal_props_ok(); the screens list a slot that does not as NO CAL
 * (vna_modules/dt_ui.c). This feeds those functions slot images made as DT-2.0 made them.
 */
#include <stdio.h>
#include <math.h>
#include <stdint.h>
typedef uint32_t freq_t;
#define SWEEP_POINTS_MAX 301
#include "cal_store.h"

static int failed;
static void expect(const char *what, int ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) failed = 1; }

/* ---- DT-2.0 as released: copied from NANOVNA_F_V2/dipstick.c at the tags fv2-2.0 and fv2-revc-2.0 ---- */
#define DT20_SWEEP_POINTS_MAX 201
#define DT20_FV2_MAGIC      0x44543246u                  // "F2TD"
typedef struct {
  uint32_t magic;
  freq_t _cal_frequency0, _cal_frequency1, _frequency0, _frequency1;
  uint16_t _cal_status, _sweep_points, _cal_sweep_points;
  uint8_t _reserved, _spare;
  float _cal_data[5][DT20_SWEEP_POINTS_MAX][2];
  uint32_t checksum;
} dt20_properties_t;
static uint32_t dt20_checksum(const void *p, uint32_t len) {
  const uint32_t *w = (const uint32_t *)p;
  uint32_t v = 0;
  for (uint32_t i = 0; i < len / 4; i++) v = ((v << 5) | (v >> 27)) + w[i];
  return v;
}
/* ---- end of DT-2.0 ---- */

/* A slot DT-2.0 would have saved: its own caldata_save() sets the magic and checksum like this */
static void dt20_slot(dt20_properties_t *p, int points, uint32_t f0, uint32_t f1, uint16_t status, uint8_t name) {
  memset(p, 0, sizeof *p);
  p->_cal_frequency0 = p->_frequency0 = f0;
  p->_cal_frequency1 = p->_frequency1 = f1;
  p->_cal_status = status;
  p->_sweep_points = p->_cal_sweep_points = (uint16_t)points;
  p->_reserved = name;
  for (int k = 0; k < 5; k++)
    for (int i = 0; i < points; i++) {                /* terms of every size a calibration holds */
      double a = (k + 1) * 0.37 + i * 0.011;
      double mag = k == 0 ? 0.02 + 0.03 * sin(a) * sin(a) : k == 4 ? 2e-4 * (1 + cos(a)) : 0.5 + 0.4 * cos(a);
      p->_cal_data[k][i][0] = (float)(mag * cos(a * 3));
      p->_cal_data[k][i][1] = (float)(mag * sin(a * 3));
    }
  p->magic = DT20_FV2_MAGIC;
  p->checksum = dt20_checksum(p, offsetof(dt20_properties_t, checksum));
}

static int same_header(const properties_t *p, const dt20_properties_t *o) {
  return p->_cal_frequency0 == o->_cal_frequency0 && p->_cal_frequency1 == o->_cal_frequency1 &&
         p->_frequency0 == o->_frequency0 && p->_frequency1 == o->_frequency1 && p->_cal_status == o->_cal_status &&
         p->_sweep_points == o->_sweep_points && p->_cal_sweep_points == o->_cal_sweep_points && p->_reserved == o->_reserved;
}

/* every term within half a 16-bit step of DT-2.0's, and nothing past its points */
static int same_terms(const properties_t *p, const dt20_properties_t *o, int points) {
  for (int k = 0; k < 5; k++)
    for (int i = 0; i < SWEEP_POINTS_MAX; i++)
      for (int j = 0; j < 2; j++) {
        float v = dt_h2f(p->_cal_data[k][i][j]);
        if (i >= points) { if (v != 0) return 0; continue; }
        float w = o->_cal_data[k][i][j];
        if (fabsf(v - w) > fabsf(w) / 2048 * 1.0001f + 6e-8f) return 0;   /* 6e-8: a subnormal's half step */
      }
  return 1;
}

int main(void) {
  static dt20_properties_t old;
  static properties_t neu;
  union { dt20_properties_t p; uint8_t b[sizeof(dt20_properties_t)]; } img;

  /* 1. the layout DT-2.0 wrote is the one the conversion reads */
  expect("DT-2.0's slot layout: 8,072 bytes, terms from byte 28, checksum at byte 8,068",
         sizeof(dt20_properties_t) == 8072 && offsetof(dt20_properties_t, _cal_data) == 28 &&
         offsetof(dt20_properties_t, checksum) == 8068);
  expect("cal_store.h reads exactly that layout",
         sizeof(properties_f32_t) == sizeof(dt20_properties_t) &&
         offsetof(properties_f32_t, _cal_data) == offsetof(dt20_properties_t, _cal_data) &&
         offsetof(properties_f32_t, checksum) == offsetof(dt20_properties_t, checksum) &&
         offsetof(properties_f32_t, _cal_sweep_points) == offsetof(dt20_properties_t, _cal_sweep_points) &&
         FV2_MAGIC == DT20_FV2_MAGIC);
  expect("a 301-point calibration fits DT-2.0's 8 KB slot (6,052 bytes)", sizeof(properties_t) == 6052);

  /* 2. DT-2.0 calibrations load after the update */
  const struct { int points; uint32_t f0, f1; uint16_t status; const char *what; } cases[] = {
    {201, 1500000u, 31000000u, 0x00FFu, "HF, 201 points, full calibration"},
    {201, 50000000u, 1500000000u, 0x0033u, "VHF/UHF, 201 points, reflection only"},
    {101, 7000000u, 7300000u, 0x00FFu, "a Custom range, 101 points"},
    {2, 14000000u, 14350000u, 0x000Fu, "the smallest: 2 points"},
  };
  for (unsigned c = 0; c < sizeof cases / sizeof cases[0]; c++) {
    char what[160];
    dt20_slot(&old, cases[c].points, cases[c].f0, cases[c].f1, cases[c].status, (uint8_t)(c + 1));
    memcpy(&img.p, &old, sizeof old);
    int conv = cal16_old_ok((const properties_f32_t *)img.b);
    if (conv) cal16_from_old(&neu, (const properties_f32_t *)img.b);
    snprintf(what, sizeof what, "DT-2.0 %s: converted, loads, same range, points and status, terms within 1/2048", cases[c].what);
    expect(what, conv && cal_props_ok(&neu) && same_header(&neu, &old) && same_terms(&neu, &old, cases[c].points));
  }

  /* 3. converted once only; a slot of the new form is not touched */
  dt20_slot(&old, 201, 1500000u, 31000000u, 0x00FFu, 7);
  cal16_from_old(&neu, (const properties_f32_t *)(const void *)&old);
  {
    static uint8_t slot[0x2000];
    memset(slot, 0xFF, sizeof slot);
    memcpy(slot, &neu, sizeof neu);                   /* the rewritten slot as it stands in flash */
    expect("a converted slot is not converted again (its magic is not DT-2.0's)",
           !cal16_old_ok((const properties_f32_t *)slot) && cal_props_ok((const properties_t *)slot));
    properties_t again;
    cal16_from_old(&again, (const properties_f32_t *)(const void *)&old);
    expect("converting the same DT-2.0 slot twice gives the same bytes", !memcmp(&again, &neu, sizeof neu));
  }

  /* 4. anything else in a slot does not load, so the screens show NO CAL */
  const char *bad[] = {
    "an erased slot",
    "a DT-2.0 slot whose write stopped halfway",
    "a DT-2.0 slot with one term damaged",
    "a DT-2.0 slot with a wrong checksum",
    "a slot claiming more points than DT-2.0 had",
  };
  for (int t = 0; t < 5; t++) {
    dt20_slot(&old, 201, 1500000u, 31000000u, 0x00FFu, 3);
    memcpy(&img.p, &old, sizeof old);
    switch (t) {
      case 0: memset(img.b, 0xFF, sizeof img.b); break;
      case 1: memset(img.b + sizeof img.b / 2, 0xFF, sizeof img.b - sizeof img.b / 2); break;
      case 2: img.b[4000] ^= 0x10; break;
      case 3: img.p.checksum ^= 1; break;
      case 4: img.p._cal_sweep_points = img.p._sweep_points = 301;
              img.p.checksum = dt20_checksum(&img.p, offsetof(dt20_properties_t, checksum)); break;
    }
    char what[160];
    snprintf(what, sizeof what, "%s: left as it is, does not load (NO CAL)", bad[t]);
    expect(what, !cal16_old_ok((const properties_f32_t *)img.b) && !cal_props_ok((const properties_t *)(const void *)img.b));
  }

  /* 5. a new calibration is never taken for DT-2.0's, and DT-2.0's never loads unconverted */
  dt20_slot(&old, 201, 1500000u, 31000000u, 0x00FFu, 3);
  expect("DT-2.0's slot does not load as one of the new form without converting",
         !cal_props_ok((const properties_t *)(const void *)&old));

  printf(failed ? "SOME FAILED\n" : "ALL PASSED\n");
  return failed;
}
