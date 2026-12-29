/* IEEE 754 half precision (16-bit) floats, for calibrations kept in half the flash and RAM (#369).
 * 11 significant bits: a stored term is within 1 part in 2048 of what was measured, far finer than
 * the 0.1 dB the screens show. Integer-only, for the Rev.C's Cortex-M3, which has no FPU.
 * Rounds to nearest, ties to even, as a hardware conversion would. What a calibration never holds is
 * kept harmless: a value too large for 16 bits is stored as the largest one (65504), not as
 * infinity, and a NaN as zero. tools/test_cal16.c checks every 16-bit value both ways. */
#ifndef CAL16_H
#define CAL16_H
#include <stdint.h>
#include <string.h>

/* One copy each: at -O2 (Rev.D, V3) the compiler would otherwise copy them into each of the
 * fifty-odd places a calibration is read, for some 4 KB; a call costs nothing next to the
 * floating-point work done with each term */
#if defined(__GNUC__) && !defined(CAL16_INLINE)
#define CAL16_FN static __attribute__((noinline, unused))
#else
#define CAL16_FN static inline
#endif

CAL16_FN uint16_t dt_f2h(float f) {
  uint32_t u;
  memcpy(&u, &f, 4);
  uint32_t s = (u >> 16) & 0x8000u;
  u &= 0x7FFFFFFFu;
  if (u > 0x7F800000u) return (uint16_t)s;               /* NaN: zero */
  if (u >= 0x477FF000u) return (uint16_t)(s | 0x7BFFu);   /* 65520 and up, infinity too: the largest */
  if (u < 0x33000000u) return (uint16_t)s;               /* below 2^-25: rounds to zero */
  uint32_t e = u >> 23;
  if (e < 113) {                                         /* below 2^-14: a subnormal half */
    uint32_t m = (u & 0x7FFFFFu) | 0x800000u, sh = 126 - e;   /* sh 14 .. 24 */
    uint32_t r = m >> sh, rem = m & ((1u << sh) - 1), half = 1u << (sh - 1);
    if (rem > half || (rem == half && (r & 1))) r++;
    return (uint16_t)(s | r);
  }
  uint32_t h = (u - (112u << 23)) >> 13, rem = u & 0x1FFFu;
  if (rem > 0x1000u || (rem == 0x1000u && (h & 1))) h++;  /* a carry moves into the exponent, as it should */
  return (uint16_t)(s | h);
}

CAL16_FN float dt_h2f(uint16_t h) {
  uint32_t s = (uint32_t)(h & 0x8000u) << 16, e = (h >> 10) & 0x1Fu, m = h & 0x3FFu, u;
  if (e == 0) {
    if (!m) u = s;
    else {                                               /* subnormal: normalise */
      e = 1;
      while (!(m & 0x400u)) { m <<= 1; e--; }
      u = s | ((e + 112u) << 23) | ((m & 0x3FFu) << 13);
    }
  } else if (e == 31) u = s | 0x7F800000u | (m << 13);   /* never stored by dt_f2h */
  else u = s | ((e + 112u) << 23) | (m << 13);
  float f;
  memcpy(&f, &u, 4);
  return f;
}
#endif
