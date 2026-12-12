// Included by data_storage.c for the F072 SD build. Each object has two
// generations; only overwrite the older copy, then reopen and verify it.
#include "dt_slot.h"
uint16_t lastsaveid = NO_SAVE_SLOT;
enum { SD_CONFIG = SAVEAREA_MAX, SD_RESULTS, SD_WORK, SD_RECORDS };
enum { LEGACY_POINTS = 201, PREFIX = offsetof(properties_t, _cal_data),
       LEGACY_BYTES = PREFIX + CAL_TYPE_COUNT * LEGACY_POINTS * 4 + 4 };
_Static_assert(sizeof(properties_t) == PREFIX + CAL_TYPE_COUNT * SWEEP_POINTS_MAX * 4 + 4,
               "calibration file layout changed");
bool hsd_cal_resident = true;
bool hsd_samples_valid, hsd_coax_valid;
static int8_t source_copy = -1;
static uint8_t source_id;
static uint32_t source_gen;
static uint16_t source_points;
static int16_t window_start = -1;
static unsigned read_bytes;
static dt_slot_info_t slots[SAVEAREA_MAX];
static unsigned indexed;

typedef struct {
  uint32_t format, id, bytes, generation;
} sd_header_t;

static uint32_t sd_crc(uint32_t crc, const void *data, unsigned bytes) {
  // Four bits of the existing reflected CRC-32 per lookup; 64 bytes of flash.
  static const uint32_t nibble[16] = {
    0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
    0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c
  };
  const uint8_t *p = data;
  while (bytes--) {
    crc ^= *p++;
    crc = (crc >> 4) ^ nibble[crc & 15];
    crc = (crc >> 4) ^ nibble[crc & 15];
  }
  return crc;
}

static void sd_name(char path[12], unsigned id, int copy) {
  strcpy(path, "HSD1/R0.A");
  path[6] += id;
  path[8] += copy;
}

// A probe only ranks candidates. A payload read always verifies the entire
// object, including generation and slot identity, before reporting success.
static int sd_read(unsigned id, int copy, unsigned bytes, void *dst,
                   unsigned keep, uint32_t *generation, bool probe) {
  char name[12];
  sd_name(name, id, copy);
  FRESULT fr = f_open(fs_file, name, FA_READ);
  if (fr == FR_NO_FILE || fr == FR_NO_PATH) return 0;
  if (fr != FR_OK) return -1;
  sd_header_t h;
  UINT got;
  int ok = 0;
  if ((fr = f_read(fs_file, &h, sizeof h, &got)) != FR_OK || got != sizeof h) goto done;
  if (h.bytes != bytes && !(id < SAVEAREA_MAX && bytes == sizeof current_props &&
                            h.bytes == LEGACY_BYTES)) goto done;
  bytes = h.bytes;
  if (h.format != 0x31445348 || h.id != id || f_size(fs_file) != sizeof h + bytes + 4) goto done;
  if (probe) {
    *generation = h.generation;
    ok = 1;
    goto done;
  }
  uint32_t crc = sd_crc(~0u, &h, sizeof h), stored;
  uint8_t scratch[64];
  for (unsigned pos = 0; pos < bytes;) {
    UINT n = bytes - pos < sizeof scratch ? bytes - pos : sizeof scratch;
    if ((fr = f_read(fs_file, scratch, n, &got)) != FR_OK || got != n) goto done;
    crc = sd_crc(crc, scratch, n);
    if (pos < keep) memcpy((uint8_t *)dst + pos, scratch, keep - pos < n ? keep - pos : n);
    pos += n;
  }
  if ((fr = f_read(fs_file, &stored, 4, &got)) == FR_OK && got == 4 && stored == ~crc) {
    *generation = h.generation;
    read_bytes = bytes;
    ok = 1;
  }
done:
  if (f_close(fs_file) != FR_OK || fr != FR_OK) return -1;
  return ok;
}

// Return the newest CRC-valid copy and optionally collect its payload in
// that same pass. Don't reread 8 KiB of calibration just to copy its prefix.
static int sd_current(unsigned id, unsigned bytes, void *dst, unsigned keep, uint32_t *gen) {
  uint32_t a = 0, b = 0;
  int va = sd_read(id, 0, bytes, NULL, 0, &a, true);
  int vb = sd_read(id, 1, bytes, NULL, 0, &b, true);
  if (va < 0 || vb < 0) return -2;
  if (!va && !vb) return -1;
  int copy = vb && (!va || (int32_t)(b - a) > 0);
  for (int i = 0; i < va + vb; i++, copy ^= 1) {
    int ok = sd_read(id, copy, bytes, dst, keep, gen, false);
    if (ok < 0) return -2;
    if (ok) return copy;
  }
  return -1;
}

static int sd_load(unsigned id, unsigned bytes, void *dst, unsigned keep) {
  if (f_mount(fs_volume, "", 1) != FR_OK) return -1;
  uint32_t gen;
  int copy = sd_current(id, bytes, dst, keep, &gen);
  if (copy < 0) return copy == -1 ? 1 : -1;
  return 0;
}

static bool sd_write(const void *buf, UINT size) {
  UINT n;
  return f_write(fs_file, buf, size, &n) == FR_OK && n == size;
}

static int sd_save(unsigned id, const void *src, unsigned bytes) {
  if (f_mount(fs_volume, "", 1) != FR_OK) return -1;
  FRESULT fr = f_mkdir("HSD1");
  if (fr != FR_OK && fr != FR_EXIST) return -1;
  uint32_t gen = 0;
  int active = sd_current(id, bytes, NULL, 0, &gen);
  if (active == -2) return -1;
  int copy = active == 0;
  char name[12];
  sd_name(name, id, copy);
  sd_header_t h = {0x31445348, id, bytes, gen + 1};
  uint32_t crc = ~sd_crc(sd_crc(~0u, &h, sizeof h), src, bytes);
  if (f_open(fs_file, name, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) return -1;
  bool ok = sd_write(&h, sizeof h) && sd_write(src, bytes) && sd_write(&crc, sizeof crc);
  if (f_close(fs_file) != FR_OK || !ok) return -1;
  if (sd_read(id, copy, bytes, NULL, 0, &gen, false) != 1 || gen != h.generation) return -1;
  if (id < SAVEAREA_MAX || id == SD_WORK) {
    source_copy = copy;
    source_id = id;
    source_gen = gen;
    source_points = SWEEP_POINTS_MAX;
  }
  return 0;
}

void hsd_drop_window(void) { window_start = -1; }

static bool streaming, file_open;
void hsd_stream(bool active) {
  // The sweep thread owns the shared FatFS/LCD buffer until it yields to UI.
  if (file_open) f_close(fs_file);
  file_open = false;
  streaming = active;
}

// Only the coefficient window is live during a sweep. Unsaved USB-console
// calibrations get a private backing record, never an overwrite of a user slot.
bool hsd_begin_measurement(void) {
  if (!hsd_cal_resident) return true;
  if (cal_status && source_copy < 0 && sd_save(SD_WORK, &current_props, sizeof current_props))
    return false;
  hsd_cal_resident = false;
  hsd_drop_window();
  memset(measured, 0, sizeof measured);
  return true;
}

bool hsd_edit_cal(void) {
  hsd_samples_valid = hsd_coax_valid = false;
  if (!hsd_cal_resident && cal_status) {
    uint8_t header[PREFIX];
    memcpy(header, &current_props, PREFIX);
    uint32_t gen;
    bool ok = source_copy >= 0 && f_mount(fs_volume, "", 1) == FR_OK &&
              sd_read(source_id, source_copy, sizeof current_props, &current_props,
                       sizeof current_props, &gen, false) == 1 && gen == source_gen;
    memcpy(&current_props, header, PREFIX);
    if (!ok) {
      cal_status = 0;
      source_copy = -1;
      hsd_drop_window();
      return false;
    }
    if (source_points == LEGACY_POINTS) {
      // Expand backwards so the 201-point rows are not overwritten in transit.
      uint8_t *raw = (uint8_t *)cal_data;
      for (int t = CAL_TYPE_COUNT - 1; t >= 0; t--) {
        memmove(cal_data[t], raw + t * LEGACY_POINTS * 4, LEGACY_POINTS * 4);
        memset(cal_data[t] + LEGACY_POINTS, 0, (SWEEP_POINTS_MAX - LEGACY_POINTS) * 4);
      }
    }
  } else if (!hsd_cal_resident) {
    memset(cal_data, 0, sizeof cal_data);
  }
  hsd_cal_resident = true;
  source_copy = -1;
  hsd_drop_window();
  return true;
}

const cal_sample_t (*hsd_cal_window(int first, int last, int *base))[HSD_CAL_WINDOW][2] {
  if (window_start < 0 || first < window_start || last >= window_start + HSD_CAL_WINDOW) {
    char path[12];
    sd_name(path, source_id, source_copy);
    sd_header_t h;
    UINT got;
    if (source_copy < 0 || last >= source_points) goto fail;
    bool ok = true;
    if (!file_open) {
      if (f_mount(fs_volume, "", 1) != FR_OK || f_open(fs_file, path, FA_READ) != FR_OK) goto fail;
      file_open = true;
      ok = f_read(fs_file, &h, sizeof h, &got) == FR_OK && got == sizeof h &&
              h.id == source_id && h.generation == source_gen && h.format == 0x31445348 &&
              h.bytes == PREFIX + CAL_TYPE_COUNT * source_points * 4u + 4;
    }
    int n = source_points - first;
    if (n > HSD_CAL_WINDOW) n = HSD_CAL_WINDOW;
    for (int t = 0; ok && t < CAL_TYPE_COUNT; t++) {
      FSIZE_t pos = sizeof h + PREFIX + (t * source_points + first) * 4;
      ok = f_lseek(fs_file, pos) == FR_OK &&
           f_read(fs_file, current_props.window[t], n * 4, &got) == FR_OK && got == (UINT)n * 4;
    }
    if (!streaming) {
      file_open = false;
      if (f_close(fs_file) != FR_OK) goto fail;
    }
    if (!ok) goto fail;
    window_start = first;
  }
  *base = window_start;
  return current_props.window;
fail:
  hsd_stream(false);
  cal_status = 0;
  hsd_samples_valid = false;
  source_copy = -1;
  lastsaveid = NO_SAVE_SLOT;
  hsd_drop_window();
  return NULL;
}

int config_save(void) { return sd_save(SD_CONFIG, &config, sizeof config); }
int config_recall(void) {
  config_t saved;
  if (sd_load(SD_CONFIG, sizeof saved, &saved, sizeof saved) || saved._band_mode > 2) return -1;
  config = saved;
  return 0;
}

static void index_slot(unsigned id, const void *prefix) {
  // The input may be just the serialized header in spi_buffer.
  const uint8_t *p = prefix;
  dt_slot_info_t *s = &slots[id];
#define COPY_FIELD(field) memcpy(&s->field, p + offsetof(properties_t, field), sizeof s->field)
  COPY_FIELD(_cal_frequency0);
  COPY_FIELD(_cal_frequency1);
  COPY_FIELD(_cal_status);
  COPY_FIELD(_reserved);
#undef COPY_FIELD
  indexed |= 1u << id;
}

const dt_slot_info_t *dt_slot_info(unsigned id) {
  if (id >= SAVEAREA_MAX) return NULL;
  if (!(indexed & (1u << id))) {
    // Only the prefix is copied into the start of the shared SPI workspace.
    if (sd_load(id, sizeof current_props, spi_buffer, offsetof(properties_t, _cal_data))) {
      slots[id]._cal_status = 0;
      indexed |= 1u << id;
      return NULL;
    }
    index_slot(id, spi_buffer);
  }
  return slots[id]._cal_status ? &slots[id] : NULL;
}

static bool calibration_valid(void) {
  if (sweep_points < SWEEP_POINTS_MIN || sweep_points > SWEEP_POINTS_MAX ||
      cal_sweep_points < 2 || cal_sweep_points > SWEEP_POINTS_MAX) return false;
  if (!(cal_status & CALSTAT_APPLY)) return true;
  // A singular solve or a coefficient outside binary16's finite range must
  // not be persisted as a usable calibration. Test bits even with fast-math.
  for (unsigned t = 0; t < CAL_TYPE_COUNT; t++)
    for (unsigned p = 0; p < cal_sweep_points; p++)
      for (unsigned c = 0; c < 2; c++) {
        uint16_t bits;
        memcpy(&bits, &cal_data[t][p][c], sizeof bits);
        if ((bits & 0x7c00) == 0x7c00) return false;
      }
  return true;
}

int caldata_save(uint32_t id) {
  lastsaveid = NO_SAVE_SLOT;
  if (id >= SAVEAREA_MAX || !hsd_edit_cal() || !calibration_valid()) {
    cal_status &= ~CALSTAT_APPLY;
    return -1;
  }
  if (sd_save(id, &current_props, sizeof current_props)) return -1;
  index_slot(id, &current_props);
  lastsaveid = id;
  return 0;
}

bool caldata_verify(uint32_t id) {
  // A successful caldata_save has already closed and independently read and
  // checked the complete record. A failed save clears lastsaveid first.
  return id < SAVEAREA_MAX && lastsaveid == id;
}

int caldata_recall(uint32_t id) {
  lastsaveid = NO_SAVE_SLOT;
  hsd_samples_valid = false;
  if (id == NO_SAVE_SLOT) return 0;
  if (id >= SAVEAREA_MAX) return -1;
  uint8_t header[PREFIX];
  uint32_t gen;
  int copy = f_mount(fs_volume, "", 1) == FR_OK ?
             sd_current(id, sizeof current_props, header, PREFIX, &gen) : -1;
  if (copy < 0) {
    cal_status = 0;
    source_copy = -1;
    hsd_drop_window();
    indexed &= ~(1u << id);
    return -1;
  }
  unsigned capacity = read_bytes == LEGACY_BYTES ? LEGACY_POINTS : SWEEP_POINTS_MAX;
  uint16_t n, cn;
  memcpy(&n, header + offsetof(properties_t, _sweep_points), sizeof n);
  memcpy(&cn, header + offsetof(properties_t, _cal_sweep_points), sizeof cn);
  if (n < SWEEP_POINTS_MIN || n > SWEEP_POINTS_MAX || cn < 2 || cn > capacity) {
    cal_status = 0;
    indexed &= ~(1u << id);
    source_copy = -1;
    hsd_drop_window();
    return -1;
  }
  memcpy(&current_props, header, PREFIX);
  source_points = capacity;
  source_id = id;
  source_copy = copy;
  source_gen = gen;
  hsd_cal_resident = false;
  hsd_drop_window();
  lastsaveid = id;
  index_slot(id, &current_props);
  return 0;
}

int dt_sd_results(void *data, unsigned bytes, bool write) {
  return write ? sd_save(SD_RESULTS, data, bytes) : sd_load(SD_RESULTS, bytes, data, bytes);
}

int clear_all_config_prop_data(void) {
  if (f_mount(fs_volume, "", 1) != FR_OK) return -1;
  int status = 0;
  for (unsigned id = 0; id < SD_RECORDS; id++) {
    for (int copy = 0; copy < 2; copy++) {
      char name[12];
      sd_name(name, id, copy);
      FRESULT fr = f_unlink(name);
      if (fr != FR_OK && fr != FR_NO_FILE && fr != FR_NO_PATH) status = -1;
    }
  }
  indexed = 0;
  source_copy = -1;
  hsd_drop_window();
  lastsaveid = NO_SAVE_SLOT;
  cal_status = 0;
  return status;
}
