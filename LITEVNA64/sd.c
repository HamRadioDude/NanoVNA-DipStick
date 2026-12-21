/*
 * DipStick for the LiteVNA 64: the microSD slot, as a FatFs disk.
 *
 * The slot shares SPI1 with the panel and the touch controller (SCK PB3, MISO
 * PB4, MOSI PB5; AetherVNA's aether/lcd.c drives that bus). Its chip select is
 * PB9, found by pakar (issue #25) and used by AetherVNA's own sd.c too.
 * The card runs in SPI mode (SD Physical Layer Simplified Specification, part 1,
 * chapter 7), one 512-byte block at a time. FatFs (../FatFs) builds the file
 * system on disk_read() and disk_write() below.
 *
 * Everything here blocks, and is used from DipStick's own loop only (Settings >
 * Back up / Restore, and the first start with no calibration at all), never
 * while a sweep runs or a screen band is being drawn.
 *
 * GPL v3 or later, like DipStick and AetherVNA.
 */
#include "aether/hw.h"
#include "aether/lcd.h"
#include "board.h"
#include "FatFs/ff.h"
#include "FatFs/diskio.h"

#define P_SD_CS 0x19                 /* PB9 */

static uint8_t sd_in, sd_session, sd_stuck;
static uint8_t sd_ok;                /* a card answered and is set up */
static uint8_t sd_block;             /* the card takes block addresses (SDHC, SDXC), not byte addresses */

/* The card's chip select high from the start, so it never sees the panel's or the touch controller's traffic. */
void sd_pins(void)
{
    pin_out(P_SD_CS, 1);
    pin_input(0x10, 1);                                      /* PB0: the slot's card switch, low with a card in */
}

static void sd_select(void)
{
    if (!spi_ready) spi_init();
    pin_set(P_LCD_CS, 1); pin_set(P_TOUCH_CS, 1);
    pin_set(P_SD_CS, 0);
}
static void sd_deselect(void)
{
    pin_set(P_SD_CS, 1);
    spi_xfer(0xFF);                  /* the card lets go of MISO after one more clock */
}

static int sd_wait_ready(uint32_t ms)
{
    uint32_t t0 = lv_ms();
    while (spi_xfer(0xFF) != 0xFF) if (lv_ms() - t0 > ms) return 0;
    return 1;
}

/* One command; returns R1, or 0xFF if the card did not answer. The card stays selected. */
static uint8_t sd_cmd(uint8_t idx, uint32_t arg)
{
    sd_deselect();
    sd_select();
    if (idx != 0 && !sd_wait_ready(500)) return 0xFF;
    spi_xfer(0x40 | idx);
    spi_xfer((uint8_t)(arg >> 24)); spi_xfer((uint8_t)(arg >> 16));
    spi_xfer((uint8_t)(arg >> 8));  spi_xfer((uint8_t)arg);
    spi_xfer(idx == 0 ? 0x95 : idx == 8 ? 0x87 : 0x01);      /* a CRC counts only for these two */
    uint8_t r = 0xFF;
    for (int i = 0; i < 10 && (r = spi_xfer(0xFF)) == 0xFF; i++) ;
    return r;
}
static uint8_t sd_acmd(uint8_t idx, uint32_t arg)
{
    uint8_t r = sd_cmd(55, 0);
    if (r > 1) return r;
    return sd_cmd(idx, arg);
}

static int sd_start(void)
{
    sd_ok = 0;
    sd_pins();
    if (!spi_ready) spi_init();
    spi_speed(1);                                            /* 375 kHz until the card is ready */
    sd_deselect();
    pin_set(P_LCD_CS, 1); pin_set(P_TOUCH_CS, 1);
    for (int i = 0; i < 12; i++) spi_xfer(0xFF);             /* 96 clocks, card not selected */

    static uint8_t warmed;
    if (!warmed) { warmed = 1; lv_sleep_ms(100); }           /* the first time since power-up: let the card settle */
    int idle = 0;
    for (int round = 0; round < 3 && !idle; round++) {
        for (int i = 0; i < 5 && !idle; i++) idle = sd_cmd(0, 0) == 0x01;
        if (!idle && round < 2) {                            /* a card stopped in the middle of a block would swallow the command: clock it out */
            sd_select();
            for (int k = 0; k < 600; k++) spi_xfer(0xFF);
            sd_deselect();
            lv_sleep_ms(20);
        }
    }
    if (idle) sd_session = 1;
    if (!idle) goto fail;                                    /* no card: this is the usual way out */

    int v2 = 0;
    if (sd_cmd(8, 0x1AA) == 0x01) {
        uint8_t r7[4];
        for (int i = 0; i < 4; i++) r7[i] = spi_xfer(0xFF);
        if (r7[2] != 0x01 || r7[3] != 0xAA) goto fail;   /* not a 2.7 to 3.6 V card */
        v2 = 1;
    }
    uint32_t t0 = lv_ms();
    uint8_t r;
    while ((r = sd_acmd(41, v2 ? 0x40000000u : 0)) != 0) {
        if (r > 1 || lv_ms() - t0 > 1500) goto fail;         /* an MMC (no ACMD41) is not supported */
    }
    sd_block = 0;
    if (v2) {
        if (sd_cmd(58, 0) != 0) goto fail;
        uint8_t ocr = spi_xfer(0xFF);
        for (int i = 0; i < 3; i++) spi_xfer(0xFF);
        sd_block = (ocr & 0x40) != 0;
    }
    if (!sd_block && sd_cmd(16, 512) != 0) goto fail;
    sd_deselect();
    spi_speed(0);
    sd_ok = 1;
    return 1;
fail:
    sd_deselect();
    spi_speed(0);
    return 0;
}

static int sd_read_block(uint32_t lba, uint8_t *buf)
{
    int ok = 0;
    if (sd_cmd(17, sd_block ? lba : lba * 512) == 0) {
        uint32_t t0 = lv_ms();
        uint8_t t;
        while ((t = spi_xfer(0xFF)) == 0xFF) if (lv_ms() - t0 > 200) break;
        if (t == 0xFE) {
            for (int i = 0; i < 512; i++) buf[i] = spi_xfer(0xFF);
            spi_xfer(0xFF); spi_xfer(0xFF);                  /* CRC, not checked in SPI mode */
            ok = 1;
        }
    }
    sd_deselect();
    return ok;
}

static int sd_write_block(uint32_t lba, const uint8_t *buf)
{
    int ok = 0;
    if (sd_cmd(24, sd_block ? lba : lba * 512) == 0) {
        spi_xfer(0xFF);
        spi_xfer(0xFE);                                      /* start of data */
        for (int i = 0; i < 512; i++) spi_xfer(buf[i]);
        spi_xfer(0xFF); spi_xfer(0xFF);
        ok = (spi_xfer(0xFF) & 0x1F) == 0x05 && sd_wait_ready(750);   /* data accepted, then programmed */
    }
    sd_deselect();
    return ok;
}

/* ---------- FatFs ---------- */
DSTATUS disk_status(BYTE pdrv) { return pdrv == 0 && sd_ok ? 0 : STA_NOINIT; }

/* f_mount(..., 1) comes here on every mount, so a swapped card is started afresh. */
DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != 0) return STA_NOINIT;
    for (int i = 0; i < 3; i++) {                            /* a card may need a second try right after power-up */
        if (sd_start()) return 0;
        lv_sleep_ms(30);
    }
    return STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0 || !sd_ok || !count) return RES_PARERR;
    for (; count; count--, sector++, buff += 512) if (!sd_read_block((uint32_t)sector, buff)) return RES_ERROR;
    return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0 || !sd_ok || !count) return RES_PARERR;
    for (; count; count--, sector++, buff += 512) if (!sd_write_block((uint32_t)sector, buff)) return RES_ERROR;
    return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv != 0 || !sd_ok) return RES_NOTRDY;
    switch (cmd) {
    case CTRL_SYNC: { sd_select(); int ok = sd_wait_ready(750); sd_deselect(); return ok ? RES_OK : RES_ERROR; }
    case GET_SECTOR_SIZE: *(WORD *)buff = 512; return RES_OK;
    case GET_BLOCK_SIZE: *(DWORD *)buff = 1; return RES_OK;
    default: return RES_PARERR;                              /* nothing is formatted here, so the card's size is not needed */
    }
}

/* The unit has no clock: files carry a fixed stamp, 2026-01-01 00:00. */
DWORD get_fattime(void) { return ((DWORD)(2026 - 1980) << 25) | (1u << 21) | (1u << 16); }

/* The slot's card switch, and whether the card has been started (put in SPI mode) since it was pushed in. */
void sd_watch(void)
{
    uint8_t now = !pin_read(0x10);
    if (now == sd_in) return;
    lv_sleep_ms(20);                                         /* the card switch bounces */
    if ((uint8_t)!pin_read(0x10) != now) return;
    sd_in = now;
    if (!now) { sd_ok = 0; sd_session = 0; sd_stuck = 0; return; }
    /* A card pushed in (or in at power-up) is put in SPI mode at once: left alone, it takes the panel's and the
     * touch controller's traffic for SD commands and then does not answer a later start. */
    sd_start();
}
/* A card that holds the shared MISO line high once it is started (the unit this was found on, with one of two cards)
 * makes the touch controller read 4095 on every channel. lv_touch_raw (board.c) says so here; a tap is then ignored
 * and the result line of Back up / Restore says why. Taking the card out clears it. */
void sd_touch_stuck(void) { if (sd_in && sd_session) sd_stuck = 1; }
int sd_touch_blocked(void) { return sd_stuck; }
