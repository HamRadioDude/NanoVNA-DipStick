/*
 * Hardware check for the NanoVNA-F V2 (Rev.C and Rev.D boards, and the Rev.C3 with the Rev.C file).
 *
 * It shows what is inside a unit (processor, memory, clock, clock chip, screen, drive chip) and how
 * its receiver reads with nothing, a SHORT and a LOAD on PORT 1, with no calibration applied, so two
 * units can be compared side by side from a photo of the screen. Asked for in issues #187 and #240:
 * one Rev.C unit cannot calibrate while another that looks the same can.
 *
 * It writes nothing to flash. Settings and calibrations stay where they are, and DipStick goes back
 * on the same way this file went on. Written for DipStick, GPL v3 or later, like DipStick.
 */
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "hw.h"
#include "rf.h"

#define HWC_VERSION "1"
#ifdef DT_FV2_REVC
#define HWC_FILE "Rev.C file"
#else
#define HWC_FILE "Rev.D file"
#endif

#define SCB_CPUID    REG(0xE000ED00)
#define SCB_ICSR     REG(0xE000ED04)
#define SCB_VTOR     REG(0xE000ED08)
#define SCB_CFSR     REG(0xE000ED28)
#define SYST_CSR     REG(0xE000E010)
#define NVIC_ICER(n) REG(0xE000E180 + 4 * (n))
#define NVIC_ICPR(n) REG(0xE000E280 + 4 * (n))
#define DBG_IDCODE   REG(0xE0042000)    /* which chip and revision, as the maker numbers them */
#define MEM_INFO     REG(0x1FFFF7E0)    /* flash size in KB in the low half; some makers put RAM above it */

int rf_si_read(uint8_t reg);            /* rf.c, this build only: one Si5351 register, -1 if no answer */
uint32_t spi_flash_jedec(void);         /* hw.c, this build only: the drive chip's maker and type */

/* ---- drawing ---- */
#define X0 14
static int y_at;
static void put_line(const dt_font_t *f, uint16_t c, const char *s) {
  text(X0, y_at, f, c, C_BG, 0, s);
  y_at += (f == &dt_font_body) ? 24 : 34;
}
static char *cat(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }

/* ---- what is inside ---- */
static void show_inside(int xtal, int rf) {
  char b[80], *p;

  p = cat(b, "Processor:  CPU ");  p = fmt_hex(p, SCB_CPUID, 8);
  p = cat(p, "   chip ");          p = fmt_hex(p, DBG_IDCODE, 8);
  put_line(&dt_font_body, C_TEXT, b);

  uint32_t mi = MEM_INFO;
  p = cat(b, "Memory:  flash ");   p = fmt_int(p, (int32_t)(mi & 0xFFFF));
  p = cat(p, " KB   (raw ");       p = fmt_hex(p, mi, 8); p = cat(p, ")");
  put_line(&dt_font_body, C_TEXT, b);

  p = cat(b, "Clock:  ");          p = fmt_int(p, (int32_t)(cpu_hz / 1000000u));
  p = cat(p, xtal ? " MHz, crystal running" : " MHz, crystal NOT running");
  put_line(&dt_font_body, xtal ? C_TEXT : C_BAD, b);

  rf_set_freq(14200000u);               /* the clock chip's PLLs running, so their lock means something */
  delay_ms(20);
  int st = rf_si_read(0);
  if (st < 0) {
    put_line(&dt_font_body, C_BAD, "Clock chip:  does not answer");
  } else {
    p = cat(b, "Clock chip:  status ");  p = fmt_hex(p, (uint32_t)st, 2);
    if (!(st & 0x60)) p = cat(p, "  (both PLLs locked)");
    else p = cat(p, (st & 0x20) ? ((st & 0x40) ? "  (A NOT locked, B NOT locked)" : "  (A NOT locked, B locked)")
                                : "  (A locked, B NOT locked)");
    put_line(&dt_font_body, (st & 0x60) ? C_BAD : C_TEXT, b);
    /* The Si5351 and its copies (the MS5351M on some boards) answer alike; their revision bits and
       how the crystal load register reads back may tell them apart. */
    int r183 = rf_si_read(183);
    p = cat(b, "Clock chip:  revision ");  p = fmt_int(p, st & 3);
    p = cat(p, "   crystal load reg ");    p = fmt_hex(p, (uint32_t)(r183 < 0 ? 0 : r183), 2);
    put_line(&dt_font_body, C_MUTED, b);
  }

  put_line(&dt_font_body, (rf & RF_ADC_RUNNING) ? C_TEXT : C_BAD,
           (rf & RF_ADC_RUNNING) ? "Receiver sampling:  running" : "Receiver sampling:  did NOT start");

  p = cat(b, "Screen:  LCD ");
  for (int i = 0; i < 3; i++) p = fmt_hex(p, lcd_id[i], 2);
  put_line(&dt_font_body, C_TEXT, b);
  uint32_t j = spi_flash_jedec();
  p = cat(b, "Drive chip:  ");
  p = fmt_hex(p, j >> 16, 2); p = cat(p, " "); p = fmt_hex(p, (j >> 8) & 0xFF, 2); p = cat(p, " "); p = fmt_hex(p, j & 0xFF, 2);
  put_line(&dt_font_body, C_TEXT, b);

  p = cat(b, "Battery pin:  ");    p = fmt_int(p, bat_pin_mv()); p = cat(p, " mV");
  put_line(&dt_font_body, C_TEXT, b);
}

/* ---- the touch panel, live while waiting for a key ---- */
static int touch_y;
static int touch_last_x = -1, touch_last_y = -1;
static void touch_line(void) {
  int x = 0, y = 0;
  if (!touch_raw(&x, &y)) x = y = 0;
  if (x == touch_last_x && y == touch_last_y) return;
  touch_last_x = x; touch_last_y = y;
  char b[48], *p = cat(b, "Touch:  ");
  if (x) { p = cat(p, "x "); p = fmt_int(p, x); p = cat(p, "   y "); p = fmt_int(p, y); }
  else p = cat(p, "touch the screen to test it");
  fill(0, touch_y, LCD_W, 26, C_BG);
  text(X0, touch_y, &dt_font_body, C_MUTED, C_BG, 0, b);
}
static void wait_key(void) {
  while (buttons()) { touch_line(); delay_ms(20); }
  while (!buttons()) { touch_line(); delay_ms(20); }
  while (buttons()) delay_ms(20);
}

/* ---- the receiver, before any calibration ---- */
typedef struct { uint32_t hz; const char *mhz; } hwc_freq_t;
static const hwc_freq_t freqs[] = {
  {3600000u, "3.6"}, {7100000u, "7.1"}, {14200000u, "14.2"}, {28500000u, "28.5"},
  {145000000u, "145"}, {435000000u, "435"}, {1296000000u, "1296"},
};
#define NF ((int)(sizeof freqs / sizeof freqs[0]))
static cf_t g_open[NF], g_short[NF], g_load[NF];
static float ref_db[NF], spread[NF];
static uint8_t got[NF];

static cf_t cdiv(cf_t a, cf_t b) {
  float d = b.re * b.re + b.im * b.im;
  cf_t r = {0, 0};
  if (d > 0) { r.re = (a.re * b.re + a.im * b.im) / d; r.im = (a.im * b.re - a.re * b.im) / d; }
  return r;
}
static float cabs_(cf_t a) { return sqrtf(a.re * a.re + a.im * a.im); }

/* Reads every frequency: the raw reflection (test port over reference), averaged over n readings.
   With spread set, also how much the readings scatter about their average. */
#define NREAD 8
static void measure_all(cf_t *out, int with_spread, int first) {
  for (int i = 0; i < NF; i++) {
    rf_set_freq(freqs[i].hz);
    cf_t g[NREAD], sum = {0, 0};
    int n = 0;
    for (int k = 0; k < NREAD; k++) {
      rf_meas_t m;
      rf_measure(&m, RF_NSAMP_CAL);
      wdt_feed();
      if (!m.ok) continue;
      if (first && n == 0) ref_db[i] = rf_level_db(&m.ref, RF_NSAMP_CAL);
      g[n] = cdiv(m.dut, m.ref);
      sum.re += g[n].re; sum.im += g[n].im;
      n++;
    }
    if (first) got[i] = n > 0;
    else if (!n) got[i] = 0;
    if (!n) { out[i].re = out[i].im = 0; continue; }
    out[i].re = sum.re / (float)n; out[i].im = sum.im / (float)n;
    if (with_spread) {
      float v = 0;
      for (int k = 0; k < n; k++) {
        float dr = g[k].re - out[i].re, di = g[k].im - out[i].im;
        v += dr * dr + di * di;
      }
      spread[i] = sqrtf(v / (float)n);
    }
  }
}

/* Columns, each value's right edge */
static const int col_x[8] = {52, 116, 170, 226, 276, 334, 400, 466};
static const char *const col_head[8] = {"MHz", "ref dB", "open", "short", "load", "apart", "load at", "scatter"};
static void cell(int c, int y, uint16_t fg, const char *s) { text(col_x[c], y, &dt_font_body, fg, C_BG, 2, s); }
static void fix2(char *b, float v) { fmt_fix(b, (int32_t)lrintf(v * 100.0f), 2); }
static void pct(char *b, float v) { char *p = fmt_int(b, (int32_t)lrintf(v)); cat(p, "%"); }

static void show_table(int y) {
  for (int c = 0; c < 8; c++) cell(c, y, C_ACCENT, col_head[c]);
  y += 26;
  for (int i = 0; i < NF; i++, y += 24) {
    char b[16];
    cell(0, y, C_TEXT, freqs[i].mhz);
    if (!got[i]) { text(col_x[1], y, &dt_font_body, C_BAD, C_BG, 0, "  no samples"); continue; }
    fmt_int(b, (int32_t)lrintf(ref_db[i]));        cell(1, y, C_TEXT, b);
    fix2(b, cabs_(g_open[i]));                       cell(2, y, C_TEXT, b);
    fix2(b, cabs_(g_short[i]));                      cell(3, y, C_TEXT, b);
    fix2(b, cabs_(g_load[i]));                       cell(4, y, C_TEXT, b);
    cf_t d = {g_open[i].re - g_short[i].re, g_open[i].im - g_short[i].im};
    float apart = cabs_(d);
    fix2(b, apart);                                  cell(5, y, apart < 0.05f ? C_BAD : C_TEXT, b);
    if (apart > 1e-6f) {
      cf_t mid = {(g_open[i].re + g_short[i].re) * 0.5f, (g_open[i].im + g_short[i].im) * 0.5f};
      cf_t e = {g_load[i].re - mid.re, g_load[i].im - mid.im};
      float at = 200.0f * cabs_(e) / apart;          /* 0% = the LOAD half way between OPEN and SHORT */
      float sc = 100.0f * spread[i] / apart;
      if (at > 999.0f) at = 999.0f;
      if (sc > 999.0f) sc = 999.0f;
      pct(b, at);                                    cell(6, y, C_TEXT, b);
      pct(b, sc);                                    cell(7, y, C_TEXT, b);
    }
  }
}

static void run_test(int y0) {
  static const char *const step[3] = {
    "1 of 3:  nothing on PORT 1.  Press any key.",
    "2 of 3:  the SHORT on PORT 1.  Press any key.",
    "3 of 3:  the 50 ohm LOAD on PORT 1.  Press any key.",
  };
  for (int s = 0; s < 3; s++) {
    fill(0, y0 - 4, LCD_W, LCD_H - y0 + 4, C_BG);
    text(X0, y0, &dt_font_big, C_ACCENT, C_BG, 0, "Receiver, no calibration");
    text(X0, y0 + 40, &dt_font_body, C_TEXT, C_BG, 0, step[s]);
    touch_y = y0 + 80; touch_last_x = touch_last_y = -1;
    wait_key();
    fill(0, y0 + 40, LCD_W, 26, C_BG);
    text(X0, y0 + 40, &dt_font_body, C_MUTED, C_BG, 0, "Reading...");
    measure_all(s == 0 ? g_open : s == 1 ? g_short : g_load, s == 2, s == 0);
  }
  fill(0, y0 - 4, LCD_W, LCD_H - y0 + 4, C_BG);
  text(X0, y0, &dt_font_big, C_ACCENT, C_BG, 0, "Receiver, no calibration");
  show_table(y0 + 40);
  int y = y0 + 40 + 26 + 24 * NF + 12;
  text(X0, y, &dt_font_body, C_MUTED, C_BG, 0, "open, short, load: size of each raw reading.");
  text(X0, y + 24, &dt_font_body, C_MUTED, C_BG, 0, "apart: OPEN to SHORT.   load at: 0% = half way.");
  text(X0, y + 48, &dt_font_body, C_MUTED, C_BG, 0, "scatter: of 8 readings with the LOAD on.");
  text(X0, y + 84, &dt_font_body, C_TEXT, C_BG, 0, "Please post a photo of this screen.");
  text(X0, y + 108, &dt_font_body, C_TEXT, C_BG, 0, "Any key: run the test again.");
  text(X0, y + 132, &dt_font_body, C_MUTED, C_BG, 0, "To go back: install DipStick or stock as usual.");
  touch_y = y + 168; touch_last_x = touch_last_y = -1;
  wait_key();
}

/* A fault: say so, the way DipStick does, and stop */
__attribute__((noreturn)) static void crashed(uint32_t pc) {
  fill(0, 0, LCD_W, LCD_H, C_BG);
  char b[48], *p = cat(b, "at ");
  p = fmt_hex(p, pc, 8); p = cat(p, "  cause "); fmt_hex(p, SCB_CFSR, 8);
  text(LCD_W / 2, 320, &dt_font_big, C_BAD, C_BG, 1, "The check crashed");
  text(LCD_W / 2, 370, &dt_font_body, C_TEXT, C_BG, 1, b);
  for (;;) delay_ms(100);
}
__attribute__((noreturn)) void fault_show(const uint32_t *frame) {
  crashed(((uint32_t)frame >= 0x20000000u && (uint32_t)frame <= 0x2000FFE0u) ? frame[6] : 0);
}
__attribute__((noreturn)) void fault_show_pc(uint32_t pc, int valid) { crashed(valid ? pc : 0); }

int main(void) {
  __asm volatile ("cpsid i");
  for (int n = 0; n < 3; n++) { NVIC_ICER(n) = 0xFFFFFFFF; NVIC_ICPR(n) = 0xFFFFFFFF; }
  SYST_CSR = 0;
  SCB_ICSR = (1u << 25) | (1u << 27);       /* nothing left pending from the bootloader */
  SCB_VTOR = 0x08010000;
  __asm volatile ("dsb\n isb");
  int xtal = hw_clock_init();
  hw_gpio_init();
  lcd_init();
  time_init();
  bat_init();
  touch_init();
  fill(0, 0, LCD_W, LCD_H, C_BG);
  y_at = 16;
  put_line(&dt_font_big, C_ACCENT, "F V2 hardware check " HWC_VERSION);
  put_line(&dt_font_body, C_MUTED, HWC_FILE ".  It writes nothing to the unit.");
  y_at += 6;
  int rf = rf_init();
  show_inside(xtal, rf);
  int y0 = y_at + 18;
  for (;;) run_test(y0);
}
