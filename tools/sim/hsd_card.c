// Host block device for the real F072 FatFS configuration and SD store.
// run_hsd.sh supplies a disposable FAT volume; never open a physical device.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ch.h"
#include "nanovna.h"

config_t config;
properties_t current_props;
_Alignas(8) pixel_t spi_buffer[SPI_BUFFER_SIZE];
static FILE *card;
static bool present = true;
static int writes_before_removal = -1;

DSTATUS disk_status(BYTE drive) { return drive || !present ? STA_NOINIT : 0; }
DSTATUS disk_initialize(BYTE drive) { return disk_status(drive); }
DWORD get_fattime(void) { return 1u << 21 | 1u << 16; }
DRESULT disk_ioctl(BYTE drive, BYTE cmd, void *buf) {
  (void)buf;
  return !disk_status(drive) && cmd == CTRL_SYNC && !fflush(card) ? RES_OK : RES_ERROR;
}
DRESULT disk_read(BYTE drive, BYTE *buf, LBA_t sector, UINT n) {
  if (disk_status(drive) || fseek(card, (long)sector * 512, SEEK_SET)) return RES_NOTRDY;
  return fread(buf, 512, n, card) == n ? RES_OK : RES_ERROR;
}
DRESULT disk_write(BYTE drive, const BYTE *buf, LBA_t sector, UINT n) {
  if (writes_before_removal == 0) present = false;
  if (disk_status(drive) || fseek(card, (long)sector * 512, SEEK_SET)) return RES_NOTRDY;
  if (writes_before_removal > 0) writes_before_removal--;
  return fwrite(buf, 512, n, card) == n ? RES_OK : RES_ERROR;
}

#include "../../data_storage.c"

static void reboot(void) {
  f_mount(NULL, "", 0);
  memset(spi_buffer, 0xa5, sizeof spi_buffer);
  memset(&current_props, 0, sizeof current_props);
  memset(&config, 0, sizeof config);
  memset(slots, 0, sizeof slots);
  indexed = 0;
  lastsaveid = NO_SAVE_SLOT;
  source_copy = -1;
  hsd_cal_resident = true;
  hsd_drop_window();
}

int main(int argc, char **argv) {
  assert(argc == 2);
  card = fopen(argv[1], "r+b");
  assert(card);
  assert(config_recall() != 0 && dt_slot_info(0) == NULL);
  assert(~sd_crc(~0u, "123456789", 9) == 0xcbf43926u);
  config._reserved[0] = 3;
  assert(config_save() == 0);
  config._reserved[0] = 4;
  assert(config_save() == 0);
  sweep_points = cal_sweep_points = SWEEP_POINTS_MAX;
  cal_status = CALSTAT_APPLY;
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    cal_frequency0 = 1000000 + id;
    cal_frequency1 = 31000000 + id;
    for (int k = 0; k < CAL_TYPE_COUNT; k++)
      for (int p = 0; p < SWEEP_POINTS_MAX; p++) {
        cal_data[k][p][0] = id + k + p / 256.0f;
        cal_data[k][p][1] = -cal_data[k][p][0];
      }
    assert(!caldata_save(id) && caldata_verify(id));
  }
  reboot();
  assert(!config_recall() && config._reserved[0] == 4);
  for (int id = 0; id < SAVEAREA_MAX; id++) {
    const dt_slot_info_t *info = dt_slot_info(id);
    assert(info && info->_cal_frequency0 == 1000000u + id);
    assert(!caldata_recall(id) && cal_sweep_points == 401 && !hsd_cal_resident);
    assert(hsd_begin_measurement());
    for (int p = 0; p < 401; p++) {
      int base;
      const cal_sample_t (*w)[HSD_CAL_WINDOW][2] = hsd_cal_window(p, p < 400 ? p+1 : p, &base);
      assert(w);
      for (int k = 0; k < CAL_TYPE_COUNT; k++)
        assert(w[k][p-base][1] == (cal_sample_t)-(id + k + p / 256.0f));
      measured[0][p][0] = p + .125f;
      measured[1][p][1] = -p - .25f;
    }
    for (int p = 0; p < 401; p++)
      assert(measured[0][p][0] == p + .125f && measured[1][p][1] == -p - .25f);
  }
  puts("Reboot: seven 401-point slots paged all five terms without damaging either trace.");

  // Damage the newest config copy through FatFS, leaving its length intact.
  assert(f_open(fs_file, "HSD1/R7.B", FA_WRITE) == FR_OK);
  assert(f_lseek(fs_file, sizeof(sd_header_t) + 5) == FR_OK);
  UINT n;
  assert(f_write(fs_file, "!", 1, &n) == FR_OK && n == 1);
  assert(f_close(fs_file) == FR_OK);
  assert(!config_recall() && config._reserved[0] == 3);
  puts("CRC: corrupt newest settings fell back to the previous generation.");

  for (int cut = 0; cut < 7; cut++) {
    assert(!caldata_recall(0));
    cal_frequency0 = 2000000;
    writes_before_removal = cut;
    assert(caldata_save(0) != 0);
    writes_before_removal = -1;
    present = true;
    reboot();
    assert(!caldata_recall(0) && cal_frequency0 == 1000000);
  }
  puts("Interrupted saves: seven card-removal points preserved the last good slot.");
  assert(hsd_edit_cal());
  uint16_t inf = 0x7c00;
  memcpy(&cal_data[0][400][0], &inf, sizeof inf);
  assert(caldata_save(0) != 0 && !(cal_status & CALSTAT_APPLY));
  assert(!caldata_recall(0) && hsd_edit_cal() && cal_data[0][400][0] == 400 / 256.0f);
  cal_data[2][400][1] = -12.25f;
  assert(hsd_begin_measurement()); // edited, unsaved calibration has private backing
  int base;
  const cal_sample_t (*w)[HSD_CAL_WINDOW][2] = hsd_cal_window(400, 400, &base);
  assert(w && w[2][400-base][1] == -12.25f);
  present = false;
  assert(!hsd_cal_window(0, 1, &base) && !(cal_status & CALSTAT_APPLY));
  present = true;

  // The old H-SD binary serialized five term-major arrays with a 201-point stride.
  uint8_t legacy[LEGACY_BYTES] = {0};
  sweep_points = cal_sweep_points = LEGACY_POINTS;
  cal_status = CALSTAT_APPLY;
  memcpy(legacy, &current_props, PREFIX);
  for (int t = 0; t < CAL_TYPE_COUNT; t++)
    for (int p = 0; p < LEGACY_POINTS; p++) {
      cal_sample_t pair[2] = { t, -p };
      memcpy(legacy + PREFIX + (t * LEGACY_POINTS + p) * 4, pair, 4);
    }
  assert(clear_all_config_prop_data() == 0);
  assert(sd_save(1, legacy, sizeof legacy) == 0);
  assert(!caldata_recall(1) && cal_sweep_points == 201);
  w = hsd_cal_window(199, 200, &base);
  assert(w && w[4][200-base][0] == 4 && w[4][200-base][1] == -200);
  assert(hsd_edit_cal() && cal_data[4][200][1] == -200 && cal_data[3][0][0] == 3);
  assert(!caldata_save(1) && !caldata_recall(1) && source_points == 401 && cal_sweep_points == 201);
  puts("Legacy slot load, editing and upgrade, private backing and mid-sweep card loss passed.");
  // Real results reads/writes alias the same SPI array as the FatFS objects.
  const unsigned result_bytes = 1520;
  memset(spi_buffer, 0x3c, result_bytes);
  assert(!dt_sd_results(spi_buffer, result_bytes, true));
  memset(spi_buffer, 0, sizeof spi_buffer);
  assert(!dt_sd_results(spi_buffer, result_bytes, false));
  for (unsigned i = 0; i < result_bytes; i++) assert(((uint8_t *)spi_buffer)[i] == 0x3c);
  present = false;
  assert(config_save() != 0 && caldata_recall(0) != 0 && !(cal_status & CALSTAT_APPLY));
  assert(config_recall() != 0 && config._reserved[0] == 0);
  assert(clear_all_config_prop_data() != 0);
  present = true;
  assert(clear_all_config_prop_data() == 0);
  reboot();
  assert(config_recall() != 0 && dt_slot_info(0) == NULL);
  fclose(card);
  puts("Results, shared SPI workspace and missing-card fallback passed.");
  return 0;
}
