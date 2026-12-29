/*
 * DipStick for the LiteVNA 64: the board, through AetherVNA's hardware layer.
 *
 * aether/ holds AetherVNA's files unchanged (github.com/aethersdr/AetherVNA):
 * start-up, clocks, watchdog and boot guard (main.c), USB console (usb.c),
 * synthesizers and coherent sampling (vna.c), the panel and touch controller
 * (lcd.c). Its main loop calls store_boot() once and ui_background() on every
 * turn: both are supplied here, so DipStick runs in the place of AetherVNA's
 * own screens.
 *
 * The flash routines follow AetherVNA's store.c (written from the AT32F403A
 * reference manual: unlock keys, sector erase, halfword programming); the
 * touch reading and the backlight follow its ui.c.
 *
 * GPL v3 or later, like DipStick and AetherVNA.
 */
#include "aether/hw.h"
#include "aether/vna.h"
#include "aether/lcd.h"
#include "aether/ui.h"
#include "board.h"

/* ---------- AetherVNA's main loop ---------- */
void store_boot(void) {}
void ui_background(void) { dipstick_poll(); }

/* ---------- time ---------- */
uint32_t lv_ms(void) { service(); return ms_ticks; }
void lv_sleep_ms(uint32_t ms)
{
    uint32_t t0 = lv_ms();
    while (lv_ms() - t0 < ms) ;
}
int lv_usb_busy(void) { return usb_enumerating(); }

/* ---------- start ---------- */
#define MADCTL_UPRIGHT 0x48            /* MX + BGR: AetherVNA's landscape (0x28) turned a quarter turn */
#define MADCTL_TURNED  0x88            /* MY + BGR: the same, half a turn round */

int lv_init(void)
{
    int r = 0;
    if (!clock_on_tcxo() && !clock_use_tcxo()) r |= LV_NO_CLOCK;
    madctl = MADCTL_UPRIGHT;
    lcd_init();
    pin_input(P_JOG_PUSH, 1);              /* the push: PB12, low when pressed (found with a probe build on HW 64-0.3.3) */
    lcd_fill(0, 0, LV_W, LV_H, 0x0000);
    lv_backlight(100);
    vna_adc_init();
    uint8_t v;
    if (!ms_read(0, &v, 1)) r |= LV_NO_SYNTH;
    return r;
}

/* ---------- measuring ---------- */
void lv_sweep_begin(void) { vna_adc_init(); }
void lv_set_averaging(int n) { sweep_cfg.avg = (uint8_t)n; }

/* The sign of the imaginary part. AetherVNA tunes its local oscillator one IF above the stimulus,
 * for both signal sources (aether/vna.c: "exactly IF_HZ above"), so the phase of what it samples
 * is the negative of the signal's, and measure_point() hands back the complex conjugate of the
 * reflection. Magnitude and SWR do not show it; reactance does: a capacitor read as an inductor
 * and Cable Check found no length (found and measured by zentrog on a 64-0.3.1, pull request 150
 * of HamRadioDude/NanoVNA-DipStick). OPEN, SHORT and LOAD are all real, so calibrating cannot
 * correct it. It is put right here, where the port takes each reading, and aether/ stays as
 * AetherVNA wrote it. A calibration saved before this change no longer fits: dipstick.c
 * (LV_CAL_MAGIC) does not load one. */
int lv_measure_s11(uint64_t hz, float *re, float *im)
{
    *re = *im = 0;
    if (!clock_on_tcxo()) return -1;
    /* The antenna screens are one-port: the S21 IF segment is not captured, a third of the time
     * saved. The PORT 2 screens and the THRU step use lv_measure_s11_s21() below, which captures it. */
    capture_s11_only = 1;
    if (measure_point(0, hz) < 0) return -1;
    float a = pts[0].s11.re, b = -pts[0].s11.im;
    if (a != a || b != b || a > 1e6f || a < -1e6f || b > 1e6f || b < -1e6f) return -1;   /* no reference signal */
    *re = a; *im = b;
    return pts[0].flags;
}
#ifdef LV_CHECK_ONLY
/* The signal check file: the same raw reading lv_measure_s11() takes, at a chosen output level and
 * with or without the PORT 2 segment, handed back with the reference level it was divided by, its
 * flags, and the low-band clock chip's status register read while that chip is running. */
int lv_check_point(uint64_t hz, int level, int full, lv_check_t *o)
{
    o->ref = o->re = o->im = 0; o->flags = 0; o->status = -1;
    if (!clock_on_tcxo()) return -1;
    vna_set_txpower(level);
    capture_s11_only = full ? 0 : 1;
    int r = measure_point(0, hz);
    uint8_t v;
    if (hz < sweep_cfg.split && ms_read(0, &v, 1)) o->status = v;
    o->ref = pts[0].ref; o->re = pts[0].s11.re; o->im = -pts[0].s11.im; o->flags = pts[0].flags;
    return r;
}
#endif
/* The same reading with PORT 2: what arrives there, as a ratio to the reference, for the PORT 2
 * screens and the THRU step. Its phase is mirrored like S11's (the note above), and is turned
 * back the same way. Returns -1 when either reading is not a number. */
int lv_measure_s11_s21(uint64_t hz, float *re, float *im, float *tre, float *tim)
{
    *re = *im = *tre = *tim = 0;
    if (!clock_on_tcxo()) return -1;
    capture_s11_only = 0;
    int r = measure_point(0, hz);
    capture_s11_only = 1;
    if (r < 0) return -1;
    float a = pts[0].s11.re, b = -pts[0].s11.im, c = pts[0].s21.re, d = -pts[0].s21.im;
    if (a != a || b != b || a > 1e6f || a < -1e6f || b > 1e6f || b < -1e6f) return -1;   /* no reference signal */
    if (c != c || d != d || c > 1e6f || c < -1e6f || d > 1e6f || d < -1e6f) return -1;
    *re = a; *im = b; *tre = c; *tim = d;
    return pts[0].flags;
}

/* ---------- screen ---------- */
void lv_lcd_rotation(int alt)
{
    uint8_t m = alt ? MADCTL_TURNED : MADCTL_UPRIGHT;
    if (m == madctl) return;
    madctl = m;
    if (lcd_ready) lcd_cmd(0x36, &madctl, 1);
}
void lv_blit_swapped(int x, int y, int w, int h, uint16_t *px)
{
    for (int i = 0; i < w * h; i++) px[i] = (uint16_t)((px[i] >> 8) | (px[i] << 8));
    lcd_blit(x, y, w, h, px);
    service();
}
void lv_fill(int x, int y, int w, int h, uint16_t c) { lcd_fill(x, y, w, h, c); }
void lv_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale) { text(x, y, s, fg, bg, scale); }
int  lv_text_width(const char *s, int scale) { return text_w(s, scale); }
void lv_capture(int on) { lcd_capture(on); }

/* PA5 is also DAC channel 2: full on as a plain output, below that an analog level. */
void lv_backlight(int percent)
{
    if (percent >= 100) { REG(0x40007400u) &= ~(1u << 16); pin_out(P_BACKLIGHT, 1); return; }
    if (percent < 10) percent = 10;
    REG(0x4002101Cu) |= 1u << 29;                    /* DAC clock */
    pin_cfg(P_BACKLIGHT, 0x0);                       /* analog */
    REG(0x40007400u) |= 1u << 16;                    /* channel 2 on */
    uint32_t mv = 600 + (2000 - 600) * (uint32_t)percent / 100;
    REG(0x40007414u) = mv * 4095 / 3300;
}

/* ---------- jog, touch, battery ---------- */
int lv_keys(void)
{
    return (jog_left() ? LV_KEY_LEFT : 0) | (!pin_read(P_JOG_RIGHT) ? LV_KEY_RIGHT : 0) | (!pin_read(P_JOG_PUSH) ? LV_KEY_PUSH : 0);
}
int lv_touch_raw(int *a, int *b)
{
    uint32_t sx = 0, sy = 0; uint16_t lo = 4095, hi = 0;
    if (pin_read(P_TOUCH_IRQ)) return 0;             /* pen up */
    if (tsc_read(0xB0) < 40) return 0;               /* Z1: not pressed firmly */
    for (int k = 0; k < 4; k++) {
        uint16_t p = tsc_read(0xD0), q = tsc_read(0x90);
        sx += p; sy += q; if (p < lo) lo = p; if (p > hi) hi = p;
    }
    if (hi - lo > 80) return 0;                      /* still settling */
    *a = (int)(sx / 4); *b = (int)(sy / 4);
    return 1;
}
int lv_vbat_mv(void) { return (int)(vbat_volts() * 1000.0f); }

/* ---------- flash ---------- */
#define FL_UNLOCK REG(0x40022004)
#define FL_STS    REG(0x4002200C)
#define FL_CTRL   REG(0x40022010)
#define FL_ADDR   REG(0x40022014)

static int fl_wait(void)
{
    for (uint32_t t = 0; FL_STS & 1; t++) if (t > 50000000u) return -1;     /* OBF */
    uint32_t s = FL_STS;
    FL_STS = 0x34;                                   /* clear PRGMERR, EPPERR, ODF */
    return (s & 0x14) ? -1 : 0;
}
static void fl_unlock(void) { if (FL_CTRL & 0x80) { FL_UNLOCK = 0x45670123u; FL_UNLOCK = 0xCDEF89ABu; } }
static void fl_lock(void) { FL_CTRL |= 0x80; }
static int fl_inside(uint32_t addr, uint32_t len)
{
    return addr >= LV_FLASH_BASE && addr <= LV_FLASH_END && len <= LV_FLASH_END - addr;   /* nothing else, ever */
}

int lv_flash_erase(uint32_t addr, uint32_t len)
{
    if (!fl_inside(addr, len) || (addr & (LV_FLASH_SECTOR - 1))) return 0;
    fl_unlock();
    int e = 0;
    for (uint32_t a = addr; a < addr + len && !e; a += LV_FLASH_SECTOR) {
        if (fl_wait()) { e = -1; break; }
        FL_CTRL |= 2; FL_ADDR = a; FL_CTRL |= 0x40;  /* SECERS, ERSTR */
        e = fl_wait();
        FL_CTRL &= ~2u;
        for (uint32_t k = 0; k < LV_FLASH_SECTOR && !e; k += 4) if (*(volatile uint32_t *)(a + k) != 0xFFFFFFFFu) e = -2;
        service();
    }
    fl_lock();
    return e == 0;
}
int lv_flash_write(uint32_t addr, const void *data, uint32_t len)
{
    const uint8_t *b = data;
    if (!fl_inside(addr, len + (len & 1)) || (addr & 1)) return 0;
    fl_unlock();
    int e = 0;
    for (uint32_t i = 0; i < len && !e; i += 2) {
        uint16_t v = (uint16_t)(b[i] | (i + 1 < len ? b[i + 1] : 0xFF) << 8);
        if (fl_wait()) { e = -1; break; }
        FL_CTRL |= 1;
        *(volatile uint16_t *)(addr + i) = v;
        if (fl_wait()) e = -1;
        FL_CTRL &= ~1u;
        if (*(volatile uint16_t *)(addr + i) != v) e = -2;
        if (!(i & 1023)) service();
    }
    fl_lock();
    return e == 0;
}

void lv_bootloader(void) { enter_bootloader(); }
