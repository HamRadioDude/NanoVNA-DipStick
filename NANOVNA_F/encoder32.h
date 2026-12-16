// SPDX-License-Identifier: GPL-3.0-or-later
// DeepVNA 101 HW3.2 experimental decoder, 14 December 2026
#pragma once
#include <stdint.h>

typedef struct {
  uint8_t previous;
  int8_t quarter_steps;
} Encoder32;

static inline uint8_t encoder_phase(uint32_t port) {
  return ((port >> 7) & 1u) | ((port >> 8) & 2u);
}

// Count a complete Gray cycle. Contact bounce cancels on the reverse edge.
static inline int encoder_update(Encoder32 *e, uint8_t phase) {
  static const int8_t delta[16] = {
     0, 1,-1, 0,
    -1, 0, 0, 1,
     1, 0, 0,-1,
     0,-1, 1, 0
  };
  unsigned old = e->previous;
  e->previous = phase;
  if ((old ^ phase) == 3) {
    e->quarter_steps = 0;
    return 0;
  }
  e->quarter_steps += delta[4 * old + phase];
  if (e->quarter_steps == 4 || e->quarter_steps == -4) {
    int direction = e->quarter_steps / 4;
    e->quarter_steps = 0;
    return direction;
  }
  return 0;
}
