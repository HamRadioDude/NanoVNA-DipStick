/* DipStick display conversion. GPL v3 or later, same as NanoVNA-D. */
#pragma once

float dt_rl_db(float swr);

// Linear 0..30 dB scale shared by traces and Tune meters.
static inline int dt_rl_height(float swr, int span) {
  float db = dt_rl_db(swr);
  return db >= 30.0f ? span : (int)(db * span / 30.0f);
}
