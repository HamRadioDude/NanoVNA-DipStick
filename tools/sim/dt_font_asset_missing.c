/* Host-only stub to exercise the built-in-font fallback in the simulator. */
#include "dt_fonts.h"
#include "sd_manager.h"
#include <string.h>
#if defined(DT_SIM_SD_FONT_FILES) || defined(DT_SIM_SD_STARTERS)
#include <stdio.h>
#include <stdlib.h>
#endif
static uint8_t dt_sim_preview_data[512];
static FSIZE_t dt_sim_preview_size;

void dt_sim_set_preview_data(const uint8_t *data, FSIZE_t size) {
  if (!data || size > sizeof dt_sim_preview_data) return;
  memcpy(dt_sim_preview_data, data, size);
  dt_sim_preview_size = size;
}

void dt_font_assets_init(void) {
#ifdef DT_SIM_SD_FONT_FILES
  dt_font_huge.sd_asset = DT_FONT_ASSET_HUGE;
  dt_font_title.sd_asset = DT_FONT_ASSET_TITLE;
  dt_font_big.sd_asset = DT_FONT_ASSET_BIG;
  dt_font_bodyb.sd_asset = DT_FONT_ASSET_BODYB;
#else
  dt_font_huge.sd_asset = 0;
  dt_font_title.sd_asset = 0;
  dt_font_big.sd_asset = 0;
  dt_font_bodyb.sd_asset = 0;
#endif
}

bool dt_font_asset_read(uint8_t asset, uint16_t offset, uint8_t *buffer, uint16_t length) {
#ifdef DT_SIM_SD_FONT_FILES
  static const char *const names[] = {
    NULL, "HUGE.FNT", "TITLE.FNT", "BIG.FNT", "BODYB.FNT",
  };
  if (asset >= sizeof names / sizeof names[0] || !names[asset] || !buffer || !length)
    return false;
  const char *root = getenv("DT_SIM_SD_FONT_DIR");
  if (!root) root = "../../sdcard/dipstick/fonts";
  char path[256];
  if (snprintf(path, sizeof path, "%s/%s", root, names[asset]) >= (int)sizeof path)
    return false;
  FILE *file = fopen(path, "rb");
  if (!file) return false;
  bool ok = fseek(file, 20L + offset, SEEK_SET) == 0 && fread(buffer, 1, length, file) == length;
  fclose(file);
  if (ok) dt_sim_sd_font_reads++;
  return ok;
#else
  (void)asset;
  (void)offset;
  (void)buffer;
  (void)length;
  return false;
#endif
}

void sd_manager_init(FATFS *volume, FIL *file) {
  (void)volume;
  (void)file;
}

bool sd_manager_is_mounted(void) { return false; }
FRESULT sd_manager_mount(void) {
#ifdef DT_SIM_SD_STARTERS
  return FR_OK;
#else
  return FR_NOT_READY;
#endif
}
FRESULT sd_manager_unmount(void) { return FR_OK; }
BYTE sd_manager_format_options(LBA_t sectors) { (void)sectors; return 0; }
FRESULT sd_manager_format(void) { return FR_NOT_READY; }

FRESULT sd_manager_list(const TCHAR *path, uint32_t first, sd_manager_entry_t *entries,
                        UINT capacity, UINT *count) {
  (void)path;
  (void)first;
  (void)entries;
  (void)capacity;
  if (count) *count = 0;
  return FR_NOT_READY;
}

FRESULT sd_manager_stat(const TCHAR *path, FILINFO *info) { (void)path; (void)info; return FR_NOT_READY; }
FRESULT sd_manager_mkdir(const TCHAR *path) { (void)path; return FR_NOT_READY; }
FRESULT sd_manager_delete(const TCHAR *path) { (void)path; return FR_NOT_READY; }
FRESULT sd_manager_rename(const TCHAR *old_path, const TCHAR *new_path) {
  (void)old_path;
  (void)new_path;
  return FR_NOT_READY;
}
FRESULT sd_manager_read(const TCHAR *path, FSIZE_t offset, void *buffer, UINT capacity,
                        UINT *read, FSIZE_t *file_size) {
  if (read) *read = 0;
  if (file_size) *file_size = 0;
#ifdef DT_SIM_SD_STARTERS
  if (path && !strcmp(path, "DIPSTICK/DATA/STARTERS.DAT") && buffer && read && file_size) {
    const char *asset_path = getenv("DT_SIM_STARTER_FILE");
    if (!asset_path) asset_path = "../../sdcard/dipstick/data/STARTERS.DAT";
    FILE *asset = fopen(asset_path, "rb");
    if (!asset) return FR_NO_FILE;
    if (fseek(asset, 0, SEEK_END) != 0) { fclose(asset); return FR_DISK_ERR; }
    long length = ftell(asset);
    if (length < 0 || fseek(asset, (long)offset, SEEK_SET) != 0) { fclose(asset); return FR_DISK_ERR; }
    *file_size = (FSIZE_t)length;
    if (offset > *file_size) { fclose(asset); return FR_INVALID_PARAMETER; }
    FSIZE_t remaining = *file_size - offset;
    UINT count = remaining < capacity ? (UINT)remaining : capacity;
    *read = (UINT)fread(buffer, 1, count, asset);
    if (ferror(asset)) { fclose(asset); return FR_DISK_ERR; }
    fclose(asset);
    return FR_OK;
  }
#endif
  if (path && !strcmp(path, "DT_SIM_PREVIEW.TXT") && buffer && read && file_size) {
    *file_size = dt_sim_preview_size;
    if (offset > dt_sim_preview_size) return FR_INVALID_PARAMETER;
    FSIZE_t remaining = dt_sim_preview_size - offset;
    UINT count = remaining < capacity ? (UINT)remaining : capacity;
    memcpy(buffer, &dt_sim_preview_data[offset], count);
    *read = count;
    return FR_OK;
  }
  return FR_NOT_READY;
}
FRESULT sd_manager_write(const TCHAR *path, const void *buffer, uint32_t length, bool append) {
  (void)path;
  (void)buffer;
  (void)length;
  (void)append;
  return FR_NOT_READY;
}

static void __attribute__((constructor)) simulate_missing_card(void) {
  dt_font_assets_init();
}