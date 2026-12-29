/* How the F V2 (Rev.D and Rev.C) keeps a calibration in flash, and how one saved by DT-2.0 is brought into
 * that form (#369). Kept apart from dipstick.c so tools/test_cal_store.c can check it on a PC.
 *
 * Since 2.x a calibration's terms are 16-bit floats (cal16.h): 301 points take 6,052 bytes, where
 * DT-2.0's 201 points of 32-bit floats took 8,072, so the slots stay where they were, each in its
 * own 8 KB. A slot of the new form carries PROPS_MAGIC; DT-2.0's carry FV2_MAGIC, which the new
 * form's never do, so neither is taken for the other.
 *
 * Needs freq_t and SWEEP_POINTS_MAX before it is included. */
#ifndef CAL_STORE_H
#define CAL_STORE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "cal16.h"

#define FV2_MAGIC      0x44543246u                  // "F2TD": settings, and DT-2.0's 32-bit calibrations
#define PROPS_MAGIC    0x48543246u                  // "F2TH": a calibration with 16-bit terms
#define CAL_OLD_POINTS 201                          // DT-2.0's calibrations: 201 points at most

typedef uint16_t cal_t;

typedef struct {
  uint32_t magic;
  freq_t _cal_frequency0, _cal_frequency1, _frequency0, _frequency1;
  uint16_t _cal_status, _sweep_points, _cal_sweep_points;
  uint8_t _reserved, _spare;
  cal_t _cal_data[5][SWEEP_POINTS_MAX][2];
  uint32_t checksum;
} properties_t;
_Static_assert(sizeof(properties_t) <= 0x2000, "a calibration fits its four sectors");

// A calibration as DT-2.0 saved it (NANOVNA_F_V2/dipstick.c at fv2-2.0 and fv2-revc-2.0)
typedef struct {
  uint32_t magic;
  freq_t _cal_frequency0, _cal_frequency1, _frequency0, _frequency1;
  uint16_t _cal_status, _sweep_points, _cal_sweep_points;
  uint8_t _reserved, _spare;
  float _cal_data[5][CAL_OLD_POINTS][2];
  uint32_t checksum;
} properties_f32_t;
_Static_assert(offsetof(properties_f32_t, _cal_data) == offsetof(properties_t, _cal_data), "the same header");
_Static_assert(sizeof(properties_f32_t) <= 0x2000, "DT-2.0's slots, four sectors each");

static uint32_t checksum(const void *p, uint32_t len) {
  const uint32_t *w = (const uint32_t *)p;
  uint32_t v = 0;
  for (uint32_t i = 0; i < len / 4; i++) v = ((v << 5) | (v >> 27)) + w[i];
  return v;
}

// A whole, checked calibration of the new form: the only kind that loads
static bool cal_props_ok(const properties_t *p) {
  return p->magic == PROPS_MAGIC && p->checksum == checksum(p, offsetof(properties_t, checksum));
}

// A whole, checked calibration as DT-2.0 saved it: the only kind that is converted. Anything else
// in a slot (erased, half written, damaged) is left as it is, does not load, and shows as NO CAL.
static bool cal16_old_ok(const properties_f32_t *o) {
  return o->magic == FV2_MAGIC && o->checksum == checksum(o, offsetof(properties_f32_t, checksum)) &&
         o->_cal_sweep_points <= CAL_OLD_POINTS && o->_sweep_points <= CAL_OLD_POINTS;
}

// DT-2.0's calibration o in the new form, ready to save: the same ranges, points and status,
// each term rounded to 16 bits. Points past the old ones are zero, as in a fresh calibration.
static void cal16_from_old(properties_t *p, const properties_f32_t *o) {
  memset(p, 0, sizeof *p);
  memcpy(p, o, offsetof(properties_f32_t, _cal_data));
  for (int k = 0; k < 5; k++)
    for (int i = 0; i < CAL_OLD_POINTS; i++) {
      p->_cal_data[k][i][0] = dt_f2h(o->_cal_data[k][i][0]);
      p->_cal_data[k][i][1] = dt_f2h(o->_cal_data[k][i][1]);
    }
  p->magic = PROPS_MAGIC;
  p->checksum = checksum(p, offsetof(properties_t, checksum));
}
#endif
