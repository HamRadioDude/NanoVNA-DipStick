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

typedef struct {
  uint32_t start;
  uint32_t stop;
  uint32_t points;
} dtapi_scan_args_t;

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

static inline dtapi_uint_status_t dtapi_parse_uint32_range(const char *text, uint32_t min,
                                                            uint32_t max, uint32_t *value) {
  dtapi_uint_status_t status = dtapi_parse_uint32(text, value);
  if (status != DTAPI_UINT_OK) return status;
  return *value >= min && *value <= max ? DTAPI_UINT_OK : DTAPI_UINT_RANGE;
}

static inline dtapi_uint_status_t dtapi_parse_scan_args(int argc, char *const argv[], int first,
                                                        uint32_t min_hz, uint32_t max_hz,
                                                        dtapi_scan_args_t *scan) {
  if (argv == NULL || scan == NULL || first < 0 || argc != first + 3) return DTAPI_UINT_INVALID;

  dtapi_scan_args_t parsed;
  dtapi_uint_status_t start = dtapi_parse_uint32(argv[first], &parsed.start);
  dtapi_uint_status_t stop = dtapi_parse_uint32(argv[first + 1], &parsed.stop);
  dtapi_uint_status_t points = dtapi_parse_uint32(argv[first + 2], &parsed.points);
  if (start == DTAPI_UINT_INVALID || stop == DTAPI_UINT_INVALID || points == DTAPI_UINT_INVALID)
    return DTAPI_UINT_INVALID;
  if (start == DTAPI_UINT_RANGE || stop == DTAPI_UINT_RANGE || points == DTAPI_UINT_RANGE ||
      !dtapi_scan_range_valid(parsed.start, parsed.stop, parsed.points, min_hz, max_hz))
    return DTAPI_UINT_RANGE;
  *scan = parsed;
  return DTAPI_UINT_OK;
}

static inline bool dtapi_csv_field_valid(const char *name) {
  if (name == NULL || *name == '\0') return false;
  for (const char *p = name; *p; p++)
    if (*p == ',' || *p == '\r' || *p == '\n') return false;
  return true;
}

#endif