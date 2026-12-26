/* Included by dt_ui.c with its calibration state and helpers in scope. */
#ifdef SD_ASSETS
#include "sd_manager.h"
#endif
#if !defined(DT_V2) && defined(DT_STARTERS) && !DT_STARTERS
#include "dt_starter.h"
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
#ifdef DT_SIM_SD_STARTERS
static int dt_sd_restore(uint8_t mark) { (void)mark; return 0; }
#else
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
#endif

#if !defined(DT_V2) && defined(DT_STARTERS) && !DT_STARTERS
#define DT_STARTER_FILE "DIPSTICK/DATA/STARTERS.DAT"
#define DT_STARTER_FILE_PAYLOAD_SIZE (DT_STARTER_FILE_RECORDS * sizeof(dt_starter_t))

typedef struct {
  uint32_t f0, f1;
  uint8_t slot;
  uint8_t padding[3];
} dt_starter_prefix_t;

_Static_assert(sizeof(dt_starter_prefix_t) == offsetof(dt_starter_t, e), "starter prefix layout changed");

static FRESULT dt_sd_asset_read(const char *name, FSIZE_t offset, void *buffer,
                                UINT capacity, UINT *read, FSIZE_t *file_size) {
#ifdef SD_ASSETS
  return sd_manager_read(name, offset, buffer, capacity, read, file_size);
#else
  FRESULT result = f_open(fs_file, name, FA_READ);
  if (result != FR_OK) { *read = 0; *file_size = 0; return result; }
  *file_size = f_size(fs_file);
  if (offset > *file_size) result = FR_INVALID_PARAMETER;
  else if (f_lseek(fs_file, offset) != FR_OK) result = FR_DISK_ERR;
  else result = f_read(fs_file, buffer, capacity, read);
  FRESULT close_result = f_close(fs_file);
  if (result == FR_OK && close_result != FR_OK) result = close_result;
  return result;
#endif
}

static uint32_t dt_starter_crc32(uint32_t crc, const uint8_t *data, UINT size) {
  while (size--) {
    crc ^= *data++;
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1));
  }
  return crc;
}

static bool dt_sd_asset_read_exact(FSIZE_t offset, void *buffer, UINT capacity, FSIZE_t expected_size) {
  UINT read = 0;
  FSIZE_t file_size = 0;
  return dt_sd_asset_read(DT_STARTER_FILE, offset, buffer, capacity, &read, &file_size) == FR_OK &&
         file_size == expected_size && read == capacity;
}

static int dt_sd_restore_starters(void) {
  uint8_t header[DT_STARTER_FILE_HEADER_SIZE];
  uint8_t chunk[128];
  UINT read = 0;
  FSIZE_t file_size = 0;
#ifdef SD_ASSETS
  if (sd_manager_mount() != FR_OK) return -1;
#else
  if (f_mount(fs_volume, "", 1) != FR_OK) return -1;
#endif
  if (dt_sd_asset_read(DT_STARTER_FILE, 0, header, sizeof header, &read, &file_size) != FR_OK ||
      read != sizeof header || file_size != DT_STARTER_FILE_HEADER_SIZE + DT_STARTER_FILE_PAYLOAD_SIZE ||
      memcmp(header, "DTS1", 4) || header[4] != 1 || header[5] != 0 ||
      header[6] != DT_STARTER_FILE_RECORDS || header[7] != 0 ||
      header[8] != (uint8_t)sizeof(dt_starter_t) || header[9] != (uint8_t)(sizeof(dt_starter_t) >> 8) ||
      header[10] || header[11]) {
    DT_LOG("sd starters: invalid header");
    return -1;
  }

  uint32_t expected_crc = (uint32_t)header[12] | (uint32_t)header[13] << 8 |
                          (uint32_t)header[14] << 16 | (uint32_t)header[15] << 24;
  uint32_t crc = 0xffffffffu;
  FSIZE_t offset = DT_STARTER_FILE_HEADER_SIZE;
  FSIZE_t remaining = DT_STARTER_FILE_PAYLOAD_SIZE;
  while (remaining) {
    UINT count = remaining > sizeof chunk ? sizeof chunk : (UINT)remaining;
    if (!dt_sd_asset_read_exact(offset, chunk, count, file_size)) {
      DT_LOG("sd starters: read error");
      return -1;
    }
    crc = dt_starter_crc32(crc, chunk, count);
    offset += count;
    remaining -= count;
  }
  if ((crc ^ 0xffffffffu) != expected_crc) {
    DT_LOG("sd starters: CRC error");
    return -1;
  }

  int installed = 0;
  for (int k = 0; k < DT_STARTER_FILE_RECORDS; k++) {
    FSIZE_t record_offset = DT_STARTER_FILE_HEADER_SIZE + (FSIZE_t)k * sizeof(dt_starter_t);
    dt_starter_prefix_t starter;
    if (!dt_sd_asset_read_exact(record_offset, &starter, sizeof starter, file_size) ||
        starter.f0 >= starter.f1 || starter.slot >= SAVEAREA_MAX) {
      DT_LOG("sd starters: invalid record %d", k);
      break;
    }

    UINT float_size = sizeof(float);
    float expected_short = 0;
    FSIZE_t short_offset = record_offset + offsetof(dt_starter_t, e) +
                           (2u * DT_STARTER_POINTS * 2u * sizeof(float));
    if (!dt_sd_asset_read_exact(short_offset, &expected_short, float_size, file_size)) break;

    const properties_t *p = get_properties(starter.slot);
    bool stale = p && p->_reserved == DT_CAL_STARTER &&
                 p->_cal_data[CAL_SHORT][0][0] != expected_short;
    if (!stale && dt_cal_slot_for(starter.f0, starter.f1) >= 0) continue;

    int slot = starter.slot;
    if (p && !stale) {
      slot = -1;
      for (int id = 0; id < SAVEAREA_MAX && slot < 0; id++) if (!get_properties(id)) slot = id;
      if (slot < 0) continue;
    }

    cal_frequency0 = starter.f0;
    cal_frequency1 = starter.f1;
    cal_sweep_points = DT_STARTER_POINTS;
    cal_status = CALSTAT_ED | CALSTAT_ES | CALSTAT_ER | CALSTAT_APPLY;
    bool ok = true;
    for (int term = 0; term < 3; term++) {
      FSIZE_t data_offset = record_offset + offsetof(dt_starter_t, e) +
                            (FSIZE_t)term * DT_STARTER_POINTS * 2u * sizeof(float);
      if (!dt_sd_asset_read_exact(data_offset, cal_data[term],
                                  DT_STARTER_POINTS * 2u * sizeof(float), file_size)) {
        ok = false;
        break;
      }
    }
    if (!ok) break;
    for (int i = 0; i < DT_STARTER_POINTS; i++) {
      cal_data[CAL_THRU][i][0] = 1; cal_data[CAL_THRU][i][1] = 0;
      cal_data[CAL_ISOLN][i][0] = 0; cal_data[CAL_ISOLN][i][1] = 0;
    }
    current_props._reserved = DT_CAL_STARTER;
    caldata_save(slot);
    DT_LOG("SD starter -> slot %d", slot);
    installed++;
  }
  if (dt_band >= 0) dt_select_band(dt_band);
  else { int sl = dt_any_cal_slot(); if (sl >= 0) load_properties(sl); else cal_status &= ~CALSTAT_APPLY; }
  return installed;
}
#endif
#else
static int dt_sd_backup(void) { return -1; }
static int dt_sd_restore(uint8_t mark) { (void)mark; return -1; }
#if !defined(DT_V2) && defined(DT_STARTERS) && !DT_STARTERS
static int dt_sd_restore_starters(void) { return -1; }
#endif
#endif