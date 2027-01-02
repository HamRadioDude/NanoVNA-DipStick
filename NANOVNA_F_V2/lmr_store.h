/*
 * Named ranges on the NanoVNA-F V2 Rev.D. Included by dipstick.c.
 * GPL v3 or later, like DipStick.
 */
#if !defined(DT_FV2) || defined(DT_FV2_REVC) || defined(DT_FV3) || defined(DT_F1) || defined(DT_DEEPVNA)
#error DT_LMR requires the F V2 Rev.D flash map
#endif
#define LMR_NAME 10
#define LMR_BANDS 16
#define LMR_MIN_SPAN 10000u
#define LMR_BASE SLOT_ADDR(SAVEAREA_MAX)
#define LMR_MAGIC 0x31524d4cu
#define LMR_VERSION 1
#define LMR_DONE 0x614b564eu

typedef struct {
  freq_t lo, hi, target;
  char name[LMR_NAME + 1];
  uint8_t reserved;
} lmr_band_t;

typedef struct {
  lmr_band_t band[LMR_BANDS];
  int32_t selected;
} lmr_catalog_t;

typedef struct {
  uint32_t magic, version, key, generation, size, crc, done;
} lmr_header_t;
_Static_assert(LMR_BASE == 0x0808d000 && FLASH2_SIZE == 0x80000, "Rev.D bank two after the six slots");
_Static_assert(sizeof(lmr_header_t) + sizeof(lmr_catalog_t) <= FLASH2_SECTOR, "one catalog per sector");

static bool lmr_range(freq_t lo, freq_t hi) {
  return lo >= FREQUENCY_MIN && hi <= FREQUENCY_MAX && hi > lo && hi - lo >= LMR_MIN_SPAN;
}
static bool lmr_name(const char *s) {
  if (!s[0] || s[0] == ' ') return false;
  for (int i = 0; i <= LMR_NAME; i++) {
    if (!s[i]) return s[i - 1] != ' ';
    if (s[i] < ' ' || s[i] > '~') return false;
  }
  return false;
}
static bool lmr_band_ok(const lmr_band_t *b) {
  return lmr_range(b->lo, b->hi) && b->target >= b->lo && b->target <= b->hi && lmr_name(b->name);
}

static uint32_t lmr_crc(uint32_t c, const void *data, size_t n) {
  const uint8_t *p = data;
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
  }
  return c;
}
static uint32_t lmr_sum(const lmr_header_t *h, const void *p) {
  return ~lmr_crc(lmr_crc(~0u, h, offsetof(lmr_header_t, crc)), p, h->size);
}

// Write the inactive copy, verify it and program the commit word last.
// A torn erase or write cannot destroy the only good copy. Refuse to
// downgrade a pair written by a newer firmware.
static const lmr_header_t *lmr_read(uint32_t base, uint32_t stride, size_t size, bool *locked) {
  const lmr_header_t *best = NULL;
  *locked = false;
  for (int i = 0; i < 2; i++) {
    const lmr_header_t *h = (const void *)(uintptr_t)(base + stride * i);
    if (h->magic != LMR_MAGIC || h->done != LMR_DONE) continue;
    if (h->version != LMR_VERSION || h->key != base || h->size != size) {
      *locked = true;
      return NULL;
    }
    if (h->crc != lmr_sum(h, h + 1)) continue;
    if (!best || (int32_t)(h->generation - best->generation) > 0) best = h;
  }
  return best;
}
static bool lmr_write(uint32_t base, uint32_t stride, const void *data, size_t size) {
  if (base < LMR_BASE || base >= FLASH2_BASE + FLASH2_SIZE || stride < sizeof(lmr_header_t) ||
      stride > (FLASH2_BASE + FLASH2_SIZE - base) / 2 || size > stride - sizeof(lmr_header_t)) return false;
  bool locked;
  const lmr_header_t *old = lmr_read(base, stride, size, &locked);
  if (locked) return false;
  if (old && !memcmp(old + 1, data, size)) return true;
  uint32_t dst = base + ((uintptr_t)old == base ? stride : 0);
  const lmr_header_t *copy = (const void *)(uintptr_t)dst;
  lmr_header_t h = {LMR_MAGIC, LMR_VERSION, base, old ? old->generation + 1 : 1, size, 0, LMR_DONE};
  h.crc = lmr_sum(&h, data);
  size_t n = offsetof(lmr_header_t, done);
  if (!flash2_erase(dst, stride) || !flash2_write(dst, &h, n) ||
      !flash2_write(dst + sizeof h, data, size) || memcmp(copy, &h, n) || memcmp(copy + 1, data, size)) return false;
  flash2_write(dst + n, &h.done, sizeof h.done);
  return lmr_read(base, stride, size, &locked) == copy;
}

static lmr_catalog_t lmr_book;
static bool lmr_locked;
static void lmr_load(void) {
  const lmr_header_t *h = lmr_read(LMR_BASE, FLASH2_SECTOR, sizeof lmr_book, &lmr_locked);
  memset(&lmr_book, 0, sizeof lmr_book);
  lmr_book.selected = -1;
  if (h) lmr_book = *(const lmr_catalog_t *)(h + 1);
  for (int i = 0; i < LMR_BANDS; i++)
    if (!lmr_band_ok(&lmr_book.band[i])) memset(&lmr_book.band[i], 0, sizeof(lmr_band_t));
  int id = lmr_book.selected;
  if (id < 0 || id >= LMR_BANDS || !lmr_book.band[id].name[0]) lmr_book.selected = -1;
}
static bool lmr_store(int id, const lmr_band_t *b, bool use) {
  if (lmr_locked || id < 0 || id >= LMR_BANDS || (b && !lmr_band_ok(b))) return false;
  lmr_catalog_t next = lmr_book;
  if (b) {
    for (int i = 0; i < LMR_BANDS; i++)
      if (i != id && !strcmp(next.band[i].name, b->name)) return false;
    next.band[id] = *b;
    if (use) next.selected = id;
  } else {
    memset(&next.band[id], 0, sizeof(lmr_band_t));
    if (id == next.selected) next.selected = -1;
  }
  if (!lmr_write(LMR_BASE, FLASH2_SECTOR, &next, sizeof next)) return false;
  lmr_book = next;
  return true;
}
