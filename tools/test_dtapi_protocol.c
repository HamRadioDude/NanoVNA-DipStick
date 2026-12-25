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

  check("invalid CSV field delimiter rejected",
        !dtapi_csv_field_valid("bad,band") && !dtapi_csv_field_valid("bad\nband"));
  check("normal choke band name accepted", dtapi_csv_field_valid("20m"));

  printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "ALL PASSED", failures);
  return failures != 0;
}