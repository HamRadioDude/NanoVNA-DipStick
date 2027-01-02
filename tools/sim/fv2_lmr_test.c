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

int main(void) {
  bank = mmap((void *)FLASH2_BASE, FLASH2_SIZE, PROT_READ | PROT_WRITE,
              MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  assert((uintptr_t)bank == FLASH2_BASE);
  memset(bank, 255, FLASH2_SIZE);
  test_store();
  puts("F V2 Rev.D LMR ALL PASSED");
  return 0;
}
