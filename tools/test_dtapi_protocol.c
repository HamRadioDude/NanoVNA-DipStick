#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../vna_modules/dtapi_protocol.h"

static int failures;

static void check(const char *name, bool condition) {
  printf("  %s %s\n", condition ? "ok  " : "FAIL", name);
  if (!condition) failures++;
}

int main(void) {
  uint32_t value = 0;
  dtapi_scan_args_t scan;
  char *scan_command[] = {"scan", "50000", "2700000000", "201"};
  check("minimum frequency and 2 points accepted",
        dtapi_scan_range_valid(50000U, 50001U, 2U, 50000U, 2700000000U));
  check("maximum H4 frequency and 201 points accepted",
        dtapi_scan_range_valid(50000U, 2700000000U, 201U, 50000U, 2700000000U));
  check("stop must exceed start",
        !dtapi_scan_range_valid(50000U, 50000U, 2U, 50000U, 2700000000U));
  check("range must fit strictly increasing points",
        !dtapi_scan_range_valid(50000U, 50001U, 3U, 50000U, 2700000000U));
  check("point count lower bound", !dtapi_scan_range_valid(50000U, 50001U, 1U, 50000U, 2700000000U));
  check("point count upper bound", !dtapi_scan_range_valid(50000U, 50001U, 202U, 50000U, 2700000000U));
  check("Companion range above H4 hardware maximum rejected",
        !dtapi_scan_range_valid(50000U, 3000000000U, 201U, 50000U, 2700000000U));

  check("decimal UINT32 maximum parsed",
        dtapi_parse_uint32("4294967295", &value) == DTAPI_UINT_OK && value == UINT32_MAX);
  check("uint32 overflow distinguished",
        dtapi_parse_uint32("4294967296", &value) == DTAPI_UINT_RANGE);
  check("very long integer overflow detected",
        dtapi_parse_uint32("999999999999999999999999999999999999999", &value) == DTAPI_UINT_RANGE);
  check("non-decimal argument rejected", dtapi_parse_uint32("50k", &value) == DTAPI_UINT_INVALID);
  check("sign rejected", dtapi_parse_uint32("-1", &value) == DTAPI_UINT_INVALID);
  check("integer range accepted",
        dtapi_parse_uint32_range("75", 50U, 75U, &value) == DTAPI_UINT_OK && value == 75U);
  check("integer outside range rejected",
        dtapi_parse_uint32_range("76", 50U, 75U, &value) == DTAPI_UINT_RANGE);

  check("scan command arguments parsed as a validated request",
        dtapi_parse_scan_args(4, scan_command, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_OK &&
        scan.start == 50000U && scan.stop == 2700000000U && scan.points == 201U);
  char *invalid_scan[] = {"scan", "50k", "2700000000", "201"};
  check("invalid scan number distinguished from range errors",
        dtapi_parse_scan_args(4, invalid_scan, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_INVALID);
  char *out_of_range_scan[] = {"scan", "50000", "3000000000", "201"};
  check("scan hardware limit reported as range error",
        dtapi_parse_scan_args(4, out_of_range_scan, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_RANGE);
  check("scan argument count validated before parsing",
        dtapi_parse_scan_args(3, scan_command, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_INVALID);

  check("invalid CSV field delimiter rejected",
        !dtapi_csv_field_valid("bad,band") && !dtapi_csv_field_valid("bad\nband"));
  check("normal choke band name accepted", dtapi_csv_field_valid("20m"));

  printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "ALL PASSED", failures);
  return failures != 0;
}