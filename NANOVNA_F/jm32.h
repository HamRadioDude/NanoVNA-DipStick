// SPDX-License-Identifier: GPL-3.0-or-later
// DeepVNA 101 HW3.2 only. All timing constants are milliseconds.
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum {
  JM_QUEUE_LIMIT = 32,
  JM_RF_ATTEMPTS = 3, JM_RF_RETRY_MS = 5,
  JM_READOUT_IDLE_MS = 14, JM_READOUT_MAX_MS = 60,
  JM_SWEEP_IDLE_MS = 75, JM_SWEEP_GRACE_MS = 400
};

typedef struct {
  volatile int steps;
  volatile uint32_t overflows;  // saturating diagnostic counter
} JmQueue;

static inline void jm_enqueue(JmQueue *q, int step) {
  if (!step) return;
  int next = q->steps + step;
  if (next >= -JM_QUEUE_LIMIT && next <= JM_QUEUE_LIMIT) q->steps = next;
  else if (q->overflows != UINT32_MAX) ++q->overflows;
}

// Caller excludes the SysTick writer until the update has finished.
static inline int jm_take(JmQueue *q, bool all) {
  int count = q->steps;
  int step = all ? count : (count > 0) - (count < 0);
  q->steps = count - step;
  return step;
}

typedef struct {
  uint32_t first, last;
  bool active;
} JmScroll;

static inline void jm_turn(JmScroll *s, uint32_t now) {
  if (!s->active) s->first = now;
  s->last = now;
  s->active = true;
}

// Yield briefly on the first turn. After the grace period even continuous
// scrolling must allow acquisition to advance. Keep servicing input per point.
static inline bool jm_defer(JmScroll *s, uint32_t now, bool swr) {
  if (!swr || now - s->last >= JM_SWEEP_IDLE_MS) s->active = false;
  return s->active && now - s->first < JM_SWEEP_GRACE_MS;
}
