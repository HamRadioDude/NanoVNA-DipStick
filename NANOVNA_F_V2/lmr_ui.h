// F V2 Rev.D named ranges. Included in dt_ui.c. GPL v3 or later.
#define LMR_PAGE 8
#define LMR_GROUP (DT_GROUPS + 1)
#define LMR_GROUP_COUNT (LMR_GROUP + 1)
#define LMR_KP 4
enum { LMR_LIST, LMR_EDIT, LMR_TYPE, LMR_DELETE };
static struct {
  int page, first, id;
  lmr_band_t draft;
  char typing[LMR_NAME + 1];
  const char *error;
} L;

static void dt_open_band(int b);

static void lmr_go(int page, int sel) {
  L.page = page;
  L.error = NULL;
  dt_go(V_LMR, sel);
}
static void lmr_list(int first) {
  L.first = first;
  lmr_go(LMR_LIST, 0);
}
static int lmr_rows(void) {
  if (L.page == LMR_EDIT) return 4;
  if (L.page != LMR_LIST) return 0;
  int n = LMR_BANDS - L.first;
  return n < LMR_PAGE ? n : LMR_PAGE;
}

// Show every digit that was entered. dt_fmt_mhz3 rounds to the nearest kHz.
static char *lmr_mhz(char *s, freq_t f) {
  char *p = dt_fmt_uint(s, f / 1000000);
  f %= 1000000;
  if (f) *p++ = '.';
  for (int d = 100000; f && d; d /= 10) { *p++ = '0' + f / d; f %= d; }
  *p = 0;
  return p;
}
static void lmr_model(void) {
  static char values[LMR_PAGE][32];
  M.screen = DT_SCR_LIST;
  M.n_items = lmr_rows();
  M.title = "CUSTOM BANDS";
  if (L.page == LMR_LIST) {
    M.title = L.first ? "CUSTOM BANDS  2/2" : "CUSTOM BANDS  1/2";
    for (int i = 0; i < M.n_items; i++) {
      const lmr_band_t *b = &lmr_book.band[L.first + i];
      M.items[i].label = b->name[0] ? b->name : "+ New band";
      if (b->name[0]) {
        char *p = dt_fmt_mhz3(values[i], b->lo);
        *p++ = '-';
        dt_fmt_mhz3(p, b->hi);
        M.items[i].value = values[i];
      }
    }
    M.note = "Ranges in MHz. Open a row to edit it or use it for measurements.";
    dt_set_keys("BACK", "PAGE", "OPEN", NULL);
  } else if (L.page == LMR_TYPE) {
    M.title = "NAME";
    M.screen = DT_SCR_LMR_NAME;
    M.note = L.typing;
    dt_set_keys("CANCEL", "ERASE", "CLEAR", "DONE");
  } else if (L.page == LMR_DELETE) {
    M.title = "DELETE BAND?";
    M.n_items = 1;
    M.items[0].label = lmr_book.band[L.id].name;
    M.note = "Remove this band? Calibrations stay saved.";
    dt_set_keys("CANCEL", "DELETE", NULL, NULL);
  } else {
    M.title = "BAND DETAILS";
    const lmr_band_t *b = &L.draft;
    M.items[0].label = "Name"; M.items[0].value = *b->name ? b->name : "Tap to name";
    M.items[1].label = "Start"; M.items[2].label = "Stop"; M.items[3].label = "Target";
    freq_t f[] = {b->lo, b->hi, b->target};
    for (int i = 0; i < 3; i++) {
      strcpy(lmr_mhz(values[i], f[i]), " MHz");
      M.items[i + 1].value = f[i] ? values[i] : i == 2 ? "Middle" : "Tap to set";
    }
    M.note = "Tap a row to change it. SAVE stores the band and opens Antenna Check.";
    if (lmr_book.band[L.id].name[0]) dt_set_keys("BACK", "DELETE", "SAVE", NULL);
    else dt_set_keys("BACK", "SAVE", NULL, NULL);
  }
  if (L.error) M.note = L.error;
}

static void lmr_select(void) {
  if (L.page == LMR_LIST && U.sel < lmr_rows()) {
    L.id = L.first + U.sel;
    L.draft = lmr_book.band[L.id];
    lmr_go(LMR_EDIT, 0);
  } else if (L.page == LMR_EDIT) {
    if (!U.sel) {
      strcpy(L.typing, L.draft.name);
      lmr_go(LMR_TYPE, 0);
    } else {
      U.kp_target = LMR_KP + U.sel;
      U.kp[0] = 0; U.kp_err = NULL;
      dt_go(V_KEYPAD, 0);
    }
  } else if (L.page == LMR_TYPE) {
    size_t n = strlen(L.typing);
    if (n < LMR_NAME) { L.typing[n] = DT_LMR_CHARS[U.sel]; L.typing[n + 1] = 0; }
    U.dirty = true;
  }
}
static void lmr_number(freq_t f) {
  int row = U.kp_target - LMR_KP;
  if (U.kp[0]) {
    if (f < FREQUENCY_MIN || f > FREQUENCY_MAX) {
      U.kp_err = "Use 50 kHz to 3000 MHz"; U.dirty = true; return;
    }
    if (row == 1) L.draft.lo = f;
    if (row == 2) L.draft.hi = f;
    if (row == 3) L.draft.target = f;
  }
  lmr_go(LMR_EDIT, row);
}
static void lmr_save(void) {
  lmr_band_t *b = &L.draft;
  if (!lmr_name(b->name)) L.error = "Enter a name without spaces at either end.";
  else if (!lmr_range(b->lo, b->hi)) L.error = "Set start and stop at least 10 kHz apart, in ascending order.";
  else {
    if (!b->target) b->target = b->lo + (b->hi - b->lo) / 2;
    if (!lmr_band_ok(b)) L.error = "Set a target inside this band.";
    else if (!lmr_store(L.id, b, true)) L.error = "Not saved. Check for a duplicate name or storage error.";
    else {
      lmr_use(L.id);
      U.have = false;
      dt_open_band(DT_BAND_CUSTOM);
    }
  }
}
static void lmr_key(int k) {
  U.dirty = true;
  if (L.page == LMR_LIST) {
    if (!k) dt_go(V_GROUPS, LMR_GROUP);
    if (k == 1) lmr_list(L.first ? 0 : LMR_PAGE);
    if (k == 2) lmr_select();
  } else if (L.page == LMR_TYPE) {
    size_t n = strlen(L.typing);
    if (k == 1 && n) L.typing[n - 1] = 0;
    if (k == 2) L.typing[0] = 0;
    if (k == 3) strcpy(L.draft.name, L.typing);
    if (!k || k == 3) lmr_go(LMR_EDIT, 0);
  } else if (L.page == LMR_DELETE) {
    if (!k) lmr_go(LMR_EDIT, 0);
    else if (!lmr_store(L.id, NULL, false)) L.error = "Delete failed.";
    else {
      if (lmr_active == L.id) {
        lmr_use(-1);
        if (dt_band == DT_BAND_CUSTOM) {
          dt_band = -1; dt_target_freq = 0; U.have = false; cal_status = 0;
          DT_SET_BAND(0); dt_save_config();
        }
      }
      lmr_list(L.first);
    }
  } else {
    if (!k) lmr_list(L.first);
    if (k == 1 && lmr_book.band[L.id].name[0]) lmr_go(LMR_DELETE, 0);
    else if (k) lmr_save();
  }
}
