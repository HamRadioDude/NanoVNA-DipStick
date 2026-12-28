/*
 * DipStick for NanoVNA-F V2: signal source, receiver switching and sampling.
 * Written from scratch for this board. GPL v3 or later, like DipStick.
 */
#pragma once
#include <stdint.h>

typedef struct { float re, im; } cf_t;
typedef struct {
  cf_t ref, dut, aux;      /* receiver reading on the reference path, the test port, the internal standard */
  int lo, hi;              /* smallest and largest raw sample seen on the reference reading */
  int ok;                  /* 0 if the sampler did not deliver data */
} rf_meas_t;

/* The receiver's sampling: ADC rate, and samples a reading (about 0.6 ms a sweep point, 2 ms a calibration point) */
#ifdef DT_FV2_REVC
#define RF_ADC_HZ      642857u      /* 72 MHz core, ADC 9 MHz, 14 clocks a sample: 7 cycles of 15 kHz in 300 samples */
#define RF_NSAMP_SWEEP 600u
#define RF_NSAMP_CAL   1200u
#else
#define RF_ADC_HZ      1500000u     /* 168 MHz core, ADC 21 MHz, 14 clocks a sample: 10 samples a cycle */
#define RF_NSAMP_SWEEP 900u
#define RF_NSAMP_CAL   3000u
#endif

#define RF_SI5351_FOUND 1
#define RF_ADC_RUNNING  2
#define RF_CODEC_MISSING 4               /* DeepVNA: the codec did not answer on I2C */
#ifdef DT_FV2_REVC
#define RF_LF_LIMIT 138000000u            /* Rev.C: keep Si5351 through 137.5 MHz (avoids ADF4351 d=5 >4.32 GHz VCO) */
#else
#define RF_LF_LIMIT 135000000u            /* below this the Si5351 is the source */
#endif
int  rf_init(void);                       /* returns RF_* flags */
void rf_set_freq(uint32_t hz);            /* 50 kHz .. 3 GHz; waits for the source to settle */
void rf_measure(rf_meas_t *m, uint32_t nsamp);   /* nsamp: whole IF cycles (RF_ADC_HZ / 1000 = 1 ms) */
int  rf_measure_s11(cf_t *g, uint32_t nsamp);    /* raw reflection (test port / reference); 0 if no data */
int  rf_measure_s11_s21(cf_t *g, cf_t *t, uint32_t nsamp);   /* ...and PORT 2 over the same reference (rf.c, Rev.D) */
int  rf_measure_s21(cf_t *t, uint32_t nsamp);    /* DeepVNA: raw transmission, PORT 2 over the reference; 0 if no data */
float rf_level_db(const cf_t *z, uint32_t nsamp);   /* signal level, dB below full scale */
#ifdef DT_FV3
int  rf_v3_lmx(void);                     /* 1: LMX2572-type synthesizers, 0: MAX2870-type (known after rf_init) */
#endif
