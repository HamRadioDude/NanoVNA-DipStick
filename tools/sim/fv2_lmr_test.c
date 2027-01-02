// F V2 Rev.D: the real sweep, storage and UI code with a RAM flash bank and synthetic RF.
// GPL v3 or later, like DipStick.
#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>
#include "../../NANOVNA_F_V2/dipstick.c"

static int fail_after = -1;
static uint8_t *bank;
static void check_addr(uint32_t a, uint32_t n) {
  assert(a >= FLASH2_BASE && n && n <= FLASH2_SIZE && a <= FLASH2_BASE + FLASH2_SIZE - n);
}
int flash2_erase(uint32_t a, uint32_t n) {
  check_addr(a, n);
  assert(!(a % FLASH2_SECTOR) && !(n % FLASH2_SECTOR));
  if (fail_after == 0) { memset((void *)(uintptr_t)a, 255, n / 2); return 0; }
  if (fail_after > 0) fail_after--;
  memset((void *)(uintptr_t)a, 255, n);
  return 1;
}
int flash2_write(uint32_t a, const void *data, uint32_t n) {
  check_addr(a, n);
  assert(!(a & 1) && !(n & 1));
  uint8_t *dst = (void *)(uintptr_t)a;
  for (unsigned i = 0; i < n; i++) {
    if (!fail_after && i == n / 2) return 0;
    assert(dst[i] == 255);
    dst[i] = ((const uint8_t *)data)[i];
  }
  if (fail_after > 0) fail_after--;
  return 1;
}

static void test_store(void) {
  lmr_load();
  assert(lmr_book.selected == -1);
  lmr_band_t b = {470000000, 490000000, 480000000, "SITE 1"};
  assert(lmr_range(50000, 3000000000u) && !lmr_range(49999, 60000));
  assert(!lmr_range(50000, 59999) && !lmr_range(50000, 3000000001u));
  assert(!lmr_range(b.hi, b.lo) && !lmr_store(LMR_BANDS, &b, true));
  assert(lmr_store(0, &b, true) && !lmr_store(1, &b, false));
  b.target = b.hi + 1;
  assert(!lmr_store(0, &b, true));
  b.target = b.hi;
  for (int n = 0; n < 4; n++) {
    fail_after = n;
    assert(!lmr_store(0, &b, true));
    lmr_load();
    assert(lmr_book.band[0].target == 480000000);
  }
  fail_after = -1;
  assert(lmr_store(0, &b, true));
  lmr_load();
  assert(lmr_book.selected == 0 && lmr_book.band[0].target == b.hi);
  lmr_header_t *h = (void *)(uintptr_t)(LMR_BASE + FLASH2_SECTOR);
  h->version++;
  lmr_load();
  assert(lmr_locked && !lmr_store(0, &b, false));
  h->version--; h->crc ^= 1;
  lmr_load();
  assert(lmr_book.band[0].target == 480000000);
  for (int i = 0; i < LMR_BANDS; i++) {
    snprintf(b.name, sizeof b.name, "SITE%u", i);
    assert(lmr_store(i, &b, true));
  }
  for (int i = 0; i < LMR_BANDS; i++) assert(lmr_store(i, NULL, false));
  lmr_load();
  assert(lmr_book.selected == -1 && !lmr_book.band[0].name[0]);
  for (unsigned i = 0; i < LMR_BASE - FLASH2_BASE; i++) assert(bank[i] == 255);
  puts("Catalog boundaries, CRC, version, interrupted writes and capacity passed");
}

static cf_t s11, s21;
static bool rf_ok = true;
static uint16_t lcd[LCD_H][LCD_W];
static uint32_t hz;
uint32_t now_ms(void) { static uint32_t ms; return ++ms; }
int bat_pin_mv(void) { return 1800; }
int buttons(void) { return 0; }
int touch_raw(int *x, int *y) { return 0; }
void lcd_set_orient(int f) {}
void lcd_brightness(int p) {}
void wdt_feed(void) {}
void delay_ms(uint32_t ms) {}
void rf_set_freq(uint32_t f) { assert(f >= FREQUENCY_MIN && f <= FREQUENCY_MAX); hz = f; }
int rf_measure_s11(cf_t *g, uint32_t n) { *g = s11; return rf_ok; }
int rf_measure_s11_s21(cf_t *g, cf_t *t, uint32_t n) { *g = s11; *t = s21; return rf_ok; }
void fill(int x, int y, int w, int h, uint16_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) lcd[j][i] = c;
}
void lcd_blit_swapped(int x, int y, int w, int h, const uint16_t *p) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) lcd[j][i] = unswap(*p++);
}
void text(int x, int y, const dt_font_t *f, uint16_t fg, uint16_t bg, int align, const char *s) {}
static void snap(const char *name) {
  dt_render();
  assert(!dt_gfx_overflow());
  FILE *out = fopen(name, "wb");
  assert(out);
  fprintf(out, "P6\n%d %d\n255\n", LCD_W, LCD_H);
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    unsigned c = lcd[y][x];
    fputc((c >> 11) * 255 / 31, out);
    fputc(((c >> 5) & 63) * 255 / 63, out);
    fputc((c & 31) * 255 / 31, out);
  }
  fclose(out);
}
static void tap(int x, int y) { dt_touch(y, LCD_HEIGHT - 1 - x); }
static void row(int i) { tap(30, DT_STATUS_H + DT_LIST_ROW_H * i + 10); }
static void number(int i, const char *s) {
  row(i);
  assert(U.view == V_KEYPAD);
  while (*s) dt_kp_press(*s++);
  dt_key(2); // MHz
}
static void type_name(const char *s) {
  row(0);
  assert(L.page == LMR_TYPE);
  dt_key(2);
  while (*s) {
    const char *keys = DT_LMR_CHARS;
    int i = (int)(strchr(keys, *s++) - keys);
    tap((i % DT_LMR_COLS) * DT_W / DT_LMR_COLS + 15, DT_LMR_TOP + i / DT_LMR_COLS * DT_LMR_ROW + 15);
  }
  snap("name.ppm");
  dt_key(3);
}
static void bands(void) {
  dt_go(V_GROUPS, 0);
  row(LMR_GROUP);
  assert(U.view == V_LMR && L.page == LMR_LIST);
}
static void test_bands(void) {
  dt_custom_set(121000000, 124000000);
  dt_ui_start();
  dt_go(V_GROUPS, 0); snap("groups.ppm");
  bands(); row(0);
  type_name("SITE #1");
  assert(!strcmp(L.draft.name, "SITE #1"));
  for (int i = 0; DT_LMR_CHARS[i]; i++) {
    char ch[] = {DT_LMR_CHARS[i], 0};
    assert(dt_text_width(&dt_font_body, ch) > 0);
  }
  type_name("SITE A");
  number(1, "0.02"); assert(U.view == V_KEYPAD && U.kp_err);
  dt_key(0);
  number(1, "470"); number(2, "469"); dt_key(1); assert(L.error);
  number(2, "490"); number(3, "491"); dt_key(1); assert(L.error);
  number(3, "481.0125"); snap("editor.ppm");
  dt_key(1);
  assert(dt_band == DT_BAND_CUSTOM && U.view == V_CAL_SETUP);
  assert(!strcmp(lmr_label, "SITE A") && dt_band_lo(dt_band) == 470000000);
  memset(&lmr_book, 0, sizeof lmr_book); lmr_use(-1); config_load(); dt_ui_start();
  assert(lmr_active == 0 && dt_custom_lo == 121000000);
  dt_select_band(DT_BAND_CUSTOM);
  assert(frequency0 == 470000000 && frequency1 == 490000000 && dt_target_freq == 481012500);
  dt_tune_open(); dt_build_model();
  assert(U.tune_f == 481012500 && M.uncal && !strcmp(M.band, "SITE A"));
  dt_back();
  bands(); row(0); type_name("SITE B"); number(3, "480"); dt_key(2);
  assert(!strcmp(lmr_label, "SITE B"));
  bands(); snap("bands.ppm"); row(0); dt_key(1); dt_key(0);
  assert(lmr_book.band[0].name[0]);
  dt_key(1); dt_key(1); lmr_load();
  assert(!lmr_book.band[0].name[0] && dt_band == -1 && dt_custom_lo == 121000000);
  puts("Touch, keypad, rename, reboot, Tune, delete and legacy range passed");
}

int main(void) {
  bank = mmap((void *)FLASH2_BASE, FLASH2_SIZE, PROT_READ | PROT_WRITE,
              MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  assert((uintptr_t)bank == FLASH2_BASE);
  memset(bank, 255, FLASH2_SIZE);
  test_store();
  test_bands();
  puts("F V2 Rev.D LMR ALL PASSED");
  return 0;
}
