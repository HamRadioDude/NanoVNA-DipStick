/* Included by dt_ui.c with its calibration state and helpers in scope. */
#ifdef SD_ASSETS
#include "sd_manager.h"
#endif
#ifdef __USE_SD_CARD__
static void dt_sd_name(char *n, int id) { strcpy(n, "DIPSTICK/SLOT0.CAL"); n[13] = '0' + id; }

// Returns the number of slots written, or -1 with no card
static int dt_sd_backup(void) {
  char name[20];
#ifdef SD_ASSETS
  if (sd_manager_mount() != FR_OK) return -1;
  FRESULT dir_result = sd_manager_mkdir("DIPSTICK");
  if (dir_result != FR_OK && dir_result != FR_EXIST) return -1;
#else
  if (f_mount(fs_volume, "", 1) != FR_OK) return -1;
  f_mkdir("DIPSTICK");                             // fine if it is already there
#endif
  int n = 0;
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    const properties_t *p = get_properties(id);
    dt_sd_name(name, id);
    if (!p) {
#ifdef SD_ASSETS
      (void)sd_manager_delete(name);
#else
      f_unlink(name);
#endif
      continue;                                     // empty slot: no stale file
    }
#ifdef SD_ASSETS
    if (sd_manager_write(name, p, sizeof(properties_t), false) == FR_OK) n++;
#else
    UINT w = 0;
    if (f_open(fs_file, name, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) continue;
    f_write(fs_file, p, sizeof(properties_t), &w);
    if (f_close(fs_file) == FR_OK && w == sizeof(properties_t)) n++;
#endif
  }
  DT_LOG("sd backup %d", n);
  return n;
}

// Each valid DIPSTICK/SLOTn.CAL goes back into slot n; mark != 0 labels them.
// Returns the number restored, or -1 with no card
static int dt_sd_restore(uint8_t mark) {
  char name[20];
#ifdef SD_ASSETS
  if (sd_manager_mount() != FR_OK) return -1;
#else
  if (f_mount(fs_volume, "", 1) != FR_OK) return -1;
#endif
  int n = 0;
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    UINT r = 0;
    dt_sd_name(name, id);
#ifdef SD_ASSETS
    FSIZE_t size = 0;
    if (sd_manager_read(name, 0, &current_props, sizeof(properties_t), &r, &size) != FR_OK ||
        size != sizeof(properties_t) || r != sizeof(properties_t)) continue;
    bool ok = true;
#else
    if (f_open(fs_file, name, FA_READ) != FR_OK) continue;
    bool ok = f_size(fs_file) == sizeof(properties_t) &&
              f_read(fs_file, &current_props, sizeof(properties_t), &r) == FR_OK && r == sizeof(properties_t);
    f_close(fs_file);
#endif
    ok = ok && current_props.magic == PROPERTIES_MAGIC &&
         dt_old_checksum((const uint32_t *)&current_props, sizeof(properties_t) - 4) == current_props.checksum &&
         (current_props._cal_status & CALSTAT_APPLY) && current_props._cal_sweep_points >= 2 &&
         current_props._cal_sweep_points <= SWEEP_POINTS_MAX;
    DT_LOG("sd restore %d: %s", id, ok ? "ok" : "skip");
    if (!ok) continue;
    if (mark) current_props._reserved = mark;
    caldata_save(id);
    n++;
  }
  // Back to a calibration that matches what is on screen
  if (dt_band >= 0) dt_select_band(dt_band);
  else { int sl = dt_any_cal_slot(); if (sl >= 0) load_properties(sl); }
  return n;
}
#else
static int dt_sd_backup(void) { return -1; }
static int dt_sd_restore(uint8_t mark) { (void)mark; return -1; }
#endif