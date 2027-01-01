/*
 * Host unit test for LITEVNA64/console.c: native LiteVNA-64 / NanoVNA-V2
 * binary USB protocol and dual-mode text console coexistence.
 *
 * GPL v3 or later, like DipStick.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define DT_BUILD "host-test"

#include "aether/hw.h"
#include "board.h"

#undef SCB_AIRCR
static uint32_t mock_aircr = 0;
#define SCB_AIRCR mock_aircr

/* ---- Mock USB RX/TX rings & board hooks ---- */
static uint8_t rx_buf[512];
static int rx_r = 0, rx_w = 0;

static uint8_t tx_buf[4096];
static int tx_len = 0;
static int tx_flushes = 0;

static uint32_t mock_ms = 1000;
static int mock_vbat = 3847;
static int mock_jog = 0;
static int mock_bootloader_entered = 0;
static int mock_avg_last = -1;
static int mock_avg_during_meas = -1;
static int mock_txpower_cur = 0;
static int mock_txpower_last = -1;
static int mock_usb_configured = 1;
static int mock_sweep_begins = 0;
static int mock_pc_cal_begins = 0;
static int mock_pc_cal_calls = 0;
static int mock_fail_meas_count = 0;
static int mock_meas_attempts = 0;
static uint64_t mock_meas_hz[16];
static int mock_meas_count = 0;

static void rx_reset(void) { rx_r = rx_w = 0; }
static void tx_reset(void) { tx_len = 0; tx_flushes = 0; }

static void rx_push(const uint8_t *data, int n) {
    for (int i = 0; i < n; i++) rx_buf[rx_w++] = data[i];
}

static void rx_push_str(const char *s) {
    rx_push((const uint8_t *)s, (int)strlen(s));
}

int usb_configured(void) { return mock_usb_configured; }
int usb_rx_avail(void) { return rx_w - rx_r; }
int usb_rx_peek(void) { return rx_r < rx_w ? rx_buf[rx_r] : -1; }
int usb_rx_get(void) { return rx_r < rx_w ? rx_buf[rx_r++] : -1; }

void usb_tx_bytes(const uint8_t *data, int n) {
    for (int i = 0; i < n && tx_len < (int)sizeof tx_buf; i++)
        tx_buf[tx_len++] = data[i];
}

void con_puts(const char *s) { usb_tx_bytes((const uint8_t *)s, (int)strlen(s)); }
void con_flush(void) { tx_flushes++; }

uint32_t lv_ms(void) { return mock_ms; }
int lv_vbat_mv(void) { return mock_vbat; }
int jog_pressed(void) { return mock_jog; }
void enter_bootloader(void) { mock_bootloader_entered++; }
void lv_sweep_begin(void) { mock_sweep_begins++; }
void lv_set_averaging(int n) { mock_avg_last = n; }
int lv_get_txpower(void) { return mock_txpower_cur; }
void lv_set_txpower(int p) { mock_txpower_cur = p; mock_txpower_last = p; }
void dipstick_screenshot(void) { con_puts("SCREEN\r\n"); }
void dipstick_erase_all(void) {}
void dipstick_pc_sweep_begin(void) { mock_pc_cal_begins++; }

int lv_measure_s11_s21(uint64_t hz, float *re, float *im, float *tre, float *tim) {
    mock_meas_attempts++;
    if (mock_fail_meas_count > 0) {
        mock_fail_meas_count--;
        return -1;
    }
    mock_avg_during_meas = mock_avg_last;
    if (mock_meas_count < 16) mock_meas_hz[mock_meas_count++] = hz;
    /* Deterministic synthetic raw reading */
    *re = 0.25f;
    *im = -0.125f;
    *tre = 0.5f;
    *tim = 0.0625f;
    return 0;
}

int dipstick_pc_apply_cal(uint64_t hz, float s11[2], float s21[2]) {
    (void)hz;
    mock_pc_cal_calls++;
    /* Distinct calibrated transform so test can distinguish cal vs raw */
    s11[0] = -0.5f;
    s11[1] = 0.25f;
    s21[0] = 0.125f;
    s21[1] = -0.0625f;
    return 1;
}

/* Pull in the real production implementation unchanged */
#include "../LITEVNA64/console.c"

static int fails = 0;

static void check(const char *label, int cond) {
    printf("  %s %s\n", cond ? "ok  " : "FAIL", label);
    if (!cond) fails++;
}

static int32_t rd_le32(const uint8_t *p) {
    uint32_t u = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                 ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    return (int32_t)u;
}

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void put_u64_le(uint8_t *p, uint64_t v) {
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)((v >> (8 * i)) & 0xFFu);
}

int main(void) {
    printf("Unit test: LITEVNA64 native V2 binary protocol + text console\n");

    /* 1. NOP + INDICATE */
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x00, 0x00, 0x0D };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("INDICATE replies '2'", tx_len == 1 && tx_buf[0] == '2');
    }

    /* 2. Device identity registers & READ4 */
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x10, 0xF0, 0x10, 0xF1, 0x10, 0xF2, 0x10, 0xF3, 0x10, 0xF4 };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("Identity regs F0..F4 = 02 01 02 02 02",
              tx_len == 5 && tx_buf[0] == 2 && tx_buf[1] == 1 &&
              tx_buf[2] == 2 && tx_buf[3] == 2 && tx_buf[4] == 2);
    }
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x12, 0xF0 }; /* READ4 0xF0 */
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("READ4 F0..F3 = 02 01 02 02",
              tx_len == 4 && tx_buf[0] == 2 && tx_buf[1] == 1 &&
              tx_buf[2] == 2 && tx_buf[3] == 2);
    }

    /* 3. Battery voltage READ2 0x5C */
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x11, 0x5C };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("READ2 Vbat = 3847 mV", tx_len == 2 && rd_le16(tx_buf) == 3847);
    }

    /* 4. 64-bit sweep setup (> 4.29 GHz), points, avg, txpower, FIFO reset */
    rx_reset(); tx_reset();
    {
        uint8_t cmd[64];
        int p = 0;
        cmd[p++] = 0x23; cmd[p++] = 0x00; put_u64_le(cmd + p, 5170000000ULL); p += 8;
        cmd[p++] = 0x23; cmd[p++] = 0x10; put_u64_le(cmd + p,   50000000ULL); p += 8;
        cmd[p++] = 0x21; cmd[p++] = 0x20; cmd[p++] = 5; cmd[p++] = 0;
        cmd[p++] = 0x21; cmd[p++] = 0x22; cmd[p++] = 1; cmd[p++] = 0;
        cmd[p++] = 0x20; cmd[p++] = 0x40; cmd[p++] = 4;
        cmd[p++] = 0x20; cmd[p++] = 0x42; cmd[p++] = 2;
        cmd[p++] = 0x20; cmd[p++] = 0x30; cmd[p++] = 0;
        cmd[p++] = 0x10; cmd[p++] = 0x40; /* read back average */
        rx_push(cmd, p);
        console_poll();
        check("READ average == 4", tx_len == 1 && tx_buf[0] == 4);
        check("txPower forwarded to board (2)", mock_txpower_last == 2);
        check("lv_pc_active() == 1 after setup", lv_pc_active() == 1);
    }

    /* 5. Multi-chunk calibrated READFIFO (3 + 2 points) with 2 retries on first point */
    mock_sweep_begins = mock_pc_cal_begins = mock_pc_cal_calls = mock_meas_count = mock_meas_attempts = 0;
    mock_fail_meas_count = 2; /* 1st & 2nd fail, 3rd attempt succeeds */
    rx_reset(); tx_reset();
    {
        const uint8_t c1[] = { 0x18, 0x30, 3 };
        rx_push(c1, sizeof c1);
        console_poll();
        check("Chunk 1 produced 3 x 32-byte FIFO frames", tx_len == 96);
        check("Sweep begin & cal snapshot ran once", mock_sweep_begins == 1 && mock_pc_cal_begins == 1);
        check("Averaging set to 4 during sweep and restored to 0", mock_avg_during_meas == 4 && mock_avg_last == 0);
        check("Frame 0 fwd=(1<<24,0) and cal S11=(-0.5, +0.25)",
              rd_le32(tx_buf + 0) == (1 << 24) && rd_le32(tx_buf + 4) == 0 &&
              rd_le32(tx_buf + 8) == -(1 << 23) && rd_le32(tx_buf + 12) == (1 << 22) &&
              rd_le16(tx_buf + 24) == 0);
        check("Frame 2 freq_index == 2", rd_le16(tx_buf + 64 + 24) == 2);
    }
    rx_reset(); tx_reset();
    {
        const uint8_t c2[] = { 0x18, 0x30, 2 };
        rx_push(c2, sizeof c2);
        console_poll();
        check("Chunk 2 produced 2 x 32-byte FIFO frames", tx_len == 64);
        check("Frame indices continue at 3 and 4",
              rd_le16(tx_buf + 24) == 3 && rd_le16(tx_buf + 32 + 24) == 4);
        check("All 5 64-bit frequencies exact (5.17..5.37 GHz)",
              mock_meas_count == 5 &&
              mock_meas_hz[0] == 5170000000ULL &&
              mock_meas_hz[4] == 5370000000ULL);
        check("Cal applied to all 5 points", mock_pc_cal_calls == 5);
    }

    /* 5b. Unrecoverable measurement failure fallback (never emit fake SWR 1.00 = 0+0j) */
    mock_pc_cal_calls = 0;
    mock_meas_attempts = 0;
    mock_fail_meas_count = 3; /* Point 0 fails all 3 attempts -> full reflection (1+0j) */
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x20, 0x30, 0x00, 0x18, 0x30, 0x02 };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("Point 0 total failure retries 3x and emits open reflection S11=(1,0), S21=(0,0)",
              tx_len == 64 && mock_meas_attempts == 4 && mock_pc_cal_calls == 1 &&
              rd_le32(tx_buf + 8) == (1 << 24) && rd_le32(tx_buf + 12) == 0 &&
              rd_le32(tx_buf + 16) == 0 && rd_le32(tx_buf + 20) == 0);
        check("Point 1 succeeds normally after point 0 fallback",
              rd_le32(tx_buf + 32 + 8) == -(1 << 23) && rd_le32(tx_buf + 32 + 12) == (1 << 22));
    }

    /* Point 2 fails all 3 attempts -> repeats point 1's last valid calibrated sample */
    mock_pc_cal_calls = 0;
    mock_meas_attempts = 0;
    mock_fail_meas_count = 3;
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x18, 0x30, 0x01 };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("Mid-sweep total failure retries 3x and repeats previous valid point",
              tx_len == 32 && mock_meas_attempts == 3 && mock_pc_cal_calls == 0 &&
              rd_le32(tx_buf + 8) == -(1 << 23) && rd_le32(tx_buf + 12) == (1 << 22) &&
              rd_le32(tx_buf + 16) == (1 << 21) && rd_le32(tx_buf + 20) == -(1 << 20));
    }

    /* 6. Text console coexistence: pccal off -> raw FIFO -> pccal on -> INDICATE */
    rx_reset(); tx_reset();
    rx_push_str("pccal off\r\n");
    console_poll();
    tx_buf[tx_len] = 0;
    check("Text console 'pccal off' replies cleanly",
          strstr((const char *)tx_buf, "pccal: off (raw)") != NULL &&
          strstr((const char *)tx_buf, "ch> ") != NULL);

    mock_pc_cal_calls = 0;
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x20, 0x30, 0x00, 0x18, 0x30, 0x01 };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("Raw FIFO skips cal and returns raw S11=(+0.25, -0.125)",
              tx_len == 32 && mock_pc_cal_calls == 0 &&
              rd_le32(tx_buf + 8) == (1 << 22) && rd_le32(tx_buf + 12) == -(1 << 21));
    }

    rx_reset(); tx_reset();
    rx_push_str("version\r\n");
    console_poll();
    tx_buf[tx_len] = 0;
    check("Text console 'version' works alongside binary",
          strstr((const char *)tx_buf, "DipStick for LiteVNA 64 host-test") != NULL);

    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x0D };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("Binary INDICATE works immediately after text line",
              tx_len == 1 && tx_buf[0] == '2');
    }

    /* 7. Screenshot stub, rawSamplesMode exit, and idle timeout */
    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x20, 0xEE, 0x00 };
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("Screenshot stub returns 7-byte 1x1 RGB565 header",
              tx_len == 7 && tx_buf[0] == 1 && tx_buf[2] == 1 && tx_buf[4] == 16);
    }

    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x20, 0x26, 0x02 }; /* rawSamplesMode = 2 (leave PC mode) */
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("rawSamplesMode=2 exits PC mode and restores TX power",
              lv_pc_active() == 0 && mock_txpower_cur == 0);
    }

    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x20, 0x42, 0x03 }; /* TX power = 3 */
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("TX power write enters PC mode and sets level 3",
              lv_pc_active() == 1 && mock_txpower_cur == 3);
        mock_ms += 10500u;
        check("PC mode auto-releases after >10 s idle and restores TX power",
              lv_pc_active() == 0 && mock_txpower_cur == 0);
    }

    rx_reset(); tx_reset();
    {
        const uint8_t cmd[] = { 0x20, 0x42, 0x02 }; /* TX power = 2 */
        rx_push(cmd, sizeof cmd);
        console_poll();
        check("USB disconnect immediately exits PC mode and restores TX power",
              lv_pc_active() == 1 && mock_txpower_cur == 2);
        mock_usb_configured = 0;
        check("Unplugged USB clears PC mode without waiting 10 s",
              lv_pc_active() == 0 && mock_txpower_cur == 0);
        mock_usb_configured = 1;
    }

    /* 8. Bootloader guard when jog is pressed */
    mock_jog = 1; mock_bootloader_entered = 0; mock_aircr = 0;
    rx_reset(); tx_reset();
    rx_push_str("bootloader\r\n");
    console_poll();
    tx_buf[tx_len] = 0;
    check("bootloader refused while jog pressed",
          mock_bootloader_entered == 0 && mock_aircr == 0 &&
          strstr((const char *)tx_buf, "error: the jog is pressed") != NULL);

    mock_jog = 0;
    rx_reset(); tx_reset();
    rx_push_str("bootloader\r\n");
    console_poll();
    check("bootloader enters and triggers AIRCR reset",
          mock_bootloader_entered == 1 && mock_aircr == 0x05FA0004u);

    printf("\n%s: %d failure(s)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails != 0;
}
