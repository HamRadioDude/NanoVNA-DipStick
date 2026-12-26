#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../FatFs/ff.h"
#include "../FatFs/diskio.h"
#include "../vna_modules/sd_manager.h"

#define TEST_SECTORS 131072u
#define TEST_BYTES ((size_t)TEST_SECTORS * FF_MIN_SS)
#if FF_USE_MKFS
#define EXFAT_SECTORS (32ULL * 1024ULL * 1024ULL * 1024ULL / FF_MIN_SS)
#endif

static BYTE *disk_image;
static FILE *sparse_disk;
static LBA_t disk_sectors = TEST_SECTORS;
static int disk_present = 1;
static int disk_writable = 1;
static FATFS test_volume;
static FIL test_file;
static int failures;

DWORD get_fattime(void) {
  return ((DWORD)(2024 - 1980) << 25) | ((DWORD)1 << 21) | ((DWORD)1 << 16);
}

DSTATUS disk_initialize(BYTE drive) {
  return drive == 0 && disk_present ? 0 : STA_NOINIT;
}

DSTATUS disk_status(BYTE drive) {
  return drive == 0 && disk_present ? 0 : STA_NOINIT;
}

DRESULT disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count) {
  if (drive != 0 || !disk_present || (uint64_t)sector + count > disk_sectors) return RES_NOTRDY;
  size_t bytes = (size_t)count * FF_MIN_SS;
  if (disk_image) memcpy(buffer, disk_image + (size_t)sector * FF_MIN_SS, bytes);
  else if (sparse_disk) {
    ssize_t got = pread(fileno(sparse_disk), buffer, bytes, (off_t)((uint64_t)sector * FF_MIN_SS));
    if (got < 0) return RES_ERROR;
    if ((size_t)got < bytes) memset(buffer + got, 0, bytes - (size_t)got);
  } else return RES_ERROR;
  return RES_OK;
}

DRESULT disk_write(BYTE drive, const BYTE *buffer, LBA_t sector, UINT count) {
  if (drive != 0 || !disk_present || (uint64_t)sector + count > disk_sectors) return RES_NOTRDY;
  if (!disk_writable) return RES_WRPRT;
  size_t bytes = (size_t)count * FF_MIN_SS;
  if (disk_image) memcpy(disk_image + (size_t)sector * FF_MIN_SS, buffer, bytes);
  else if (!sparse_disk || pwrite(fileno(sparse_disk), buffer, bytes,
                                  (off_t)((uint64_t)sector * FF_MIN_SS)) != (ssize_t)bytes) return RES_ERROR;
  return RES_OK;
}

DRESULT disk_ioctl(BYTE drive, BYTE command, void *buffer) {
  if (drive != 0 || !disk_present) return RES_NOTRDY;
  switch (command) {
    case CTRL_SYNC: return RES_OK;
    case GET_SECTOR_COUNT: *(LBA_t *)buffer = disk_sectors; return RES_OK;
    case GET_SECTOR_SIZE: *(WORD *)buffer = FF_MIN_SS; return RES_OK;
    case GET_BLOCK_SIZE: *(DWORD *)buffer = 1; return RES_OK;
    default: return RES_PARERR;
  }
}

static void expect(const char *name, int ok) {
  printf("  %s %s\n", ok ? "ok  " : "FAIL", name);
  if (!ok) failures++;
}

int main(void) {
#if FF_USE_MKFS
  static const BYTE content[] = "first line\n";
  static const BYTE more[] = "second line\n";
  BYTE readback[64] = {0};
  UINT count = 0, bytes_read = 0;
  FSIZE_t file_size = 0;
  FILINFO info;
  sd_manager_entry_t entries[8];
#endif

  disk_image = calloc(1, TEST_BYTES);
  if (!disk_image) return 2;
  sd_manager_init(&test_volume, &test_file);

#if FF_USE_MKFS
  printf("1. Format and mount\n");
  expect("small cards select FAT", sd_manager_format_options((LBA_t)(32ULL * 1024ULL * 1024ULL * 1024ULL / FF_MIN_SS - 1)) == (FM_SFD | FM_FAT | FM_FAT32));
  expect("large cards select exFAT", sd_manager_format_options((LBA_t)(32ULL * 1024ULL * 1024ULL * 1024ULL / FF_MIN_SS)) == (FM_SFD | FM_EXFAT));
  expect("format creates a mounted volume", sd_manager_format() == FR_OK && sd_manager_is_mounted());

  printf("2. Directory operations\n");
  expect("create directory", sd_manager_mkdir("DOC") == FR_OK);
  expect("duplicate directory is reported", sd_manager_mkdir("DOC") == FR_EXIST);
  expect("root listing returns directory", sd_manager_list("", 0, entries, 8, &count) == FR_OK && count == 1 &&
         !strcmp(entries[0].name, "DOC") && (entries[0].attributes & AM_DIR));

  printf("3. File operations\n");
  expect("create and write file", sd_manager_write("DOC/NOTE.TXT", content, sizeof content - 1, false) == FR_OK);
  expect("append file", sd_manager_write("DOC/NOTE.TXT", more, sizeof more - 1, true) == FR_OK);
  expect("read appended contents", sd_manager_read("DOC/NOTE.TXT", 0, readback, sizeof readback, &bytes_read, &file_size) == FR_OK &&
         bytes_read == sizeof content + sizeof more - 2 && file_size == bytes_read &&
         !memcmp(readback, "first line\nsecond line\n", bytes_read));
  expect("read range", sd_manager_read("DOC/NOTE.TXT", sizeof content - 1, readback, 6, &bytes_read, &file_size) == FR_OK &&
         bytes_read == 6 && !memcmp(readback, "second", 6));
  expect("rename file", sd_manager_rename("DOC/NOTE.TXT", "DOC/RENAMED.TXT") == FR_OK);
  expect("stat renamed file", sd_manager_stat("DOC/RENAMED.TXT", &info) == FR_OK && info.fsize == file_size);
  expect("non-empty directory cannot be removed", sd_manager_delete("DOC") != FR_OK);
  expect("delete file", sd_manager_delete("DOC/RENAMED.TXT") == FR_OK);
  expect("remove empty directory", sd_manager_delete("DOC") == FR_OK);

  printf("4. Mount lifecycle and failures\n");
  expect("unmount", sd_manager_unmount() == FR_OK && !sd_manager_is_mounted());
  expect("operation remounts", sd_manager_list("", 0, entries, 8, &count) == FR_OK && sd_manager_is_mounted());
  expect("invalid path is rejected", sd_manager_rename("", "RENAMED") == FR_INVALID_PARAMETER);
  disk_writable = 0;
  expect("write protection is reported", sd_manager_write("READONLY.TXT", content, sizeof content - 1, false) != FR_OK);
  disk_writable = 1;
  disk_present = 0;
  expect("missing card is reported", sd_manager_mount() != FR_OK && !sd_manager_is_mounted());
  disk_present = 1;
  expect("card can be mounted again", sd_manager_mount() == FR_OK && sd_manager_is_mounted());

  free(disk_image);
  disk_image = NULL;
  disk_sectors = (LBA_t)EXFAT_SECTORS;
  sparse_disk = tmpfile();
  expect("create sparse exFAT test card", sparse_disk != NULL);
  if (sparse_disk) {
    printf("5. exFAT format and mount\n");
    expect("format a 32 GiB card as exFAT", sd_manager_format() == FR_OK && test_volume.fs_type == FS_EXFAT);
    expect("browse the formatted exFAT root", sd_manager_list("", 0, entries, 8, &count) == FR_OK && count == 0);
    fclose(sparse_disk);
  }
#else
  printf("1. Mount without formatting support\n");
  expect("an unformatted card is rejected", sd_manager_mount() == FR_NO_FILESYSTEM && !sd_manager_is_mounted());
#endif
  free(disk_image);
  printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "ALL PASSED", failures);
  return failures != 0;
}