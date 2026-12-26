#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef SD_ASSETS
void dt_font_assets_init(void);
bool dt_font_asset_read(uint8_t asset, uint16_t offset, uint8_t *buffer, uint16_t length);
#endif