#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef SD_ASSETS
int dt_sd_refresh_buffer_pixels(void);
bool dt_sd_refresh_should_flush(int y, int h, const uint16_t *pixels);
void dt_sd_refresh_complete(void);
void dt_sd_refresh_invalidate(void);
#endif