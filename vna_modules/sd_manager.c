#include <string.h>
#include "sd_manager.h"
#if FF_USE_MKFS
#include "../FatFs/diskio.h"
#endif

#define SD_WRITE_CHUNK 128u
#define SD_EXFAT_THRESHOLD_BYTES (32ULL * 1024ULL * 1024ULL * 1024ULL)
#define SD_MANAGER_CODE __attribute__((section(".text.dt_partb"), noinline))

static FATFS *sd_volume;
static FIL *sd_file;
static bool sd_mounted;
#if FF_USE_MKFS
static BYTE sd_format_work[FF_MAX_SS];
#endif

static FRESULT SD_MANAGER_CODE sd_record_result(FRESULT result) {
  if (result == FR_DISK_ERR || result == FR_INT_ERR || result == FR_NOT_READY || result == FR_NO_FILESYSTEM)
    sd_mounted = false;
  return result;
}

static FRESULT SD_MANAGER_CODE sd_ensure_mounted(void) {
  return sd_mounted ? FR_OK : sd_manager_mount();
}

#if FF_USE_MKFS
BYTE sd_manager_format_options(LBA_t sectors) {
  uint64_t bytes = (uint64_t)sectors * FF_MIN_SS;
  return (BYTE)(FM_SFD | (bytes >= SD_EXFAT_THRESHOLD_BYTES ? FM_EXFAT : FM_FAT | FM_FAT32));
}
#endif

void SD_MANAGER_CODE sd_manager_init(FATFS *volume, FIL *file) {
  sd_volume = volume;
  sd_file = file;
  sd_mounted = false;
}

bool sd_manager_is_mounted(void) {
  return sd_mounted;
}

FRESULT SD_MANAGER_CODE sd_manager_mount(void) {
  if (!sd_volume || !sd_file) return FR_NOT_ENABLED;
  FRESULT result = f_mount(sd_volume, "", 1);
  sd_mounted = result == FR_OK;
  return result;
}

FRESULT sd_manager_unmount(void) {
  if (!sd_volume) return FR_NOT_ENABLED;
  FRESULT result = f_mount(NULL, "", 0);
  sd_mounted = false;
  return result;
}

#if FF_USE_MKFS
FRESULT sd_manager_format(void) {
  FRESULT result = sd_manager_unmount();
  if (result != FR_OK) return result;

  if (disk_initialize(0) & STA_NOINIT) {
    (void)sd_manager_mount();
    return FR_NOT_READY;
  }

  LBA_t sectors = 0;
  if (disk_ioctl(0, GET_SECTOR_COUNT, &sectors) != RES_OK || !sectors) {
    (void)sd_manager_mount();
    return FR_DISK_ERR;
  }

  MKFS_PARM options = {0};
  options.fmt = sd_manager_format_options(sectors);
  options.n_fat = 1;
  result = f_mkfs("0:", &options, sd_format_work, sizeof sd_format_work);
  FRESULT mount_result = sd_manager_mount();
  return result == FR_OK ? mount_result : result;
}
#endif

FRESULT sd_manager_list(const TCHAR *path, uint32_t first, sd_manager_entry_t *entries, UINT capacity, UINT *count) {
  if (!entries || !count || !capacity) return FR_INVALID_PARAMETER;
  *count = 0;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;

  DIR dir;
  FILINFO info;
  result = f_opendir(&dir, path ? path : "");
  if (result != FR_OK) return sd_record_result(result);

  uint32_t index = 0;
  while ((result = f_readdir(&dir, &info)) == FR_OK && info.fname[0]) {
    if (info.fname[0] == '.' && (!info.fname[1] || (info.fname[1] == '.' && !info.fname[2])))
      continue;
    if (index++ < first) continue;
    if (*count == capacity) break;

    size_t name_length = strlen(info.fname);
    if (name_length > FF_MAX_LFN) {
      result = FR_INVALID_NAME;
      break;
    }
    memcpy(entries[*count].name, info.fname, name_length + 1);
    entries[*count].size = info.fsize;
    entries[*count].attributes = info.fattrib;
    (*count)++;
  }

  FRESULT close_result = f_closedir(&dir);
  if (result == FR_OK && close_result != FR_OK) result = close_result;
  return sd_record_result(result);
}

FRESULT sd_manager_stat(const TCHAR *path, FILINFO *info) {
  if (!path || !info) return FR_INVALID_PARAMETER;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;
  return sd_record_result(f_stat(path, info));
}

FRESULT sd_manager_mkdir(const TCHAR *path) {
  if (!path || !path[0]) return FR_INVALID_PARAMETER;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;
  return sd_record_result(f_mkdir(path));
}

FRESULT sd_manager_delete(const TCHAR *path) {
  if (!path || !path[0]) return FR_INVALID_PARAMETER;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;
  return sd_record_result(f_unlink(path));
}

FRESULT sd_manager_rename(const TCHAR *old_path, const TCHAR *new_path) {
  if (!old_path || !old_path[0] || !new_path || !new_path[0]) return FR_INVALID_PARAMETER;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;
  return sd_record_result(f_rename(old_path, new_path));
}

FRESULT SD_MANAGER_CODE sd_manager_read(const TCHAR *path, FSIZE_t offset, void *buffer, UINT capacity, UINT *read, FSIZE_t *file_size) {
  if (!path || !buffer || !read || !file_size) return FR_INVALID_PARAMETER;
  *read = 0;
  *file_size = 0;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;

  result = f_open(sd_file, path, FA_READ);
  if (result != FR_OK) return sd_record_result(result);
  *file_size = f_size(sd_file);
  if (offset > *file_size) result = FR_INVALID_PARAMETER;
  else if (f_lseek(sd_file, offset) != FR_OK) result = FR_DISK_ERR;
  else result = f_read(sd_file, buffer, capacity, read);

  FRESULT close_result = f_close(sd_file);
  if (result == FR_OK && close_result != FR_OK) result = close_result;
  return sd_record_result(result);
}

FRESULT sd_manager_write(const TCHAR *path, const void *buffer, uint32_t length, bool append) {
  if (!path || !path[0] || (!buffer && length)) return FR_INVALID_PARAMETER;
  FRESULT result = sd_ensure_mounted();
  if (result != FR_OK) return result;

  BYTE mode = (BYTE)(FA_WRITE | (append ? FA_OPEN_APPEND : FA_CREATE_ALWAYS));
  result = f_open(sd_file, path, mode);
  if (result != FR_OK) return sd_record_result(result);

  const BYTE *data = (const BYTE *)buffer;
  uint32_t remaining = length;
  while (remaining && result == FR_OK) {
    UINT chunk = remaining > SD_WRITE_CHUNK ? SD_WRITE_CHUNK : (UINT)remaining;
    UINT written = 0;
    result = f_write(sd_file, data, chunk, &written);
    if (result == FR_OK && written != chunk) result = FR_DISK_ERR;
    data += written;
    remaining -= written;
  }

  FRESULT close_result = f_close(sd_file);
  if (result == FR_OK && close_result != FR_OK) result = close_result;
  return sd_record_result(result);
}