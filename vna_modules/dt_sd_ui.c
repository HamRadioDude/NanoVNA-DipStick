/* Included by dt_ui.c where the private UI state and navigation helpers are visible. */
#include "sd_manager.h"
static void dt_go(uint8_t view, uint8_t sel);
static void dt_set_keys(const char *a, const char *b, const char *c, const char *d);
#define DT_SD_CODE __attribute__((section(".text.dt_partb"), noinline))
#define DT_SD_ROWS DT_LIST_MAX
#define DT_SD_PATH_MAX 127
#define DT_SD_INPUT_MAX 127
enum { DT_SD_READ, DT_SD_OVERWRITE, DT_SD_APPEND, DT_SD_RENAME, DT_SD_DELETE,
       DT_SD_NEW_FILE, DT_SD_NEW_DIR, DT_SD_MOUNT,
#if FF_USE_MKFS
       DT_SD_FORMAT,
#endif
       DT_SD_PARENT };
enum { DT_SD_INPUT_FILE, DT_SD_INPUT_DIR, DT_SD_INPUT_RENAME, DT_SD_INPUT_OVERWRITE, DT_SD_INPUT_APPEND };
static sd_manager_entry_t dt_sd_entries[DT_SD_ROWS];
static char dt_sd_path[DT_SD_PATH_MAX + 1];
static char dt_sd_path_buf[DT_SD_PATH_MAX + 1];
static char dt_sd_target[DT_SD_PATH_MAX + 1];
static char dt_sd_input[DT_SD_INPUT_MAX + 1];
static uint8_t dt_sd_raw[DT_SD_INPUT_MAX];
static char dt_sd_input_char_text[8];
static char dt_sd_value[DT_SD_ROWS][12];
static char dt_sd_note[64];
static char dt_sd_view_text[DT_SD_INPUT_MAX + 1];
static FSIZE_t dt_sd_view_next;
static uint8_t dt_sd_view_more;
static const char dt_sd_chars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-+,:;!?()[]@#$/\\";
static UINT dt_sd_entry_count;
static uint32_t dt_sd_first;
static uint8_t dt_sd_actions[DT_LIST_MAX];
static uint8_t dt_sd_action_count, dt_sd_input_kind, dt_sd_char, dt_sd_armed, dt_sd_return_view;
static uint8_t dt_sd_browser_sel, dt_sd_action_sel, dt_sd_armed_sel;

static void DT_SD_CODE dt_sd_refresh(void) {
  dt_sd_note[0] = 0;
  FRESULT result = sd_manager_list(dt_sd_path, dt_sd_first, dt_sd_entries, DT_SD_ROWS, &dt_sd_entry_count);
  if (result != FR_OK) {
    char *p = dt_sd_note;
    p = dt_cat(p, "SD error: ");
    dt_fmt_uint(p, result);
  } else if (dt_sd_path[0]) {
    size_t len = strlen(dt_sd_path);
    const char *tail = len > 48 ? dt_sd_path + len - 48 : dt_sd_path;
    char *p = dt_cat(dt_sd_note, "Folder: ");
    dt_cat(p, tail);
  } else {
    strcpy(dt_sd_note, dt_sd_entry_count ? "Card ready" : "Card ready: empty");
  }
  if (U.sel >= dt_sd_entry_count) U.sel = dt_sd_entry_count ? dt_sd_entry_count - 1 : 0;
}

static bool DT_SD_CODE dt_sd_join_path(char *out, const char *base, const char *name) {
  if (!name || !name[0]) return false;
  size_t base_len = base ? strlen(base) : 0;
  size_t name_len = strlen(name);
  if (base_len + name_len + (base_len ? 1u : 0u) > DT_SD_PATH_MAX) return false;
  if (base_len) { memcpy(out, base, base_len); out[base_len++] = '/'; }
  memcpy(out + base_len, name, name_len + 1);
  return true;
}

static bool DT_SD_CODE dt_sd_selected_path(char *out) {
  uint8_t selected = U.view == V_SD_ACTION || U.view == V_SD_INPUT || U.view == V_SD_VIEW ? dt_sd_browser_sel : U.sel;
  return selected < dt_sd_entry_count && dt_sd_join_path(out, dt_sd_path, dt_sd_entries[selected].name);
}

static void DT_SD_CODE dt_sd_parent(void) {
  size_t n = strlen(dt_sd_path);
  while (n && dt_sd_path[n - 1] != '/') n--;
  if (n) dt_sd_path[n - 1] = 0;
  else dt_sd_path[0] = 0;
  dt_sd_first = 0;
  U.sel = 0;
  dt_sd_refresh();
}

static void dt_sd_add_action(uint8_t action) {
  if (dt_sd_action_count < DT_LIST_MAX) dt_sd_actions[dt_sd_action_count++] = action;
}

static void DT_SD_CODE dt_sd_build_actions(void) {
  dt_sd_browser_sel = U.sel;
  dt_sd_action_count = 0;
  if (U.sel < dt_sd_entry_count) {
    if (!(dt_sd_entries[U.sel].attributes & AM_DIR)) {
      dt_sd_add_action(DT_SD_READ);
      dt_sd_add_action(DT_SD_OVERWRITE);
      dt_sd_add_action(DT_SD_APPEND);
    }
    dt_sd_add_action(DT_SD_RENAME);
    dt_sd_add_action(DT_SD_DELETE);
  }
  dt_sd_add_action(DT_SD_NEW_FILE);
  dt_sd_add_action(DT_SD_NEW_DIR);
  dt_sd_add_action(DT_SD_MOUNT);
#if FF_USE_MKFS
  dt_sd_add_action(DT_SD_FORMAT);
#endif
  if (dt_sd_path[0]) dt_sd_add_action(DT_SD_PARENT);
  U.sel = 0;
  dt_sd_armed = 0;
}

static const char *DT_SD_CODE dt_sd_action_name(uint8_t action) {
  switch (action) {
    case DT_SD_READ: return "Read file";
    case DT_SD_OVERWRITE: return "Overwrite text";
    case DT_SD_APPEND: return "Append text";
    case DT_SD_RENAME: return "Rename / move";
    case DT_SD_DELETE: return "Delete";
    case DT_SD_NEW_FILE: return "Create file";
    case DT_SD_NEW_DIR: return "Create folder";
    case DT_SD_MOUNT: return sd_manager_is_mounted() ? "Unmount / remount" : "Mount / refresh";
#if FF_USE_MKFS
    case DT_SD_FORMAT: return "Format card";
#endif
    case DT_SD_PARENT: return "Parent folder";
    default: return "";
  }
}

static void DT_SD_CODE dt_sd_set_result(const char *action, FRESULT result) {
  dt_sd_note[0] = 0;
  char *p = dt_cat(dt_sd_note, action);
  if (result == FR_OK) dt_cat(p, " OK");
  else { p = dt_cat(p, " error "); dt_fmt_uint(p, result); }
}

static void DT_SD_CODE dt_sd_begin_input(uint8_t kind) {
  dt_sd_action_sel = U.sel;
  dt_sd_input_kind = kind;
  dt_sd_input[0] = 0;
  dt_sd_char = 0;
  dt_sd_target[0] = 0;
  if (kind == DT_SD_INPUT_RENAME) (void)dt_sd_selected_path(dt_sd_target);
  if (kind == DT_SD_INPUT_OVERWRITE || kind == DT_SD_INPUT_APPEND) (void)dt_sd_selected_path(dt_sd_target);
  dt_go(V_SD_INPUT, 0);
}

static void DT_SD_CODE dt_sd_open_browser(void) {
  dt_sd_path[0] = 0;
  dt_sd_first = 0;
  U.sel = 0;
  dt_sd_refresh();
  dt_go(V_SD, 0);
}

static void DT_SD_CODE dt_sd_read_preview(FSIZE_t offset) {
  dt_sd_view_text[0] = 0;
  UINT got = 0;
  FSIZE_t size = 0;
  dt_sd_view_more = 0;
  dt_sd_view_next = offset;
  FRESULT result = sd_manager_read(dt_sd_target, offset, dt_sd_raw, sizeof dt_sd_raw, &got, &size);
  if (result != FR_OK) {
    char *p = dt_cat(dt_sd_view_text, "Read error: ");
    dt_fmt_uint(p, result);
    return;
  }
  UINT end = got < sizeof dt_sd_view_text - 1 ? got : sizeof dt_sd_view_text - 1;
  for (UINT i = 0; i < end; i++) {
    uint8_t c = dt_sd_raw[i];
    dt_sd_view_text[i] = c == '\n' || c == '\r' || c == '\t' || (c >= 32 && c < 127) ? (char)c : '.';
  }
  dt_sd_view_text[end] = 0;
  dt_sd_view_next = offset + got;
  dt_sd_view_more = dt_sd_view_next < size;
  if (!end) { strcpy(dt_sd_view_text, "(empty file)"); dt_sd_view_more = 0; }
}

static void DT_SD_CODE dt_sd_open_selected(void) {
  if (!dt_sd_selected_path(dt_sd_path_buf)) return;
  if (U.sel < dt_sd_entry_count && (dt_sd_entries[U.sel].attributes & AM_DIR)) {
    strcpy(dt_sd_path, dt_sd_path_buf);
    dt_sd_first = 0;
    U.sel = 0;
    dt_sd_refresh();
    U.dirty = true;
    return;
  }
  strcpy(dt_sd_target, dt_sd_path_buf);
  dt_sd_return_view = V_SD;
  dt_sd_action_sel = U.sel;
  dt_sd_read_preview(0);
  dt_go(V_SD_VIEW, 0);
}

static void DT_SD_CODE dt_sd_change_char(int dir) {
  int count = (int)sizeof dt_sd_chars - 1;
  dt_sd_char = (uint8_t)((dt_sd_char + count + dir) % count);
  U.dirty = true;
}

static void DT_SD_CODE dt_sd_add_char(void) {
  size_t len = strlen(dt_sd_input);
  if (len < DT_SD_INPUT_MAX) {
    dt_sd_input[len] = dt_sd_chars[dt_sd_char];
    dt_sd_input[len + 1] = 0;
  }
  U.dirty = true;
}

static void DT_SD_CODE dt_sd_finish_input(void) {
  FRESULT result = FR_INVALID_NAME;
  size_t len = strlen(dt_sd_input);
  switch (dt_sd_input_kind) {
    case DT_SD_INPUT_FILE:
      if (dt_sd_join_path(dt_sd_path_buf, dt_sd_path, dt_sd_input)) result = sd_manager_write(dt_sd_path_buf, NULL, 0, false);
      break;
    case DT_SD_INPUT_DIR:
      if (dt_sd_join_path(dt_sd_path_buf, dt_sd_path, dt_sd_input)) result = sd_manager_mkdir(dt_sd_path_buf);
      break;
    case DT_SD_INPUT_RENAME:
      if (dt_sd_join_path(dt_sd_path_buf, dt_sd_path, dt_sd_input)) result = sd_manager_rename(dt_sd_target, dt_sd_path_buf);
      break;
    case DT_SD_INPUT_OVERWRITE:
      result = sd_manager_write(dt_sd_target, dt_sd_input, (uint32_t)len, false);
      break;
    case DT_SD_INPUT_APPEND:
      result = sd_manager_write(dt_sd_target, dt_sd_input, (uint32_t)len, true);
      break;
  }
  dt_sd_refresh();
  dt_sd_set_result("Saved", result);
  U.sel = dt_sd_browser_sel;
  dt_go(V_SD, U.sel);
}

static void DT_SD_CODE dt_sd_execute_action(void) {
  if (U.sel >= dt_sd_action_count) return;
  if (dt_sd_armed && dt_sd_armed_sel != U.sel) dt_sd_armed = 0;
  uint8_t action = dt_sd_actions[U.sel];
  dt_sd_action_sel = U.sel;
  FRESULT result = FR_OK;

  if (action == DT_SD_READ) {
    if (!dt_sd_selected_path(dt_sd_target)) return;
    dt_sd_return_view = V_SD_ACTION;
    dt_sd_read_preview(0);
    dt_go(V_SD_VIEW, 0);
    return;
  }
  if (action == DT_SD_OVERWRITE) { dt_sd_begin_input(DT_SD_INPUT_OVERWRITE); return; }
  if (action == DT_SD_APPEND) { dt_sd_begin_input(DT_SD_INPUT_APPEND); return; }
  if (action == DT_SD_RENAME) { dt_sd_begin_input(DT_SD_INPUT_RENAME); return; }
  if (action == DT_SD_NEW_FILE) { dt_sd_begin_input(DT_SD_INPUT_FILE); return; }
  if (action == DT_SD_NEW_DIR) { dt_sd_begin_input(DT_SD_INPUT_DIR); return; }
  if (action == DT_SD_DELETE
#if FF_USE_MKFS
      || action == DT_SD_FORMAT
#endif
      ) {
    if (!dt_sd_armed) { dt_sd_armed = 1; dt_sd_armed_sel = U.sel; U.dirty = true; return; }
    dt_sd_armed = 0;
#if FF_USE_MKFS
    if (action == DT_SD_FORMAT) result = sd_manager_format();
    else if (dt_sd_selected_path(dt_sd_path_buf)) result = sd_manager_delete(dt_sd_path_buf);
#else
    if (dt_sd_selected_path(dt_sd_path_buf)) result = sd_manager_delete(dt_sd_path_buf);
#endif
    else result = FR_INVALID_NAME;
  } else if (action == DT_SD_MOUNT) {
    if (sd_manager_is_mounted()) {
      result = sd_manager_unmount();
      if (result == FR_OK) result = sd_manager_mount();
    } else result = sd_manager_mount();
  } else if (action == DT_SD_PARENT) {
    dt_sd_parent();
    U.sel = 0;
    dt_go(V_SD, 0);
    return;
  }

  dt_sd_refresh();
  dt_sd_set_result(
#if FF_USE_MKFS
                   action == DT_SD_FORMAT ? "Format" :
#endif
                   action == DT_SD_MOUNT ? "Mount" : "Delete", result);
  U.sel = dt_sd_browser_sel;
  dt_go(V_SD, U.sel);
}

static void DT_SD_CODE dt_sd_build_model(void) {
  switch (U.view) {
    case V_SD:
      M.screen = DT_SCR_LIST; M.title = "SD CARD";
      M.n_items = dt_sd_entry_count;
      for (UINT i = 0; i < dt_sd_entry_count; i++) {
        M.items[i].label = dt_sd_entries[i].name;
        if (dt_sd_entries[i].attributes & AM_DIR) M.items[i].value = "folder";
        else if (dt_sd_entries[i].size > 0xFFFFFFFFu) M.items[i].value = ">4GB";
        else { dt_fmt_uint(dt_sd_value[i], (uint32_t)dt_sd_entries[i].size); M.items[i].value = dt_sd_value[i]; }
      }
      M.note = dt_sd_note;
      dt_set_keys(dt_sd_path[0] ? "UP" : "BACK", "PREV", "NEXT", "OPEN");
      M.keys[4] = "OPTIONS";
      break;
    case V_SD_ACTION:
      M.screen = DT_SCR_LIST; M.title = "SD ACTIONS";
      M.n_items = dt_sd_action_count;
      for (int i = 0; i < dt_sd_action_count; i++) {
        M.items[i].label = dt_sd_action_name(dt_sd_actions[i]);
        if (dt_sd_armed && i == U.sel) { M.items[i].value = "press again"; M.items[i].value_warn = 1; }
      }
      M.note = dt_sd_armed ? "This action is destructive. Select it again to confirm." :
               dt_sd_note[0] ? dt_sd_note : "Select an operation for the card or highlighted entry.";
      dt_set_keys("BACK", "UP", "DOWN", "SELECT");
      break;
    case V_SD_INPUT: {
      static const char *const prompts[] = {"NEW FILE", "NEW FOLDER", "RENAME / MOVE", "OVERWRITE TEXT", "APPEND TEXT"};
      M.screen = DT_SCR_LIST; M.title = prompts[dt_sd_input_kind];
      M.n_items = 1; M.items[0].label = "Next character";
      dt_sd_input_char_text[0] = '>'; dt_sd_input_char_text[1] = dt_sd_chars[dt_sd_char]; dt_sd_input_char_text[2] = 0;
      M.items[0].value = dt_sd_input_char_text;
      M.note = dt_sd_input[0] ? dt_sd_input : "Turn the jog to choose, ADD to type; BACKSPACE removes the last character.";
      dt_set_keys("BACK", "CHAR-", "CHAR+", "ADD");
      M.keys[4] = "DONE";
      break;
    }
    case V_SD_VIEW:
      M.screen = DT_SCR_LIST; M.title = "FILE PREVIEW";
      M.note = dt_sd_view_text;
      dt_set_keys("BACK", dt_sd_view_more ? "MORE" : NULL, NULL, NULL);
      break;
  }
}