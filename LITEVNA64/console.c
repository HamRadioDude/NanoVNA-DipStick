/*
 * DipStick for the LiteVNA 64: dual-mode USB interface.
 *  - Native LiteVNA-64 / NanoVNA-V2 binary protocol (NanoVNA-Saver, NanoVNA-App, NanoVNA-QT)
 *  - Plain-text DipStick console (help, version, capture, pccal, erase, bootloader, reset)
 *
 * Binary commands start with opcodes 0x00, 0x0D (bare CR), 0x10..0x18, 0x20..0x28.
 * Text commands start with an ASCII letter ('a'..'z' / 'A'..'Z'), so both coexist cleanly.
 *
 * GPL v3 or later, like DipStick and AetherVNA.
 */
#include "aether/hw.h"
#include "board.h"

#ifndef DT_BUILD
#define DT_BUILD "unknown"
#endif

/* ---- LiteVNA-64 / NanoVNA-V2 binary protocol state ---- */
#define V2_CMD_NOP        0x00
#define V2_CMD_INDICATE   0x0D
#define V2_CMD_READ       0x10
#define V2_CMD_READ2      0x11
#define V2_CMD_READ4      0x12
#define V2_CMD_READFIFO   0x18
#define V2_CMD_WRITE      0x20
#define V2_CMD_WRITE2     0x21
#define V2_CMD_WRITE4     0x22
#define V2_CMD_WRITE8     0x23
#define V2_CMD_WRITEFIFO  0x28

#define V2_REG_SWEEP_START     0x00
#define V2_REG_SWEEP_STEP      0x10
#define V2_REG_SWEEP_POINTS    0x20
#define V2_REG_VALS_PER_FREQ   0x22
#define V2_REG_RAW_MODE        0x26
#define V2_REG_VALUES_FIFO     0x30
#define V2_REG_AVERAGE         0x40
#define V2_REG_TX_POWER        0x42
#define V2_REG_VBAT_MV         0x5C
#define V2_REG_SCREENSHOT      0xEE
#define V2_REG_DEVICE_VARIANT  0xF0
#define V2_REG_PROTO_VERSION   0xF1
#define V2_REG_HW_REVISION     0xF2
#define V2_REG_FW_MAJOR        0xF3
#define V2_REG_FW_MINOR        0xF4

#define V2_FREQ_MIN 50000ULL
#define V2_FREQ_MAX 6300000000ULL
#define V2_SCALE    16777216.0f   /* 1 << 24: ~-144 dB floor, safe up to |S| = 100 */

static uint64_t v2_start_hz = 200000000ULL;
static uint64_t v2_step_hz  = 1000000ULL;
static uint16_t v2_points   = 101;
static uint16_t v2_vals_per_freq = 1;
static uint16_t v2_fifo_idx = 0;
static uint16_t v2_val_sub  = 0;
static uint8_t  v2_avg      = 1;
static uint8_t  v2_apply_cal = 1;
static uint8_t  v2_active   = 0;
static uint32_t v2_last_ms  = 0;
static uint8_t  v2_txpower_dirty = 0;
static int      v2_saved_txpower = 0;
static uint8_t  v2_has_last = 0;
static float    v2_last_s11[2] = {1.0f, 0.0f};
static float    v2_last_s21[2] = {0.0f, 0.0f};

static char rx_line[160];
static uint16_t rx_len;

static int streq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }

static void v2_leave_pc_mode(void)
{
    v2_active = 0;
    lv_set_averaging(0);
    if (v2_txpower_dirty) {
        lv_set_txpower(v2_saved_txpower);
        v2_txpower_dirty = 0;
    }
}

int lv_pc_active(void)
{
    if (v2_active && (!usb_configured() || (uint32_t)(lv_ms() - v2_last_ms) > 10000u)) {
        v2_leave_pc_mode();
    }
    return v2_active;
}

static int rx_read_bytes(uint8_t *dst, int n)
{
    uint32_t t0 = lv_ms();
    int got = 0;
    while (got < n) {
        int b = usb_rx_get();
        if (b >= 0) {
            dst[got++] = (uint8_t)b;
            t0 = lv_ms();
        } else if ((uint32_t)(lv_ms() - t0) > 250u) {
            return 0;
        }
    }
    return 1;
}

static int32_t to_q24(float v)
{
    if (v != v) return 0;
    if (v > 100.0f) v = 100.0f;
    if (v < -100.0f) v = -100.0f;
    return (int32_t)(v * V2_SCALE);
}

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t get_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint64_t get_le64(const uint8_t *p)
{
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--) v = (v << 8) | (uint64_t)p[i];
    return v;
}

static uint8_t v2_reg_read8(uint8_t addr)
{
    switch (addr) {
    case V2_REG_DEVICE_VARIANT: return 0x02; /* NanoVNA V2 / LiteVNA family */
    case V2_REG_PROTO_VERSION:  return 0x01;
    case V2_REG_HW_REVISION:    return 0x02; /* hw_version 2.2 -> LiteVNA64 */
    case V2_REG_FW_MAJOR:       return 0x02;
    case V2_REG_FW_MINOR:       return 0x02; /* fw_version 2.2 -> LiteVNA64 */
    case V2_REG_AVERAGE:        return v2_avg;
    default:                    return 0x00;
    }
}

static void v2_handle_read(uint8_t cmd, uint8_t addr)
{
    uint8_t out[4] = {0, 0, 0, 0};
    int len = (cmd == V2_CMD_READ) ? 1 : (cmd == V2_CMD_READ2) ? 2 : 4;
    if (cmd == V2_CMD_READ2 && addr == V2_REG_VBAT_MV) {
        int mv = lv_vbat_mv();
        if (mv < 0) mv = 0;
        put_le16(out, (uint16_t)mv);
    } else if (cmd == V2_CMD_READ) {
        out[0] = v2_reg_read8(addr);
    } else {
        for (int i = 0; i < len; i++) out[i] = v2_reg_read8((uint8_t)(addr + i));
    }
    usb_tx_bytes(out, len);
    con_flush();
}

static void v2_handle_write(uint8_t cmd, uint8_t addr, const uint8_t *val)
{
    if (cmd == V2_CMD_WRITE) {
        uint8_t b = val[0];
        if (addr == V2_REG_RAW_MODE) {
            if (b == 2) {
                v2_leave_pc_mode();
            } else {
                v2_active = 1;
                v2_last_ms = lv_ms();
            }
        } else if (addr == V2_REG_VALUES_FIFO) {
            v2_fifo_idx = 0;
            v2_val_sub = 0;
            v2_has_last = 0;
            v2_active = 1;
            v2_last_ms = lv_ms();
        } else if (addr == V2_REG_AVERAGE) {
            v2_avg = (b >= 1 && b <= 10) ? b : 1;
        } else if (addr == V2_REG_TX_POWER) {
            if (!v2_txpower_dirty) {
                v2_saved_txpower = lv_get_txpower();
                v2_txpower_dirty = 1;
            }
            lv_set_txpower(b & 3);
            v2_active = 1;
            v2_last_ms = lv_ms();
        } else if (addr == V2_REG_SCREENSHOT) {
            /* Minimal valid 1x1 RGB565 response so NanoVNA-Saver never hangs on timeout */
            static const uint8_t tiny[7] = { 1, 0, 1, 0, 16, 0, 0 };
            usb_tx_bytes(tiny, sizeof tiny);
            con_flush();
        }
    } else if (cmd == V2_CMD_WRITE2) {
        uint16_t w = get_le16(val);
        if (addr == V2_REG_SWEEP_POINTS) {
            v2_points = w > 0 ? w : 1;
            v2_active = 1;
            v2_last_ms = lv_ms();
        } else if (addr == V2_REG_VALS_PER_FREQ) {
            v2_vals_per_freq = w > 0 ? w : 1;
        }
    } else if (cmd == V2_CMD_WRITE8) {
        uint64_t q = get_le64(val);
        if (addr == V2_REG_SWEEP_START) {
            if (q < V2_FREQ_MIN) q = V2_FREQ_MIN;
            if (q > V2_FREQ_MAX) q = V2_FREQ_MAX;
            v2_start_hz = q;
            v2_active = 1;
            v2_last_ms = lv_ms();
        } else if (addr == V2_REG_SWEEP_STEP) {
            v2_step_hz = q;
            v2_active = 1;
            v2_last_ms = lv_ms();
        }
    }
}

static void v2_handle_readfifo(uint8_t addr, uint8_t count)
{
    uint8_t pkt[32];
    if (addr != V2_REG_VALUES_FIFO) {
        for (int i = 0; i < 32; i++) pkt[i] = 0;
        for (int k = 0; k < count; k++) usb_tx_bytes(pkt, 32);
        con_flush();
        return;
    }
    v2_active = 1;
    v2_last_ms = lv_ms();
    if (v2_fifo_idx == 0 && v2_val_sub == 0) {
        v2_has_last = 0;
        lv_sweep_begin();
        dipstick_pc_sweep_begin();
    }
    lv_set_averaging(v2_avg);
    for (int k = 0; k < count; k++) {
        uint16_t idx = v2_fifo_idx;
        uint64_t hz = v2_start_hz + (uint64_t)idx * v2_step_hz;
        if (hz < V2_FREQ_MIN) hz = V2_FREQ_MIN;
        if (hz > V2_FREQ_MAX) hz = V2_FREQ_MAX;
        float s11[2] = {0.0f, 0.0f}, s21[2] = {0.0f, 0.0f};
        int ok = lv_measure_s11_s21(hz, &s11[0], &s11[1], &s21[0], &s21[1]);
        for (int retry = 0; ok < 0 && retry < 2; retry++) {
            ok = lv_measure_s11_s21(hz, &s11[0], &s11[1], &s21[0], &s21[1]);
        }
        if (ok >= 0) {
            if (v2_apply_cal) dipstick_pc_apply_cal(hz, s11, s21);
            v2_last_s11[0] = s11[0];
            v2_last_s11[1] = s11[1];
            v2_last_s21[0] = s21[0];
            v2_last_s21[1] = s21[1];
            v2_has_last = 1;
        } else if (v2_has_last) {
            s11[0] = v2_last_s11[0];
            s11[1] = v2_last_s11[1];
            s21[0] = v2_last_s21[0];
            s21[1] = v2_last_s21[1];
        } else {
            /* No valid sample yet in this sweep: emit full reflection, never a fake SWR 1.00 */
            s11[0] = 1.0f;
            s11[1] = 0.0f;
            s21[0] = 0.0f;
            s21[1] = 0.0f;
        }

        put_le32(pkt + 0,  (uint32_t)(1 << 24));          /* fwd_real */
        put_le32(pkt + 4,  0u);                           /* fwd_imag */
        put_le32(pkt + 8,  (uint32_t)to_q24(s11[0]));     /* rev0_real */
        put_le32(pkt + 12, (uint32_t)to_q24(s11[1]));     /* rev0_imag */
        put_le32(pkt + 16, (uint32_t)to_q24(s21[0]));     /* rev1_real */
        put_le32(pkt + 20, (uint32_t)to_q24(s21[1]));     /* rev1_imag */
        put_le16(pkt + 24, idx);                          /* freq_index */
        for (int z = 26; z < 32; z++) pkt[z] = 0;

        usb_tx_bytes(pkt, 32);
        if ((k & 1) || k == count - 1) con_flush();
        v2_last_ms = lv_ms();

        if (++v2_val_sub >= v2_vals_per_freq) {
            v2_val_sub = 0;
            if ((uint32_t)v2_fifo_idx + 1u < (uint32_t)v2_points) v2_fifo_idx++;
        }
    }
    lv_set_averaging(0);
}

/* ---- Plain-text DipStick console ---- */
void console_line(char *line)
{
    while (*line == ' ') line++;
    char *e = line;
    while (*e && *e != ' ') e++;
    char *args = *e ? e + 1 : e;
    *e = 0;
    while (*args == ' ') args++;
    if (!*line) return;
    if (streq(line, "help")) {
        con_puts("version       what is running\r\n"
                 "pccal [on|off] apply DipStick calibration to PC sweeps (NanoVNA-Saver)\r\n"
                 "capture       the screen as text (AetherVNA's host/screenshot.py makes a PNG)\r\n"
                 "erase         forget every DipStick setting and calibration\r\n"
                 "bootloader    restart ready for a firmware file\r\n"
                 "reset         restart\r\n");
    }
    else if (streq(line, "version")) con_puts("DipStick for LiteVNA 64 " DT_BUILD " " __DATE__ " " __TIME__ " (hardware layer: AetherVNA)\r\n");
    else if (streq(line, "pccal")) {
        if (streq(args, "on") || streq(args, "1")) v2_apply_cal = 1;
        else if (streq(args, "off") || streq(args, "0")) v2_apply_cal = 0;
        con_puts(v2_apply_cal ? "pccal: on (calibrated)\r\n" : "pccal: off (raw)\r\n");
    }
    else if (streq(line, "capture")) dipstick_screenshot();
    else if (streq(line, "erase")) { dipstick_erase_all(); con_puts("erased; restart to begin afresh\r\n"); }
    else if (streq(line, "bootloader") || streq(line, "reset")) {
        if (jog_pressed()) { con_puts("error: the jog is pressed; a reset now would start the ROM bootloader\r\n"); return; }
        if (streq(line, "bootloader")) { con_puts("entering bootloader\r\n"); enter_bootloader(); }
        con_flush(); SCB_AIRCR = 0x05FA0004;
    }
#ifdef LV_INFO_ONLY
    else if (streq(line, "dump")) {
        uint32_t v[2] = {0, 0};
        for (int i = 0; i < 2; i++) {
            while (*args == ' ') args++;
            for (; *args && *args != ' '; args++) {
                char c = *args; uint32_t d = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'a' && c <= 'f' ? (uint32_t)(c - 'a' + 10) : c >= 'A' && c <= 'F' ? (uint32_t)(c - 'A' + 10) : 0;
                v[i] = (v[i] << 4) | d;
            }
        }
        uint32_t a = v[0], end = v[0] + v[1];
        int in_flash = a >= 0x08000000u && end <= 0x08100000u && end >= a, in_ob = a >= 0x1FFFF800u && end <= 0x1FFFF830u && end >= a;
        if (!in_flash && !in_ob) { con_puts("error: outside the flash and the option bytes\r\n"); return; }
        static const char hex[] = "0123456789abcdef";
        while (a < end) {
            char out[70]; int n = 0;
            for (int i = 0; i < 32 && a < end; i++, a++) { uint8_t b = *(volatile uint8_t *)a; out[n++] = hex[b >> 4]; out[n++] = hex[b & 15]; }
            out[n++] = '\r'; out[n++] = '\n'; out[n] = 0;
            con_puts(out); con_flush(); wdt_feed();
        }
        con_puts("end\r\n");
    }
#endif
    else { con_puts(line); con_puts("?\r\n"); }
}

/* ---- Dual-mode USB dispatcher called from main loop ---- */
void console_poll(void)
{
    for (int budget = 0; budget < 32 && usb_rx_avail() > 0; budget++) {
        int b = usb_rx_get();
        if (b < 0) break;
        uint8_t c = (uint8_t)b;

        if (rx_len > 0) {
            if (c == '\r' || c == '\n') {
                rx_line[rx_len] = 0;
                rx_len = 0;
                console_line(rx_line);
                con_puts("ch> ");
                con_flush();
                break;
            }
            if (rx_len < sizeof rx_line - 1) rx_line[rx_len++] = (char)c;
            continue;
        }

        /* Idle (rx_len == 0): dispatch V2 binary commands or start a text command */
        if (c == V2_CMD_NOP) {
            continue;
        } else if (c == V2_CMD_INDICATE) {
            uint8_t reply = '2';
            usb_tx_bytes(&reply, 1);
            con_flush();
        } else if (c == V2_CMD_READ || c == V2_CMD_READ2 || c == V2_CMD_READ4) {
            uint8_t addr = 0;
            if (rx_read_bytes(&addr, 1)) v2_handle_read(c, addr);
        } else if (c == V2_CMD_READFIFO) {
            uint8_t hdr[2] = {0};
            if (rx_read_bytes(hdr, 2)) v2_handle_readfifo(hdr[0], hdr[1]);
            break; /* yield to main loop after a sweep chunk */
        } else if (c == V2_CMD_WRITE || c == V2_CMD_WRITE2 || c == V2_CMD_WRITE4 || c == V2_CMD_WRITE8) {
            uint8_t buf[9] = {0};
            int n = (c == V2_CMD_WRITE) ? 1 : (c == V2_CMD_WRITE2) ? 2 : (c == V2_CMD_WRITE4) ? 4 : 8;
            if (rx_read_bytes(buf, 1 + n)) v2_handle_write(c, buf[0], buf + 1);
        } else if (c == V2_CMD_WRITEFIFO) {
            uint8_t hdr[2] = {0};
            if (rx_read_bytes(hdr, 2)) {
                uint8_t dump = 0;
                for (int i = 0; i < hdr[1]; i++) if (!rx_read_bytes(&dump, 1)) break;
            }
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            rx_line[rx_len++] = (char)c;
        }
        /* ignore stray LF or unknown bytes */
    }
}
