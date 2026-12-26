#include "nanovna.h"
#include "dtapi.h"
#include "dtapi_protocol.h"

#include <string.h>

int shell_printf(const char *fmt, ...);

static int32_t dtapi_fixed(float value, float scale) {
  if (!(value == value)) return -2147483647L;
  float scaled = value * scale;
  if (scaled >= 2147483000.0f) return 2147483000L;
  if (scaled <= -2147483000.0f) return -2147483000L;
  return (int32_t)(scaled >= 0 ? scaled + 0.5f : scaled - 0.5f);
}

static uint32_t dtapi_swr(float value) {
  if (!(value == value) || value >= 655.35f) return 65535;
  return (uint32_t)(value * 100.0f + 0.5f);
}

static int dtapi_cal_state(void) {
  if (!(cal_status & CALSTAT_APPLY)) return 0;
  return current_props._reserved == DT_CAL_STARTER ? 2 : 1;
}

static void dtapi_cal_print(void) {
  dt_api_calibration_t state;
  dt_api_cal_status(&state);
  shell_printf("DTAPI/1 CAL\r\nS,%u,%u,%u,%u,%u,%u,%U,%U\r\nEND\r\n",
               state.flags, state.range, state.step, state.warning, state.complete, state.active,
               (uint32_t)state.start, (uint32_t)state.stop);
}

static void dtapi_caps(void) {
  static const char *const regions[] = {"", "R1", "R2", "R3"};
  shell_printf("DTAPI/1 CAPS\r\nN,DipStick\r\nS,%d,%d,%d,%U,%d,%u,%U,%U\r\n",
               dt_band, dt_itu, dt_mode, (uint32_t)dt_target_freq,
               dtapi_cal_state(), cal_status,
               (uint32_t)cal_frequency0, (uint32_t)cal_frequency1);
#ifdef SD_ASSETS
  shell_printf("F,scan,tune,calibration,cable,coax,results,config,chart,advanced,loss,filter,choke,files");
#else
  shell_printf("F,scan,tune,calibration,cable,coax,results,config,chart,advanced,loss,filter,choke");
#endif
  shell_printf("\r\n");
  for (int b = 0; b < DT_BAND_COUNT; b++)
    shell_printf("B,%d,%U,%U,%d,%s\r\n", b,
                 (uint32_t)dt_band_lo(b), (uint32_t)dt_band_hi(b),
                 dt_band_cal_slot(b), dt_bands[b].name);
  for (int mode = 0; mode < DT_MODE_COUNT; mode++)
    shell_printf("M,%d,%s\r\n", mode, dt_mode_name(mode));
  for (int region = DT_ITU_R1; region <= DT_ITU_R3; region++)
    shell_printf("R,%d,%s\r\n", region, regions[region]);
  shell_printf("A,swr,SWR Chart\r\nA,smith,Smith chart\r\nA,rx,R + jX chart\r\nA,coax,Coax Test\r\n"
               "A,loss,Loss / Gain\r\nA,filter,Filter Check\r\nA,choke,Choke Check\r\n");
  shell_printf("END\r\n");
}

static const char *const dtapi_config_fields[] = {
  "theme", "brightness", "screen", "jog", "reference", "region", "generator", "connection", "serial_speed"
};

static void dtapi_config_print(void) {
  shell_printf("DTAPI/1 CONFIG\r\n");
  for (int i = 0; i < DT_API_CFG_COUNT; i++) {
    int32_t value = dt_api_config(i, 0, false);
    if (value >= 0) shell_printf("C,%s,%D\r\n", dtapi_config_fields[i], value);
  }
  shell_printf("END\r\n");
}

static int DTAPI_PARTB_CODE dtapi_s21_prepare(uint32_t start, uint32_t stop, uint32_t points) {
  int slot = dt_s21_slot(start, stop, start, stop, 1);
  if (slot < 0) return -1;
  if (load_properties(slot) != 0) return -1;
  if (!dt_sweep_now(start, stop, (uint16_t)points)) return -2;
  return 0;
}

static bool DTAPI_PARTB_CODE dtapi_sweep_matches(uint32_t start, uint32_t stop, uint32_t points, bool s21) {
  if (sweep_points != points) return false;
  freq_t previous = 0;
  for (uint32_t i = 0; i < points; i++) {
    freq_t frequency = getFrequency((uint16_t)i);
    if (frequency < start || frequency > stop || (i && frequency <= previous)) return false;
    if (i == 0 && frequency != start) return false;
    if (i == points - 1U && frequency != stop) return false;
    if (s21 && dtapi_fixed(dt_s21_db((int)i), 100) == -2147483647L) return false;
    previous = frequency;
  }
  return true;
}

static void DTAPI_PARTB_CODE dtapi_scan(uint32_t start, uint32_t stop, uint32_t points, int chart) {
  static const char *const charts[] = {"swr", "smith", "rx", "loss"};
  if (chart == 3) {
    int status = dtapi_s21_prepare(start, stop, points);
    if (status < 0) {
      shell_printf(status == -1 ? "DTAPI/1 ERR STATE\r\n" : "DTAPI/1 ERR NO_RESULT\r\n");
      return;
    }
  } else {
    int slot = dt_cal_slot_for(start, stop);
    if (slot >= 0) {
      if (load_properties(slot) != 0) {
        shell_printf("DTAPI/1 ERR STATE\r\n");
        return;
      }
    } else cal_status &= (uint16_t)~CALSTAT_APPLY;
    if (!dt_sweep_now(start, stop, (uint16_t)points)) {
      shell_printf("DTAPI/1 ERR NO_RESULT\r\n");
      return;
    }
  }
  if (!dtapi_sweep_matches(start, stop, points, chart == 3)) {
    shell_printf("DTAPI/1 ERR NO_RESULT\r\n");
    return;
  }
  if (chart == 3) {
    shell_printf("DTAPI/1 LOSS\r\nT,loss\r\n");
    for (int i = 0; i < sweep_points; i++)
      shell_printf("P,%d,%U,%D\r\n", i, (uint32_t)getFrequency(i), dtapi_fixed(dt_s21_db(i), 100));
    shell_printf("END\r\n");
    return;
  }
  dt_result_t result;
  dt_analyze(&result);
  shell_printf(chart < 0 ? "DTAPI/1 SCAN\r\n" : "DTAPI/1 CHART\r\nT,%s\r\n",
               charts[chart < 0 ? 0 : chart]);
  shell_printf("S,%u,%d,%d,%u,%U,%U\r\n",
               sweep_points, dt_cal_slot_for(start, stop), dtapi_cal_state(), result.flags,
               start, stop);
  shell_printf("A,%u,%u,%U,%U,%U,%D,%D\r\n", result.flags,
               dtapi_swr(result.swr), (uint32_t)result.f_dip,
               (uint32_t)result.bw_lo, (uint32_t)result.bw_hi,
               dtapi_fixed(result.r, 10), dtapi_fixed(result.x, 10));
  for (int i = 0; i < sweep_points; i++) {
    float gr, gi, r, x;
    dt_point(i, &gr, &gi, &r, &x);
    shell_printf("P,%d,%U,%u,%D,%D,%D,%D\r\n", i,
                 (uint32_t)getFrequency(i), dtapi_swr(dt_swr_point(i)),
                 dtapi_fixed(gr, 10000), dtapi_fixed(gi, 10000),
                 dtapi_fixed(r, 10), dtapi_fixed(x, 10));
  }
  shell_printf("END\r\n");
}

static void DTAPI_PARTB_CODE dtapi_filter(uint32_t start, uint32_t stop, uint32_t points) {
  int status = dtapi_s21_prepare(start, stop, points);
  if (status < 0) {
    shell_printf(status == -1 ? "DTAPI/1 ERR STATE\r\n" : "DTAPI/1 ERR NO_RESULT\r\n");
    return;
  }
  if (!dtapi_sweep_matches(start, stop, points, true)) {
    shell_printf("DTAPI/1 ERR NO_RESULT\r\n");
    return;
  }
  dt_filter_t result = {0};
  dt_filter_analyze(&result, -200.0f);
  if (result.type < DT_FILT_NOSIG || result.type > DT_FILT_NOTCH ||
      dtapi_fixed(result.peak_db, 100) == -2147483647L ||
      result.f_peak < start || result.f_peak > stop ||
      result.f_notch < start || result.f_notch > stop ||
      result.f_lo < start || result.f_hi > stop || result.f_hi < result.f_lo) {
    shell_printf("DTAPI/1 ERR NO_RESULT\r\n");
    return;
  }
  shell_printf("DTAPI/1 FILTER\r\nF,%u,%D,%U,%U,%U,%U\r\n", (unsigned)result.type,
               dtapi_fixed(result.peak_db, 100), (uint32_t)result.f_peak,
               (uint32_t)result.f_notch, (uint32_t)result.f_lo, (uint32_t)result.f_hi);
  for (int i = 0; i < sweep_points; i++)
    shell_printf("P,%d,%U,%D\r\n", i, (uint32_t)getFrequency(i), dtapi_fixed(dt_s21_db(i), 100));
  shell_printf("END\r\n");
}

static void DTAPI_PARTB_CODE dtapi_choke(void) {
  dt_api_choke_result_t result[12];
  int count = dt_api_choke(result);
  if (count < 0 || count > 12) { shell_printf("DTAPI/1 ERR STATE\r\n"); return; }
  if (count == 0) { shell_printf("DTAPI/1 ERR NO_RESULT\r\n"); return; }
  for (int i = 0; i < count; i++) {
    if (result[i].band >= DT_BANDS_ALL || result[i].valid > 1 ||
        !dtapi_csv_field_valid(dt_bands[result[i].band].name)) {
      shell_printf("DTAPI/1 ERR NO_RESULT\r\n");
      return;
    }
  }
  shell_printf("DTAPI/1 CHOKE\r\n");
  for (int i = 0; i < count; i++)
    shell_printf("P,%d,%s,%u,%D,%U\r\n", i, dt_bands[result[i].band].name,
                 (unsigned)result[i].valid, result[i].valid ? result[i].loss100 : 0,
                 result[i].valid ? result[i].impedance : 0U);
  shell_printf("END\r\n");
}

static bool DTAPI_PARTB_CODE dtapi_scan_parse(int argc, char *argv[], int first,
                                               uint32_t min_hz, dtapi_scan_args_t *scan) {
  dtapi_uint_status_t status = dtapi_parse_scan_args(argc, argv, first, min_hz, FREQUENCY_MAX, scan);
  if (status != DTAPI_UINT_OK) {
    shell_printf(status == DTAPI_UINT_INVALID ? "DTAPI/1 ERR ARG\r\n" : "DTAPI/1 ERR RANGE\r\n");
    return false;
  }
  return true;
}

static void DTAPI_PARTB_CODE dtapi_busy_begin(void) {
  dt_busy_begin(VNA_MODE(VNA_MODE_CONNECTION) ? "Serial" : "USB");
}

static void DTAPI_PARTB_CODE dtapi_saved_print(int index, bool curve) {
  dt_api_saved_result_t result;
  if (dt_api_saved_read(index, &result) != 0) {
    shell_printf("DTAPI/1 ERR NOT_FOUND\r\n");
    return;
  }
  shell_printf("DTAPI/1 RESULTS\r\nS,%d,%u,%u,%u,%U,%U,%U,%u\r\n", index,
               result.seq, result.band, result.swr100,
               (uint32_t)result.f_dip, (uint32_t)result.f0,
               (uint32_t)result.f1, result.curve_n);
  if (curve) {
    for (int i = 0; i < result.curve_n; i++) {
      uint16_t swr100;
      if (dt_api_saved_curve(index, i, &swr100) == 0)
        shell_printf("C,%d,%u\r\n", i, swr100);
    }
  }
  shell_printf("END\r\n");
}

bool DTAPI_PARTB_CODE dtapi_command_config(int argc, char *argv[]) {
  uint32_t value;
  if (argc == 1 && strcmp(argv[0], "config") == 0) {
    dtapi_config_print();
    return true;
  }
  if (argc == 4 && strcmp(argv[0], "config") == 0 && strcmp(argv[1], "set") == 0 &&
      dtapi_parse_uint32(argv[3], &value) == DTAPI_UINT_OK) {
    int field = -1;
    for (int i = 0; i < DT_API_CFG_COUNT; i++)
      if (strcmp(argv[2], dtapi_config_fields[i]) == 0) field = i;
    int32_t result = field < 0 ? -1 : dt_api_config((uint8_t)field, value, true);
    if (result < 0) shell_printf("DTAPI/1 ERR RANGE\r\n");
    else shell_printf("DTAPI/1 CONFIG\r\nC,%s,%D\r\nEND\r\n", dtapi_config_fields[field], result);
    return true;
  }
  return false;
}

bool DTAPI_PARTB_CODE dtapi_command_scan(int argc, char *argv[]) {
  dtapi_scan_args_t scan;
  if (argc > 0 && strcmp(argv[0], "chart") == 0) {
    if (argc < 2) { shell_printf("DTAPI/1 ERR ARG\r\n"); return true; }
    int kind = strcmp(argv[1], "swr") == 0 ? 0 : strcmp(argv[1], "smith") == 0 ? 1 :
               strcmp(argv[1], "rx") == 0 ? 2 : strcmp(argv[1], "loss") == 0 ? 3 : -1;
    if (kind < 0) { shell_printf("DTAPI/1 ERR ARG\r\n"); return true; }
    if (dtapi_scan_parse(argc, argv, 2, kind == 3 ? 50000U : FREQUENCY_MIN, &scan)) {
      dtapi_busy_begin(); dtapi_scan(scan.start, scan.stop, scan.points, kind); dt_busy_end();
    }
    return true;
  }
  if (argc > 0 && strcmp(argv[0], "filter") == 0) {
    if (dtapi_scan_parse(argc, argv, 1, 50000U, &scan)) {
      dtapi_busy_begin(); dtapi_filter(scan.start, scan.stop, scan.points); dt_busy_end();
    }
    return true;
  }
  if (argc == 1 && strcmp(argv[0], "choke") == 0) {
    dtapi_busy_begin(); dtapi_choke(); dt_busy_end();
    return true;
  }
  if (argc > 0 && strcmp(argv[0], "scan") == 0) {
    if (dtapi_scan_parse(argc, argv, 1, FREQUENCY_MIN, &scan)) {
      dtapi_busy_begin(); dtapi_scan(scan.start, scan.stop, scan.points, -1); dt_busy_end();
    }
    return true;
  }
  return false;
}

bool DTAPI_PARTB_CODE dtapi_command_cal(int argc, char *argv[]) {
  uint32_t range;
  if (argc < 2 || strcmp(argv[0], "cal") != 0) return false;
  if (argc == 2 && strcmp(argv[1], "status") == 0) {
    dtapi_cal_print();
    return true;
  }
  if (argc == 3 && strcmp(argv[1], "begin") == 0 &&
      dtapi_parse_uint32_range(argv[2], 0U, DT_API_CAL_RANGE_COUNT - 1U, &range) == DTAPI_UINT_OK) {
    if (dt_api_cal_begin((int)range) < 0) shell_printf("DTAPI/1 ERR RANGE\r\n");
    else dtapi_cal_print();
    return true;
  }
  if (argc == 2 && strcmp(argv[1], "abort") == 0) {
    dt_api_cal_abort();
    dtapi_cal_print();
    return true;
  }
  if (argc == 2) {
    int step = strcmp(argv[1], "open") == 0 ? 0 :
               strcmp(argv[1], "short") == 0 ? 1 :
               strcmp(argv[1], "load") == 0 ? 2 : -1;
    if (step >= 0) {
      dt_api_calibration_t state;
      dtapi_busy_begin();
      int status = dt_api_cal_collect(step, &state);
      if (status < 0) { shell_printf("DTAPI/1 ERR STATE\r\n"); dt_busy_end(); return true; }
      dtapi_cal_print();
      dt_busy_end();
      return true;
    }
  }
  return false;
}

bool DTAPI_PARTB_CODE dtapi_command_results(int argc, char *argv[]) {
  uint32_t sequence;
  if (argc == 2 && strcmp(argv[0], "results") == 0 && strcmp(argv[1], "list") == 0) {
    shell_printf("DTAPI/1 RESULTS\r\n");
    for (int i = 0; i < dt_api_saved_count(); i++) {
      dt_api_saved_result_t result;
      if (dt_api_saved_read(i, &result) == 0)
        shell_printf("S,%d,%u,%u,%u,%U,%U,%U,%u\r\n", i,
                     result.seq, result.band, result.swr100,
                     (uint32_t)result.f_dip, (uint32_t)result.f0,
                     (uint32_t)result.f1, result.curve_n);
    }
    shell_printf("END\r\n");
    return true;
  }
  if (argc == 2 && strcmp(argv[0], "results") == 0 && strcmp(argv[1], "save") == 0) {
    uint16_t seq;
    int index = dt_api_saved_add(&seq);
    if (index < 0) shell_printf("DTAPI/1 ERR NO_RESULT\r\n");
    else shell_printf("DTAPI/1 RESULTS\r\nSAVED,%d,%u\r\nEND\r\n", index, seq);
    return true;
  }
  if (argc == 3 && strcmp(argv[0], "results") == 0 && strcmp(argv[1], "get") == 0 &&
      dtapi_parse_uint32_range(argv[2], 1U, 65535U, &sequence) == DTAPI_UINT_OK) {
    int index = dt_api_saved_find((uint16_t)sequence);
    if (index < 0) shell_printf("DTAPI/1 ERR NOT_FOUND\r\n");
    else dtapi_saved_print(index, true);
    return true;
  }
  if (argc == 3 && strcmp(argv[0], "results") == 0 && strcmp(argv[1], "delete") == 0 &&
      dtapi_parse_uint32_range(argv[2], 1U, 65535U, &sequence) == DTAPI_UINT_OK) {
    if (dt_api_saved_delete((uint16_t)sequence) < 0) shell_printf("DTAPI/1 ERR NOT_FOUND\r\n");
    else shell_printf("DTAPI/1 RESULTS\r\nDELETED,%u\r\nEND\r\n", (unsigned)sequence);
    return true;
  }
  return false;
}

bool dtapi_command_status(int argc, char *argv[]) {
  if (dt_api_status_store(argc, argv) < 0) shell_printf("DTAPI/1 ERR ARG\r\n");
  return true;
}

bool dtapi_command_caps(int argc, char *argv[]) {
  (void)argv;
  if (argc != 1) return false;
  dtapi_caps();
  return true;
}

bool dtapi_command_tune(int argc, char *argv[]) {
  uint32_t frequency;
  if (argc != 2 || dtapi_parse_uint32_range(argv[1], FREQUENCY_MIN, FREQUENCY_MAX,
                                             &frequency) != DTAPI_UINT_OK) return false;
  int slot;
  float swr, r, x;
  dtapi_tune_measure(frequency, &slot, &swr, &r, &x);
  shell_printf("DTAPI/1 TUNE\r\nT,%U,%d,%d,%u,%D,%D\r\nEND\r\n",
               frequency, slot, dtapi_cal_state(), dtapi_swr(swr),
               dtapi_fixed(r, 10), dtapi_fixed(x, 10));
  return true;
}

bool dtapi_command_select(int argc, char *argv[]) {
  uint32_t band, region, mode;
  if (argc != 4 || dtapi_parse_uint32_range(argv[1], 0U, DT_BAND_COUNT - 1U, &band) != DTAPI_UINT_OK ||
      dtapi_parse_uint32_range(argv[2], DT_ITU_R1, DT_ITU_R3, &region) != DTAPI_UINT_OK ||
      dtapi_parse_uint32_range(argv[3], DT_MODE_BAND, DT_MODE_COUNT - 1U, &mode) != DTAPI_UINT_OK)
    return false;
  int slot = dt_api_select_band((int)band, (int)region, (int)mode);
  if (slot == -2) shell_printf("DTAPI/1 ERR RANGE\r\n");
  else shell_printf("DTAPI/1 SELECT\r\nS,%d,%d,%d,%U,%d\r\nEND\r\n",
                    dt_band, dt_itu, dt_mode, (uint32_t)dt_target_freq, slot);
  return true;
}

bool dtapi_command_cable(int argc, char *argv[]) {
  (void)argv;
  if (argc != 1) return false;
  dt_cable_t result;
  freq_t frequencies[DT_API_CABLE_POINTS];
  float losses[DT_API_CABLE_POINTS];
  dtapi_busy_begin();
  int count = dt_api_cable_measure(&result, frequencies, losses);
  if (count < 0) { shell_printf("DTAPI/1 ERR INTERNAL\r\n"); dt_busy_end(); return true; }
  shell_printf("DTAPI/1 CABLE\r\nC,%u,%D,%U,%U,%D,%D\r\n", result.flags,
               dtapi_fixed(result.delay, 1000000000000UL),
               (uint32_t)result.f_lo, (uint32_t)result.f_hi,
               dtapi_fixed(result.loss_lo, 100), dtapi_fixed(result.loss_hi, 100));
  for (int i = 0; i < count; i++)
    shell_printf("L,%U,%D\r\n", (uint32_t)frequencies[i],
                 losses[i] < 0 ? (int32_t)-2147483647 : dtapi_fixed(losses[i], 100));
  shell_printf("END\r\n");
  dt_busy_end();
  return true;
}

bool dtapi_command_coax(int argc, char *argv[]) {
  if (argc != 2) return false;
  dt_cable_t result = {0};
  if (strcmp(argv[1], "open") == 0) {
    dtapi_busy_begin();
    int status = dt_api_coax_open(&result);
    shell_printf("DTAPI/1 COAX\r\nX,%d,%u,%D,%U,%U,%D,%D\r\nEND\r\n", status,
                 result.flags, dtapi_fixed(result.delay, 1000000000000UL),
                 (uint32_t)result.f_lo, (uint32_t)result.f_hi,
                 dtapi_fixed(result.loss_lo, 100), dtapi_fixed(result.loss_hi, 100));
    dt_busy_end();
    return true;
  }
  if (strcmp(argv[1], "short") == 0) {
    dtapi_busy_begin();
    float z0 = dt_api_coax_short(&result);
    if (z0 < 0) { shell_printf("DTAPI/1 ERR STATE\r\n"); dt_busy_end(); return true; }
    shell_printf("DTAPI/1 COAX\r\nX,%D,%u,%D,%U,%U\r\nEND\r\n",
                 dtapi_fixed(z0, 100), result.flags,
                 dtapi_fixed(result.delay, 1000000000000UL),
                 (uint32_t)result.f_lo, (uint32_t)result.f_hi);
    dt_busy_end();
    return true;
  }
  return false;
}