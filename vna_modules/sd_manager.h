#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../FatFs/ff.h"

typedef struct {
  TCHAR name[FF_MAX_LFN + 1];
  FSIZE_t size;
  BYTE attributes;
} sd_manager_entry_t;

void sd_manager_init(FATFS *volume, FIL *file);
bool sd_manager_is_mounted(void);
FRESULT sd_manager_mount(void);
#if FF_USE_MKFS
BYTE sd_manager_format_options(LBA_t sectors);
FRESULT sd_manager_format(void);
#endif
FRESULT sd_manager_unmount(void);
FRESULT sd_manager_list(const TCHAR *path, uint32_t first, sd_manager_entry_t *entries, UINT capacity, UINT *count);
FRESULT sd_manager_stat(const TCHAR *path, FILINFO *info);
FRESULT sd_manager_mkdir(const TCHAR *path);
FRESULT sd_manager_delete(const TCHAR *path);
FRESULT sd_manager_rename(const TCHAR *old_path, const TCHAR *new_path);
FRESULT sd_manager_read(const TCHAR *path, FSIZE_t offset, void *buffer, UINT capacity, UINT *read, FSIZE_t *file_size);
FRESULT sd_manager_write(const TCHAR *path, const void *buffer, uint32_t length, bool append);