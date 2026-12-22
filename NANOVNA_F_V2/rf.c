/*
 * DipStick for NanoVNA-F V2: signal source, receiver switching and sampling.
 * Written from scratch for this board. GPL v3 or later, like DipStick.
 *
 * How the board measures (worked out on a Rev.D unit):
 *   Below 135 MHz an Si5351 makes both signals: CLK1 = test signal, CLK0 = test signal + the IF
 *   (150 kHz; Rev.C 12 kHz, see IF_HZ).
 *   From 135 MHz up two HMC830-type synthesizers do the same job (24 MHz reference). Rev.C: ADF4351 type.
 *   One receiver; switches pick what it listens to. Its IF output goes to ADC1 channel 6 (PA6),
 *   sampled at 1.5 MHz, so one cycle is exactly 10 samples. (Rev.C: 642.857 kHz, 7 cycles in 30 samples, see RF_ADC_HZ.)
 *
 *   Si5351 I2C        SCL PB8, SDA PB9
 *   Synth 1 (signal)  SEN PE2, SCK PE4, SDI PE3
 *   Synth 2 (LO)      SEN PE6, SCK PE5, SDI PE3
 *   Source select     PA7 = 1, PB1 = 0: Si5351;  PA7 = 0, PB1 = 1: synthesizers
 *   Receiver gain     PC1, PC2 (0 = lowest)
 *   Receiver input    PA5 = 1, PB0 = 0: reflection bridge;  PA5 = 0, PB0 = 1: port 2
 *   Bridge mode       PC3 = 0, PC4 = 1: reference;  0, 0: test port;  1, 0: internal standard
 *   PA8               high while measuring (the original firmware does the same)
 */
#include <math.h>
#ifdef DT_FV2_REVC
/* Rev.C's receiver is built for a low IF: its stock firmware (v0.6.0) runs it at 12 kHz (6 kHz below 17 kHz).
   At 150 kHz it reads weak signals too weak (#214): a 10 dB attenuator read 12 dB, a 99.8 ohm resistor
   78 ohm. 12 kHz as stock: with MOD = 2000 (stock's R1 = 0x08003E81) the synthesizers tune in exact
   12 kHz steps, so both bands keep it. */
#define IF_HZ    12000u
#else
#define IF_HZ    150000u
#endif
#ifdef RF_CONSTANTS_ONLY                            /* the PC test (tools/test_fv2_revc_sampling.c): only the sampling maths */
#include "rf.h"
#else
#include "hw.h"
#include "rf.h"

#define RCC_AHBENR  REG(0x40021014)
#define RCC_APB2ENR REG(0x40021018)
#define ADC1_SR    REG(0x40012400)
#define ADC1_CR1   REG(0x40012404)
#define ADC1_CR2   REG(0x40012408)
#define ADC1_SMPR2 REG(0x40012410)
#define ADC1_SQR1  REG(0x4001242C)
#define ADC1_SQR3  REG(0x40012434)
#define ADC1_DR_ADDR 0x4001244C
#define DMA_CCR1   REG(0x40020008)
#define DMA_CNDTR1 REG(0x4002000C)
#define DMA_CPAR1  REG(0x40020010)
#define DMA_CMAR1  REG(0x40020014)

#define XTAL     24000000u
#define LF_LIMIT RF_LF_LIMIT     /* below this the Si5351 is the source */

/* ---------------- Si5351 over bit-banged I2C ---------------- */
#define SCL_H() PIN_HI(GPIOB, 8)
#define SCL_L() PIN_LO(GPIOB, 8)
#define SDA_H() PIN_HI(GPIOB, 9)
#define SDA_L() PIN_LO(GPIOB, 9)
#define I2C_T 120                 /* about 2.5 us a half clock: a 200 kHz bus */
static void i2c_start(void) { SDA_H(); SCL_H(); spin(I2C_T); SDA_L(); spin(I2C_T); SCL_L(); spin(I2C_T); }
static void i2c_stop(void)  { SDA_L(); spin(I2C_T); SCL_H(); spin(I2C_T); SDA_H(); spin(I2C_T); }
static int i2c_tx(uint8_t b) {
  for (int i = 0; i < 8; i++, b <<= 1) {
    PIN_SET(GPIOB, 9, b & 0x80);
    spin(I2C_T); SCL_H(); spin(I2C_T); SCL_L();
  }
  SDA_H(); spin(I2C_T); SCL_H(); spin(I2C_T);
  int ack = !((G_IDR(GPIOB) >> 9) & 1);
  SCL_L(); spin(I2C_T);
  return ack;
}
static int si_wn(uint8_t reg, const uint8_t *d, int n) {
  i2c_start();
  int ok = i2c_tx(0xC0) && i2c_tx(reg);
  for (int i = 0; ok && i < n; i++) ok = i2c_tx(d[i]);
  i2c_stop();
  return ok;
}
static int si_w(uint8_t reg, uint8_t v) { return si_wn(reg, &v, 1); }

static void reduce(uint32_t *num, uint32_t *den) {
  uint32_t n = *num, d = *den, p0 = 0, q0 = 1, p1 = 1, q1 = 0;
  if (!n) { *den = 1; return; }
  for (;;) {
    uint32_t a = d / n;
    if (q1 + (uint64_t)a * q0 > 0xFFFFFu) { *num = p0; *den = q0; return; }
    d -= a * n; p1 += a * p0; q1 += a * q0;
    if (!d) { *num = p1; *den = q1; return; }
    a = n / d;
    if (q0 + (uint64_t)a * q1 > 0xFFFFFu) { *num = p1; *den = q1; return; }
    n -= a * d; p0 += a * p1; q0 += a * q1;
    if (!n) { *num = p0; *den = q0; return; }
  }
}
/* the three numbers the chip wants for the ratio a + b/c */
static void si_params(uint8_t *r, uint32_t a, uint32_t b, uint32_t c, uint8_t rdiv) {
  uint32_t p1, p2, p3;
  if (b == 0) { p1 = 128 * a - 512; p2 = 0; p3 = 1; }
  else { uint32_t f = 128 * b / c; p1 = 128 * a + f - 512; p2 = 128 * b - c * f; p3 = c; }
  r[0] = (uint8_t)(p3 >> 8); r[1] = (uint8_t)p3;
  r[2] = (uint8_t)(rdiv | ((p1 >> 16) & 3)); r[3] = (uint8_t)(p1 >> 8); r[4] = (uint8_t)p1;
  r[5] = (uint8_t)(((p3 >> 16) & 0xF) << 4 | ((p2 >> 16) & 0xF)); r[6] = (uint8_t)(p2 >> 8); r[7] = (uint8_t)p2;
}
static void si_pll(int pllb, uint32_t a, uint32_t b, uint32_t c) {
  uint8_t r[8]; si_params(r, a, b, c, 0);
  si_wn(pllb ? 34 : 26, r, 8);
}
static uint8_t si_ctrl[3];
static void si_ms(int ch, int pllb, uint32_t a, uint32_t b, uint32_t c, uint8_t rdiv) {
  uint8_t r[8]; si_params(r, a, b, c, rdiv);
  si_wn((uint8_t)(42 + 8 * ch), r, 8);
  uint8_t ctrl = (uint8_t)(0x0C | (pllb ? 0x20 : 0) | ((b == 0 && !(a & 1)) ? 0x40 : 0)); /* 2 mA drive */
  if (si_ctrl[ch] != ctrl) { si_w((uint8_t)(16 + ch), ctrl); si_ctrl[ch] = ctrl; }
}
/* output = pllfreq / (a + b/c), PLL left alone */
static void si_out_fixedpll(int ch, int pllb, uint32_t pllfreq, uint32_t freq, uint8_t rdiv) {
  uint32_t a = pllfreq / freq, num = pllfreq - a * freq, den = freq;
  reduce(&num, &den);
  if (num == den) { num = 0; a++; }
  si_ms(ch, pllb, a, num, den, rdiv);
}
/* output = freq with a whole-number divider `div`; the PLL does the fine tuning */
static void si_out_tunedpll(int ch, int pllb, uint32_t freq, uint32_t div) {
  uint32_t total = freq * div, a = total / XTAL, num = total - a * XTAL, den = XTAL;
  reduce(&num, &den);
  if (num == den) { num = 0; a++; }
  si_pll(pllb, a, num, den);
  si_ms(ch, pllb, div, 0, 1, 0);
}

static int8_t si_band = -1;      /* -1: not programmed yet */
static int8_t si_outputs = -1;   /* 1: outputs on */
static void si_off(void) {
  if (si_outputs == 0) return;
  si_w(3, 0xFF); si_w(16, 0x80);
  si_ctrl[0] = si_ctrl[1] = si_ctrl[2] = 0;
  si_outputs = 0;
}
static int si_init(void) {
  int ok = si_w(3, 0xFF);
  static const uint8_t pd[3] = {0x80, 0x80, 0x80};
  si_wn(16, pd, 3);
  si_ctrl[0] = si_ctrl[1] = si_ctrl[2] = 0;
  si_w(183, 0xC0);                 /* crystal load */
  si_pll(0, 32, 0, 1);             /* both PLLs at 24 MHz x 32 = 768 MHz */
  si_pll(1, 32, 0, 1);
  si_w(177, 0xA0);
  si_ms(2, 1, 104, 0, 1, 0);       /* third output kept as the board had it */
  si_w(3, 0x00);
  si_outputs = 1;                  /* band stays unknown: the first tuning restarts the PLLs */
  return ok;
}
static void si_set(uint32_t freq) {
  uint32_t ofreq = freq + IF_HZ;
  uint8_t rdiv = 0; uint32_t mul = 1;
  if (freq <= 500000u) { rdiv = 0x60; mul = 64; }          /* extra divide by 64 */
  else if (freq <= 4000000u) { rdiv = 0x30; mul = 8; }     /* extra divide by 8 */
  int band = freq <= 95000000u ? 0 : freq <= 100000000u ? 1 : 2;
  int changed = band != si_band || si_outputs != 1;
  if (changed) si_off();
  if (band == 0) {
    if (si_band != 0) si_pll(0, 32, 0, 1);
    si_out_fixedpll(0, 0, XTAL * 32, ofreq * mul, rdiv);
    si_out_fixedpll(1, 0, XTAL * 32, freq * mul, rdiv);
  } else {
    uint32_t div = band == 1 ? 8 : 6;
    si_out_tunedpll(0, 0, ofreq, div);
    si_out_tunedpll(1, 1, freq, div);
    si_out_fixedpll(2, 1, freq * div, 8000000u, 0);
  }
  if (changed) {
    si_w(177, 0xAC);               /* restart both PLLs */
    si_w(3, 0x00);
    si_outputs = 1;
    delay_ms(8);
  }
  si_band = (int8_t)band;
}

#ifdef DT_FV2_REVC
/* ---------------- Rev.C: the two synthesizers have the ADF4351 register set ----------------
   Same pins: SEN is the chip's latch (LE). Six 32-bit registers, the low 3 bits are the address. */
#define SYN_MOD  2000u                              /* ADF4351 modulus, as stock */
#define SYN_STEP 12000u                             /* tuning step of the VCO: 24 MHz / SYN_MOD */
static void syn_write(int n, uint32_t val) {
  int le = n ? 6 : 2, sck = n ? 5 : 4, sdi = 3;
  enum { T = 20 };                                  /* about 0.5 us a half clock */
  PIN_LO(GPIOE, le); PIN_LO(GPIOE, sck); spin(T);
  for (int i = 0; i < 32; i++, val <<= 1) {
    PIN_SET(GPIOE, sdi, val & 0x80000000u); spin(T); PIN_HI(GPIOE, sck); spin(T); PIN_LO(GPIOE, sck);
  }
  spin(T); PIN_HI(GPIOE, le); spin(T); PIN_LO(GPIOE, le);
}
static void syn_init(void) {
  delay_ms(100);
  static const uint32_t init[] = {0x00400005, 0x00A55024, 0x00000033, 0x04005E42, 0x08000000 | (SYN_MOD << 3) | 1, 0x00008000};
  for (int k = 0; k < 12; k++)                      /* R5 down to R0, twice over */
    for (int n = 0; n < 2; n++) syn_write(n, init[k % 6]);
}
static void syn_off(void) {
  static const uint32_t off[] = {0, 4};             /* outputs off */
  for (int k = 0; k < 4; k++) syn_write(k & 1, off[k >> 1]);
}
static void syn_set(uint32_t f) {
  uint32_t d = 0;                                   /* output divider 2^d: the VCO runs at 2.2 .. 4.4 GHz */
  while (d < 6 && f + IF_HZ < (2200000000u >> d)) d++;
  uint32_t r4 = 0x00855034u | (d << 20) | (f >= 1200000000u ? 8 : 0);   /* more output level higher up */
  uint32_t k = (uint32_t)((((uint64_t)f << d) + SYN_STEP / 2) / SYN_STEP);
  for (int n = 0; n < 2; n++, k += (IF_HZ / SYN_STEP) << d) {           /* signal, then signal + the IF */
    syn_write(n, r4);
    syn_write(n, (k / SYN_MOD) << 15 | (k % SYN_MOD) << 3);
  }
}
#else
/* ---------------- the two synthesizers (HMC830 register set) ---------------- */
static void hmc_write(int n, uint8_t reg, uint32_t val) {
  int sen = n ? 6 : 2, sck = n ? 5 : 4, sdi = 3;
  enum { T = 20 };                                  /* about 0.5 us a half clock */
  PIN_LO(GPIOE, sen); spin(T); PIN_HI(GPIOE, sen); spin(T); PIN_LO(GPIOE, sck); spin(T);
  uint8_t a = reg & 0x1F;                           /* leading 0 = write, then 6 address bits */
  for (int i = 0; i < 7; i++, a <<= 1) {
    PIN_LO(GPIOE, sck); PIN_SET(GPIOE, sdi, a & 0x40); spin(T); PIN_HI(GPIOE, sck); spin(T);
  }
  for (int i = 0; i < 24; i++, val <<= 1) {
    PIN_LO(GPIOE, sck); PIN_SET(GPIOE, sdi, val & 0x800000u); spin(T); PIN_HI(GPIOE, sck); spin(T);
  }
  PIN_LO(GPIOE, sdi); PIN_LO(GPIOE, sck); spin(T); PIN_HI(GPIOE, sck); spin(T); PIN_LO(GPIOE, sck); spin(T);
  PIN_LO(GPIOE, sen); spin(T);
}
static void hmc_setup(int n) {
  static const struct { uint8_t reg; uint32_t val; } init[] = {
    {0x01, 0x000001}, {0x02, 0x000001},              /* enable by pin; reference divider 1 */
    {0x05, 0x00E090}, {0x05, 0x000898}, {0x05, 0x000000},   /* VCO output stage */
    {0x06, 0x000F4A}, {0x07, 0x000CCD}, {0x08, 0xC1BEFF}, {0x09, 0x00376E},
    {0x0A, 0x002046}, {0x0B, 0x07C061}, {0x0F, 0x000081},
  };
  for (unsigned i = 0; i < sizeof init / sizeof init[0]; i++) hmc_write(n, init[i].reg, init[i].val);
}
static int8_t hmc_on[2] = {-1, -1};
static void hmc_enable(int n, int on) {
  if (hmc_on[n] == on) return;
  hmc_write(n, 0x05, on ? 0xF88 : 0x008);            /* VCO on / off */
  hmc_on[n] = (int8_t)on;
}
static void hmc_set(int n, uint32_t f) {
  if (f > 3001000000u) f = 3001000000u;
  if (f < 25000000u) f = 25000000u;
  /* the VCO runs at 1.5 .. 3 GHz; pick the output divider that puts it there */
  uint32_t k = 3000000000u / f, div, top;
  if (k < 2) { div = 1; top = 1; }
  else if (k < 3) { div = 2; top = 1; }
  else if (k > 62) { div = 62; top = 0; }
  else { div = k & ~1u; top = div < 3; }
  uint32_t vco = f * div;
  uint32_t nint = vco / XTAL;
  uint32_t nfrac = (uint32_t)(((uint64_t)(vco % XTAL) << 24) / XTAL);
  hmc_setup(n);
  hmc_write(n, 0x05, 0x10 | (top ? 0x8000u : 0) | (div << 7) | (3u << 13));   /* divider, full output level */
  hmc_write(n, 0x05, 0);
  hmc_write(n, 0x03, nint);
  hmc_write(n, 0x04, nfrac);
}
static void hmc_init(void) {
  delay_ms(100);
  PIN_LO(GPIOE, 2); PIN_LO(GPIOE, 6); PIN_LO(GPIOE, 4); PIN_LO(GPIOE, 5);
  delay_ms(5);
  PIN_HI(GPIOE, 2); PIN_HI(GPIOE, 6); PIN_HI(GPIOE, 4); PIN_HI(GPIOE, 5);
  udelay(5);
  hmc_setup(0); hmc_on[0] = 1;
  delay_ms(100);
  hmc_setup(1); hmc_on[1] = 1;
}
#endif

/* ---------------- switches ---------------- */
enum { SW_REF, SW_DUT, SW_AUX };
static void sw_bridge(int s) {
  PIN_SET(GPIOC, 3, s == SW_AUX);
  PIN_SET(GPIOC, 4, s == SW_REF);
  PIN_LO(GPIOB, 0);
  PIN_HI(GPIOA, 5);
}
/* The receiver on PORT 2 (Rev.D, from how the stock firmware drives it): the bridge in its
   test-port setting, so the signal still leaves by PORT 1, and the receiver's input moved over.
   sw_bridge() puts the input back. */
static void sw_port2(void) {
  PIN_LO(GPIOC, 3);
  PIN_LO(GPIOC, 4);
  PIN_LO(GPIOA, 5);
  PIN_HI(GPIOB, 0);
}
static void sw_source(uint32_t f) {
  if (f < LF_LIMIT) { PIN_HI(GPIOA, 7); PIN_LO(GPIOB, 1); }
  else              { PIN_LO(GPIOA, 7); PIN_HI(GPIOB, 1); }
#ifdef DT_FV2_REVC                                  /* lowest gain everywhere: at 15 kHz any more clipped the THRU */
  PIN_LO(GPIOC, 1); PIN_LO(GPIOC, 2); (void)f;
#else
  PIN_LO(GPIOC, 1); PIN_LO(GPIOC, 2);                /* lowest receiver gain */
#endif
}

#endif /* !RF_CONSTANTS_ONLY */

/* ---------------- sampling ---------------- */
#ifdef DT_FV2_REVC
#define CYCLE  375u              /* one table: 7 cycles of 12 kHz at 642.857 kHz. No IF harmonic below the 374th */
                                 /* folds onto the IF (at 4 samples a cycle the 3rd did, misreading mismatches) */
#define NBUF   1125u             /* multiple of CYCLE, so a buffer position also tells the phase */
#define SETTLE 330u              /* samples to skip after moving a switch (0.5 ms: a 12 kHz stage settles slower) */
#else
#define CYCLE  10u
#define NBUF   3000u
#define SETTLE 150u
#endif
static volatile uint16_t adc_buf[NBUF];
static uint32_t rd;
static int adc_dead;
#ifdef DT_FV2_REVC
static const int16_t tab_cos[CYCLE] = {
  32767, 32542, 31870, 30759, 29227, 27292, 24983, 22330, 19371, 16145, 12698, 9076, 5329, 1509, -2331,
  -6140, -9864, -13453, -16857, -20029, -22926, -25508, -27739, -29590, -31034, -32051, -32628, -32757, -32435, -31668,
  -30466, -28845, -26828, -24442, -21721, -18701, -15424, -11935, -8282, -4515, -686, 3152, 6947, 10646, 14199,
  17557, 20674, 23507, 26017, 28169, 29934, 31288, 32212, 32693, 32726, 32308, 31447, 30153, 28445, 26347,
  23886, 21097, 18019, 14692, 11164, 7482, 3698, -137, -3971, -7749, -11422, -14937, -18247, -21307, -24073,
  -26509, -28581, -30260, -31523, -32353, -32738, -32674, -32161, -31205, -29821, -28028, -25849, -23315, -20461, -17325,
  -13952, -10386, -6678, -2879, 961, 4787, 8547, 12190, 15665, 18925, 21925, 24624, 26985, 28974, 30566,
  31738, 32473, 32762, 32602, 31993, 30944, 29471, 27592, 25335, 22729, 19811, 16621, 13202, 9602, 5870,
  2057, -1783, -5600, -9339, -12950, -16383, -19592, -22530, -25160, -27443, -29350, -30853, -31932, -32573, -32766,
  -32509, -31805, -30664, -29102, -27139, -24804, -22129, -19149, -15906, -12444, -8812, -5058, -1235, 2605, 6409,
  10126, 13703, 17091, 20245, 23121, 25679, 27885, 29707, 31121, 32107, 32652, 32749, 32395, 31597, 30364,
  28714, 26669, 24259, 21514, 18475, 15181, 11679, 8016, 4243, 412, -3425, -7215, -10905, -14446, -17789,
  -20886, -23697, -26183, -28308, -30045, -31368, -32261, -32711, -32711, -32261, -31368, -30045, -28308, -26183, -23697,
  -20886, -17789, -14446, -10905, -7215, -3425, 412, 4243, 8016, 11679, 15181, 18475, 21514, 24259, 26669,
  28714, 30364, 31597, 32395, 32749, 32652, 32107, 31121, 29707, 27885, 25679, 23121, 20245, 17091, 13703,
  10126, 6409, 2605, -1235, -5058, -8812, -12444, -15906, -19149, -22129, -24804, -27139, -29102, -30664, -31805,
  -32509, -32766, -32573, -31932, -30853, -29350, -27443, -25160, -22530, -19592, -16384, -12950, -9339, -5600, -1783,
  2057, 5870, 9602, 13202, 16621, 19811, 22729, 25335, 27592, 29471, 30944, 31993, 32602, 32762, 32473,
  31738, 30566, 28974, 26985, 24624, 21925, 18925, 15665, 12190, 8547, 4787, 961, -2879, -6678, -10386,
  -13952, -17325, -20461, -23315, -25849, -28028, -29821, -31205, -32161, -32674, -32738, -32353, -31523, -30260, -28581,
  -26509, -24073, -21307, -18247, -14937, -11422, -7749, -3971, -137, 3698, 7482, 11164, 14692, 18019, 21097,
  23886, 26347, 28445, 30153, 31447, 32308, 32726, 32693, 32212, 31288, 29934, 28169, 26017, 23507, 20674,
  17557, 14199, 10646, 6947, 3152, -686, -4515, -8282, -11935, -15424, -18701, -21721, -24442, -26828, -28845,
  -30466, -31668, -32435, -32757, -32628, -32051, -31034, -29590, -27739, -25508, -22926, -20029, -16857, -13453, -9864,
  -6140, -2331, 1509, 5329, 9076, 12698, 16145, 19371, 22330, 24983, 27292, 29227, 30759, 31870, 32542,
};
static const int16_t tab_sin[CYCLE] = {
  0, 3834, 7616, 11293, 14815, 18133, 21202, 23980, 26428, 28513, 30207, 31485, 32331, 32732, 32684,
  32187, 31247, 29878, 28099, 25933, 23411, 20568, 17441, 14076, 10516, 6813, 3015, -823, -4651, -8414,
  -12062, -15545, -18813, -21823, -24533, -26907, -28910, -30516, -31703, -32454, -32760, -32615, -32022, -30989, -29531,
  -27666, -25421, -22828, -19920, -16739, -13328, -9733, -6005, -2194, 1646, 5465, 9208, 12824, 16264, 19481,
  22431, 25072, 27368, 29289, 30807, 31901, 32558, 32767, 32526, 31837, 30712, 29164, 27216, 24894, 22230,
  19260, 16026, 12571, 8944, 5194, 1372, -2468, -6275, -9995, -13578, -16974, -20137, -23024, -25594, -27812,
  -29648, -31077, -32079, -32640, -32753, -32415, -31633, -30415, -28780, -26749, -24351, -21618, -18588, -15302, -11807,
  -8149, -4379, -549, 3289, 7081, 10776, 14323, 17673, 20781, 23602, 26100, 28239, 29990, 31329, 32237,
  32702, 32718, 32285, 31408, 30099, 28377, 26265, 23792, 20992, 17904, 14569, 11035, 7349, 3562, -275,
  -4107, -7883, -11550, -15059, -18361, -21411, -24166, -26590, -28648, -30312, -31560, -32374, -32744, -32663, -32134,
  -31163, -29764, -27956, -25764, -23218, -20353, -17208, -13827, -10256, -6544, -2742, 1098, 4922, 8679, 12317,
  15786, 19037, 22027, 24715, 27062, 29038, 30615, 31771, 32491, 32764, 32587, 31963, 30899, 29411, 27518,
  25247, 22630, 19701, 16502, 13076, 9471, 5735, 1920, -1920, -5735, -9471, -13076, -16502, -19701, -22630,
  -25247, -27518, -29411, -30899, -31963, -32587, -32764, -32491, -31771, -30615, -29038, -27062, -24715, -22027, -19037,
  -15786, -12317, -8679, -4922, -1098, 2742, 6544, 10256, 13827, 17208, 20353, 23218, 25764, 27956, 29764,
  31163, 32134, 32663, 32744, 32374, 31560, 30312, 28648, 26590, 24166, 21411, 18361, 15059, 11550, 7883,
  4107, 275, -3562, -7349, -11035, -14569, -17904, -20992, -23792, -26265, -28377, -30099, -31408, -32285, -32718,
  -32702, -32237, -31329, -29990, -28239, -26100, -23602, -20781, -17673, -14323, -10776, -7081, -3289, 549, 4379,
  8149, 11807, 15302, 18588, 21618, 24351, 26749, 28780, 30415, 31633, 32415, 32753, 32640, 32079, 31077,
  29648, 27812, 25594, 23024, 20137, 16974, 13578, 9995, 6275, 2468, -1372, -5194, -8944, -12571, -16026,
  -19260, -22230, -24894, -27216, -29164, -30712, -31837, -32526, -32767, -32558, -31901, -30807, -29289, -27368, -25072,
  -22431, -19481, -16264, -12824, -9208, -5465, -1646, 2194, 6005, 9733, 13328, 16739, 19920, 22828, 25421,
  27666, 29531, 30989, 32022, 32615, 32760, 32454, 31703, 30516, 28910, 26907, 24533, 21823, 18813, 15545,
  12062, 8414, 4651, 823, -3015, -6813, -10516, -14076, -17441, -20568, -23411, -25933, -28099, -29878, -31247,
  -32187, -32684, -32732, -32331, -31485, -30207, -28513, -26428, -23980, -21202, -18133, -14815, -11293, -7616, -3834,
};
#else
static const int16_t tab_cos[CYCLE] = {32767, 26509, 10126, -10126, -26509, -32767, -26509, -10126, 10126, 26509};
static const int16_t tab_sin[CYCLE] = {0, 19260, 31163, 31163, 19260, 0, -19260, -31163, -31163, -19260};
#endif

#ifdef RF_CONSTANTS_ONLY
static uint32_t adc_avail(void);                     /* the test supplies the samples */
#else
static uint32_t adc_wr(void) { uint32_t n = DMA_CNDTR1; return (n && n <= NBUF) ? NBUF - n : 0; }
static uint32_t adc_avail(void) {
  uint32_t spins = 0;
  for (;;) {
    uint32_t w = adc_wr(), av = w >= rd ? w - rd : w + NBUF - rd;
    if (av) return av;
    if (++spins > 400000u) { adc_dead = 1; return 0; }
  }
}
#endif
static void adc_skip(uint32_t n) {
  while (n && !adc_dead) {
    uint32_t av = adc_avail();
    if (av > n) av = n;
    rd += av; if (rd >= NBUF) rd -= NBUF;
    n -= av;
  }
}
static void adc_acc(uint32_t n, cf_t *z, int *lo, int *hi) {
  int64_t si = 0, sq = 0;
  int mn = 4095, mx = 0;
  uint32_t ph = rd % CYCLE;
  while (n && !adc_dead) {
    uint32_t av = adc_avail();
    if (av > n) av = n;
    n -= av;
    while (av--) {
      int32_t s = adc_buf[rd];
      si += s * tab_cos[ph];
      sq += s * tab_sin[ph];
      if (s < mn) mn = s;
      if (s > mx) mx = s;
      if (++rd == NBUF) rd = 0;
      if (++ph == CYCLE) ph = 0;
    }
  }
  z->re = (float)si; z->im = -(float)sq;
  if (lo) *lo = mn;
  if (hi) *hi = mx;
}

#ifndef RF_CONSTANTS_ONLY
static int adc_start(void) {
  RCC_AHBENR |= 1;                                   /* DMA1 */
  RCC_APB2ENR |= 1u << 9;                            /* ADC1 */
  pin_mode(GPIOA, 6, PM_ANALOG);
  DMA_CCR1 = 0;
  DMA_CPAR1 = ADC1_DR_ADDR;
  DMA_CMAR1 = (uint32_t)adc_buf;
  DMA_CNDTR1 = NBUF;
  DMA_CCR1 = 0x15A1;                                 /* 16-bit, memory increment, circular, on */
  ADC1_CR1 = 0;
  ADC1_CR2 = 1; delay_ms(2);
  ADC1_CR2 |= 1u << 3;
  for (int i = 0; i < 200000 && (ADC1_CR2 & (1u << 3)); i++) {}
  ADC1_CR2 |= 1u << 2;
  for (int i = 0; i < 200000 && (ADC1_CR2 & (1u << 2)); i++) {}
#ifdef DT_FV2_REVC
  ADC1_SMPR2 = 0;                                    /* shortest sample time, 14 clocks a sample: 9 MHz / 14 = 642.857 kHz */
#else
  ADC1_SMPR2 = 0;                                    /* shortest sample time: 14 clocks per sample */
#endif
  ADC1_SQR1 = 0; ADC1_SQR3 = 6;
  ADC1_CR2 = 1u | (1u << 1) | (1u << 8) | (7u << 17) | (1u << 20);   /* on, continuous, DMA, software start */
  ADC1_CR2 |= 1u << 22;
  delay_ms(3);
  uint32_t a = adc_wr(); delay_ms(1);
  return adc_wr() != a || DMA_CNDTR1 != NBUF;
}

/* ---------------- public ---------------- */
int rf_init(void) {
  /* switch and control pins, all low to start with */
  static const struct { uint32_t port; uint8_t pin, mode; } out[] = {
    {GPIOA, 5, PM_OUT50}, {GPIOA, 7, PM_OUT50}, {GPIOA, 8, PM_OUT50},
    {GPIOB, 0, PM_OUT50}, {GPIOB, 1, PM_OUT50},
    {GPIOC, 1, PM_OUT50}, {GPIOC, 2, PM_OUT50}, {GPIOC, 3, PM_OUT50}, {GPIOC, 4, PM_OUT50},
    {GPIOE, 2, PM_OUT2}, {GPIOE, 3, PM_OUT2}, {GPIOE, 4, PM_OUT2}, {GPIOE, 5, PM_OUT2}, {GPIOE, 6, PM_OUT2},
  };
  for (unsigned i = 0; i < sizeof out / sizeof out[0]; i++) { PIN_LO(out[i].port, out[i].pin); pin_mode(out[i].port, out[i].pin, out[i].mode); }
  /* four more lines the original firmware drives; held at the levels it leaves them at */
  PIN_HI(GPIOB, 7);  pin_mode(GPIOB, 7, PM_OUT2);
  PIN_LO(GPIOC, 5);  pin_mode(GPIOC, 5, PM_OUT2);
  PIN_LO(GPIOC, 12); pin_mode(GPIOC, 12, PM_OUT2);
  PIN_HI(GPIOC, 10); pin_mode(GPIOC, 10, PM_OUT50);
  /* I2C lines idle high, open drain */
  SCL_H(); SDA_H(); pin_mode(GPIOB, 8, PM_OD50); pin_mode(GPIOB, 9, PM_OD50);
  delay_ms(20);
  int flags = 0;
  if (si_init()) flags |= RF_SI5351_FOUND;
#ifdef DT_FV2_REVC
  syn_init();
#else
  hmc_init();
#endif
  if (adc_start()) flags |= RF_ADC_RUNNING;
  PIN_HI(GPIOA, 8);                                  /* on for as long as we are measuring */
  return flags;
}

void rf_set_freq(uint32_t f) {
  static int8_t mode = -1;                           /* 0 = Si5351, 1 = synthesizers */
  static uint32_t last;
  if (f == last && mode >= 0) return;                /* already there (one-frequency modes) */
  last = f;
  int m = f >= LF_LIMIT;
#ifdef DT_FV2_REVC
  if (!m) {
    if (mode != 0) syn_off();
    si_set(f);
  } else {
    si_off();
    syn_set(f);
  }
#else
  if (!m) {
    hmc_enable(0, 0); hmc_enable(1, 0);
    si_set(f);
  } else {
    si_off();
    hmc_enable(0, 1); hmc_enable(1, 1);
    hmc_set(0, f);
    hmc_set(1, f + IF_HZ);
  }
#endif
  sw_source(f);
  /* settling: the Si5351 follows at once, the synthesizers re-tune their VCO (the original firmware waits 5 ms) */
  delay_ms(m != mode ? 30 : m ? 6 : 3);
  mode = (int8_t)m;
}

void rf_measure(rf_meas_t *m, uint32_t n) {
  adc_dead = 0;
  sw_bridge(SW_AUX); rd = adc_wr();
  adc_skip(SETTLE); adc_acc(n, &m->aux, 0, 0);
  sw_bridge(SW_REF);
  adc_skip(SETTLE); adc_acc(n, &m->ref, &m->lo, &m->hi);
  sw_bridge(SW_DUT);
  adc_skip(SETTLE); adc_acc(n, &m->dut, 0, 0);
  m->ok = !adc_dead;
}

/* Reflection only, for sweeps: reference then test port, back to back */
int rf_measure_s11(cf_t *g, uint32_t n) {
  cf_t ref, dut;
  adc_dead = 0;
  sw_bridge(SW_REF); rd = adc_wr();
  adc_skip(SETTLE); adc_acc(n, &ref, 0, 0);
  sw_bridge(SW_DUT);
  adc_skip(SETTLE); adc_acc(n, &dut, 0, 0);
  float d = ref.re * ref.re + ref.im * ref.im;
  if (adc_dead || d <= 0) { g->re = g->im = 0; return 0; }
  g->re = (dut.re * ref.re + dut.im * ref.im) / d;
  g->im = (dut.im * ref.re - dut.re * ref.im) / d;
  return 1;
}

/* Reflection and transmission, for the PORT 2 screens: reference, test port, then PORT 2.
   Both are divided by the same reference reading. The receiver is left on the bridge. */
int rf_measure_s11_s21(cf_t *g, cf_t *t, uint32_t n) {
  cf_t ref, dut, thr;
  adc_dead = 0;
  sw_bridge(SW_REF); rd = adc_wr();
  adc_skip(SETTLE); adc_acc(n, &ref, 0, 0);
  sw_bridge(SW_DUT);
  adc_skip(SETTLE); adc_acc(n, &dut, 0, 0);
  sw_port2();
  adc_skip(SETTLE); adc_acc(n, &thr, 0, 0);
  sw_bridge(SW_DUT);
  float d = ref.re * ref.re + ref.im * ref.im;
  if (adc_dead || d <= 0) { g->re = g->im = t->re = t->im = 0; return 0; }
  g->re = (dut.re * ref.re + dut.im * ref.im) / d;
  g->im = (dut.im * ref.re - dut.re * ref.im) / d;
  t->re = (thr.re * ref.re + thr.im * ref.im) / d;
  t->im = (thr.im * ref.re - thr.re * ref.im) / d;
  return 1;
}

float rf_level_db(const cf_t *z, uint32_t n) {
  float mag = sqrtf(z->re * z->re + z->im * z->im);
  float pk = 2.0f * mag / ((float)n * 32767.0f);     /* peak, in converter counts */
  if (pk < 0.01f) pk = 0.01f;
  return 20.0f * log10f(pk / 2048.0f);
}
#endif /* !RF_CONSTANTS_ONLY */
