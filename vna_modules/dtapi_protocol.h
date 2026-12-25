#ifndef DTAPI_PROTOCOL_H
#define DTAPI_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#define DTAPI_SCAN_POINTS_MAX 201U

typedef enum {
  DTAPI_UINT_OK,
  DTAPI_UINT_INVALID,
  DTAPI_UINT_RANGE
} dtapi_uint_status_t;

static inline dtapi_uint_status_t dtapi_parse_uint32(const char *text, uint32_t *value) {
  if (text == NULL || value == NULL || *text == '\0') return DTAPI_UINT_INVALID;
  uint32_t parsed = 0;
  bool overflow = false;
  for (const char *p = text; *p; p++) {
    if (*p < '0' || *p > '9') return DTAPI_UINT_INVALID;
    uint32_t digit = (uint32_t)(*p - '0');
    if (!overflow) {
      if (parsed > (UINT32_MAX - digit) / 10U) overflow = true;
      else parsed = parsed * 10U + digit;
    }
  }
  if (overflow) return DTAPI_UINT_RANGE;
  *value = parsed;
  return DTAPI_UINT_OK;
}

static inline bool dtapi_scan_range_valid(uint32_t start, uint32_t stop, uint32_t points,
                                          uint32_t min_hz, uint32_t max_hz) {
  return start >= min_hz && stop > start && stop <= max_hz &&
         points >= 2U && points <= DTAPI_SCAN_POINTS_MAX &&
         (uint64_t)(stop - start) >= (uint64_t)(points - 1U);
}

static inline bool dtapi_csv_field_valid(const char *name) {
  if (name == NULL || *name == '\0') return false;
  for (const char *p = name; *p; p++)
    if (*p == ',' || *p == '\r' || *p == '\n') return false;
  return true;
}

#endif