#pragma once
#include <stddef.h>
#include <stdint.h>

#define DT_STARTER_POINTS 51
#define DT_STARTER_FILE_RECORDS 3
#define DT_STARTER_FILE_HEADER_SIZE 16u

typedef struct {
  uint32_t f0, f1;
  uint8_t slot;
  float e[3][DT_STARTER_POINTS][2];
} dt_starter_t;

_Static_assert(sizeof(dt_starter_t) == 1236, "starter asset record layout changed");
_Static_assert(offsetof(dt_starter_t, e) == 12, "starter asset data offset changed");