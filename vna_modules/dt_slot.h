// The H keeps only the range index resident. Other boards index flash directly.
#pragma once
#ifdef DT_H_SD
typedef struct {
  freq_t _cal_frequency0, _cal_frequency1;
  uint16_t _cal_status;
  uint8_t _reserved;
} dt_slot_info_t;
const dt_slot_info_t *dt_slot_info(unsigned id);
int dt_sd_results(void *data, unsigned bytes, bool write);
#else
typedef properties_t dt_slot_info_t;
#define dt_slot_info get_properties
#endif
