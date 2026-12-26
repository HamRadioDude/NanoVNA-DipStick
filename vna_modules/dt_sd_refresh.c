#include "nanovna.h"
#include "dt_gfx.h"
#include "dt_sd_refresh.h"

#define DT_REFRESH_BUFFER_PIXELS ((sizeof spi_buffer - sizeof(FATFS) - sizeof(FIL)) / sizeof spi_buffer[0])
#define DT_REFRESH_BAND_HEIGHT (DT_REFRESH_BUFFER_PIXELS / DT_DW)
_Static_assert(DT_REFRESH_BAND_HEIGHT >= 1, "The LCD buffer must hold at least one full-width row");
#define DT_REFRESH_BAND_COUNT ((DT_DH + DT_REFRESH_BAND_HEIGHT - 1) / DT_REFRESH_BAND_HEIGHT)

static uint32_t dt_refresh_hashes[DT_REFRESH_BAND_COUNT];
static bool dt_refresh_valid;

int dt_sd_refresh_buffer_pixels(void) {
  return DT_REFRESH_BUFFER_PIXELS;
}

bool dt_sd_refresh_should_flush(int y, int h, const uint16_t *pixels) {
  uint32_t hash = 2166136261u;
  for (int i = 0; i < DT_DW * h; i++) hash = (hash ^ pixels[i]) * 16777619u;
  unsigned band = (unsigned)y / DT_REFRESH_BAND_HEIGHT;
  if (band >= DT_REFRESH_BAND_COUNT) return true;
  if (dt_refresh_valid && dt_refresh_hashes[band] == hash) return false;
  dt_refresh_hashes[band] = hash;
  return true;
}

void dt_sd_refresh_complete(void) {
  dt_refresh_valid = true;
}

void dt_sd_refresh_invalidate(void) {
  dt_refresh_valid = false;
}