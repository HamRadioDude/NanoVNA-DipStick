# DipStick Lite 1.0 — Proposal & Engineering Specification (Draft)

> **Status:** Proposal for maintainer and community feedback (documentation only — no firmware, Makefile, or build changes are included in this PR).
> **Target hardware:** 2.8" NanoVNA-H (`STM32F072xB`, Cortex-M0, 96 KB firmware flash `flash0`, 32 KB storage `flash7`, 16 KB RAM, 320x240 display).
> **Related:** [Discussion #371](https://github.com/HamRadioDude/NanoVNA-DipStick/discussions/371) (optional Lite variants and Choke Check), issue [#147](https://github.com/HamRadioDude/NanoVNA-DipStick/issues/147) (storage layout).

---

## 1. Purpose and Guiding Constraints

Following [Discussion #371](https://github.com/HamRadioDude/NanoVNA-DipStick/discussions/371#discussioncomment-20655550), this document outlines what a **DipStick Lite 1.0** milestone could look like on top of the released **Lite 0.18** line, with measured STM32F072 flash/RAM costs and explicit trade-offs so design choices can be reviewed before any code is proposed.

Core constraints honored throughout this proposal:

1. **Standard Lite remains the single primary build everyone is pointed to.** New users should never have to decode a wall of firmware variants. Any optional build sits clearly below the standard file in release notes and installers, marked for users who specifically want it.
2. **Optional builds are strictly off by default and leave existing builds untouched.** Any new build option (such as `CHOKE=1` / `DT_LITE_CHOKE`, following `SMITH=1` / `DT_LITE_SMITH`) must produce **byte-identical** Standard Lite, Smith Lite, and H4 binaries when left off.
3. **Optional builds pay their own flash budget.** Standard Lite has no room for large new screens alongside SD card support. Just as `SMITH=1` drops FatFs / SD card support (while keeping `sd_card_to_spi_mode()` so an inserted card cannot corrupt SPI, per `#180`), a Choke Check or PORT 2 variant drops SD card support to fit comfortably inside 96 KB.
4. **Zero stored flash format changes before `#147`.** Existing user calibrations and settings in `flash7` (32 KB) survive upgrading and switching between Lite builds unchanged.

---

## 2. Current Baseline (Lite 0.18 + Queued Work)

### Already Shipped in Lite 0.18 (`lite-0.18`)
Several items originally planned for Lite 1.0 have already landed and shipped in **Lite 0.18** (`32b749a` on `lite018-test5`):

- **Lite font subset (`#142`):** `dtl_fonts.c` / `tools/dtlfont.py` (13,325 B vs. full H4 fonts).
- **Custom range:** RAM + slot-4 persisted start/end band (`BANDS → Custom`), plus `23cm` / `ADS-B` coverage (`#281`).
- **USB PC-scan auto-resume (`#279` / `#174`):** key/tap resume plus idle and port-close auto-resume.
- **Stability & measurement fixes:** serial `PA10` pull-up (`#186`), `spi_buffer` word alignment and frequency-domain slot load (`#309` / `#218`), Smith build SD-to-SPI startup (`#180`), Antenna Check jog target (`#313`), `NO DIP` guard at SWR >= 10 (`#326`), majority-vote `No load` (`#170`), uncalibrated Tune `NO CAL`, and Windows kit reliability fixes (`#288`, `#308`).

Measured **Lite 0.18** baseline sizes (`arm-none-eabi-gcc` 13.2.1, matching CI):

| Lite 0.18 Build | Flash Used | Flash Free (of 98,304 B) | Fixed RAM Used | RAM Free (of 16,384 B) |
|---|--:|--:|--:|--:|
| **Standard** (`TARGET=F072`, with SD) | 91,680 B | 6,624 B | 14,840 B | 1,544 B |
| **Smith** (`TARGET=F072 SMITH=1`, no SD) | 86,664 B | 11,640 B | 15,048 B | 1,336 B |

### Queued PRs Waiting on Lite 0.18 → `main`
Once Lite 0.18 is merged onto `main`, the following size, speed, and tooling PRs are already open for review:

- **#141** — Link-time optimization (LTO) for DipStick's own code.
- **#143** — Analyzer writes results straight out; spike repair keeps marks on stack.
- **#144** — Dip and bandwidth without `sqrt` per point; Tune sweeps once per frequency.
- **#145** — Fixed 12 kHz IF table in flash; DSP ISR without soft-float.
- **#271** — Build size tracking (`tools/size_report.sh`, `doc/SIZES.md`, CI delta).

Any flash/RAM recovered by `#141`–`#145` increases safety margins further without changing user-facing features.

---

## 3. Proposed Build Options for Lite 1.0

To balance capability with a short, approachable download list, this proposal presents **Standard Lite** as the default primary build, with **off-by-default** optional builds underneath it:

| Build | Makefile Flag | SD Card | Primary Audience & Added Capabilities |
|---|---|---|---|
| **Standard Lite** *(default)* | *(none)* | Kept | Primary build everyone is pointed to. Everyday S11 field tools: Antenna Check, Tune Mode, SWR Chart, HF Overview, Cable Check, Coax Test, Custom range, USB PC link. Unchanged by optional flags. |
| **Smith Lite** *(existing optional)* | `SMITH=1` | Dropped (`sd_card_to_spi_mode` kept) | Everything in Standard (minus SD) plus **Smith Chart**. Unchanged unless maintainer opts to bundle Choke Check. |
| **Choke Check Lite** *(proposed optional)* | `CHOKE=1` | Dropped (`sd_card_to_spi_mode` kept) | Everything in Standard (minus SD) plus full **PORT 2 Choke Check** (live `\|Z\|`, `R + jX`, resistive/reactive verdict, peak, `>1 kΩ` span, `\|Z\|` graph, HF / HF+6m / VHF-UHF spans, band table, RAM-only fixture ZERO + optional ISOLN). |
| **Lab Lite** *(optional / for discussion)* | `LAB=1` | Dropped (`sd_card_to_spi_mode` kept) | Bench-focused PORT 1 + PORT 2 toolkit: Smith Chart, full Choke Check, saved THRU cal, **Loss / Gain**, **Filter Check**, and rough "Everything" cal — trading away huge-digit font, HF Overview, and Coax Test for >12 KB flash headroom. |

> **Note on file count:** Keeping release artifacts minimal is a key concern from Discussion #371. One option is to ship only **Standard** as the main file, with **Smith** and **Choke** clearly listed underneath as optional downloads (3 files total) — or even evaluate whether `SMITH=1 CHOKE=1` could serve advanced users in a single optional file, leaving `LAB=1` as build-from-source or deferred. See Section 8 for open questions.

### What Stays H4-Only and Why

| H4 (DT-2.0 / 2.01) Feature | Reason It Stays H4-Only |
|---|---|
| Two-part flash split around stock slot 0 (`.dfu` / `.hex`) | F303 has 256 KB flash; F072 has 128 KB total (96 KB `flash0` + 32 KB `flash7` at `0x08018000`) with no spare flash above calibration storage. |
| Display list, CCM RAM rendering, multi-font cards, themes | F072 has 16 KB RAM total (~1.5 KB free), so Lite draws directly to the LCD in portrait mode. |
| Saved Results and Compare (`DT_RESULTS_ADDR`) | `flash7` is 100% allocated to 5 × 6 KB cal slots + 2 KB config (`DT_RESULTS_SIZE = 0`). |
| 201-point sweeps | F072 stays at 101 points due to 16 KB RAM and 6 KB calibration slots. |
| Built-in help pages and starter calibrations | Multi-KB read-only data does not fit inside 96 KB alongside active measurement screens. |

---

## 4. PORT 2 (S21) on the 2.8" NanoVNA-H

### Hardware & Firmware Readiness
The 2.8" NanoVNA-H hardware already includes a working CH1 / PORT 2 receiver:

- `get_sweep_mask()` in `main.c` already sweeps both CH0 and CH1 (`SWEEP_CH0_MEASURE | SWEEP_CH1_MEASURE`), populating `measured[1][0..100][0..1]`.
- `properties_t` in every existing 6 KB F072 calibration slot already reserves all five error-term arrays (`CAL_LOAD`, `CAL_OPEN`, `CAL_SHORT`, `CAL_THRU`, `CAL_ISOLN`).
- `eterm_calc_et()` and `apply_CH1_error_term()` are already compiled into `main.c`.

Enabling PORT 2 screens on Lite therefore requires **zero flash-format changes** and **zero extra sweep-buffer RAM**.

### Choke Check Design (`CHOKE=1`, Full Screen)
Built around the same physics and rating scale as H4 DT-2.0 / DT-2.01:

- **Series-thru model:** Common-mode choke wired in series between PORT 1 and PORT 2 center pins (through the coax shield). In the 100 Ω loop, `S21 = 100 / (100 + Z)`, so `Z = 100 * (1/S21 - 1)`.
- **Rating scale:** Matches H4 DT-2.0 / DT-2.01 dB thresholds: 33 dB (5★), 30 dB / ~3 kΩ (4★), 25 dB (3★), 20 dB (2★), 10 dB (1★).
- **In-session RAM-only fixture ZERO (+ optional ISOLN):**
  - Clip leads / test jigs add electrical delay that rotates S21 phase and turns real resistance `R` into apparent reactance `X`, so a barrel-connector THRU saved in flash is wrong for clip leads.
  - Joining the leads captures `CAL_THRU` into RAM (`current_props`), and optional `ISOLN` with leads apart improves high-impedance (>3 kΩ) accuracy where port-to-port leakage matters.
  - Never calls `caldata_save()`; leaving Choke Check reloads the user's saved band calibration (or clears `cal_status` if uncalibrated).
  - Open/broken leads are rejected below `|S21| < 0.01` raw on most points — avoiding false rejection on low-output units (issue `#45`, where a valid zero can read ~0.09 raw) while still catching disconnected leads (~0.0003 raw).
- **UI & spans:**
  - Live `|Z|` readout, verdict + stars, `R + jX` with `RESISTIVE` / `REACTIVE` indicator, peak `|Z|` and frequency, frequency span staying `>1 kΩ`, live `|Z|` curve (0–5 kΩ with 1 kΩ grid line), jog/tap marker, per-band table toggle (`TABLE` / `GRAPH`), and three spans (`HF` 1.8–30 MHz, `HF+6m` 1.8–54 MHz, `VHF/UHF` 50–450 MHz).
  - Straight-thru warning if no attenuation (`> -1 dB` across the span) is detected.
  - Clean interaction with Lite 0.18's USB PC-scan auto-resume (`l_resume()`).

### Optional Bench Screens (`LAB=1`, If Desired Later)
If a bench-oriented `LAB=1` build is ever pursued:

- **Saved THRU step in calibration slots:** Optional fourth step (`THRU`, saving `CALSTAT_ET` into existing slots with no format change, plus extending `dt_cal_repair()` to `ET`).
- **Loss / Gain:** S21 dB curve (band + wide), marker, min loss, clamping readings below −60 dB to `LOSS, AT LEAST 60 dB`.
- **Filter Check:** Wide + edge sweep classifying BP / LP / HP / notch filters, 3 dB edges, and harmonic checks.

---

## 5. Measured Flash and RAM Budgets

### Hard Limits and Target Safety Margins
- **Flash (`flash0`):** 98,304 B hard limit — target **>= 2,000 B free** (<= 96,304 B).
- **Fixed RAM (`ram0`):** 16,384 B hard limit — target **>= 1,000 B free** (<= 15,384 B).

### Standalone Measured Feature Costs (GCC 13.2.1 / CI Toolchain)
Every delta below was measured with `arm-none-eabi-gcc` 13.2.1 against `origin/main` (`7c33ff7`, pre-0.18 baseline: 91,632 B flash, 14,792 B RAM) via `arm-none-eabi-size` and `tools/check_lite.sh`:

| Feature / Change | Standalone Flash Delta | Standalone RAM Delta | Notes |
|---|--:|--:|---|
| Drop SD card (`#undef __USE_SD_CARD__`) | −7,412 B | −8 B | Freed on `SMITH=1`, `CHOKE=1`, `LAB=1`; `sd_card_to_spi_mode()` adds ~120 B |
| Smith Chart (`SMITH=1` vs. no-SD) | +2,260 B | +216 B | Already in Lite 0.18 (`86,664 B` total) |
| Choke Check — Full screen (Design B, PORT 2) | +3,796 B | 0 B | +3,712 B / +8 B when combined with Smith |
| Choke Check — Minimal HF list (Design M, reference) | +1,932 B | +40 B | Reference only; not proposed for Standard |
| Saved THRU + Loss / Gain + Filter Check (combined) | +3,816 B | +48 B | Shared `dt_s21_*` saves 292 B vs. sum |
| "Everything" rough cal (1.5–1000 MHz, 10 MHz step) | +40 B | 0 B | Bench convenience (`ROUGH` indicator) |
| USB `capture` timeout + thread/mutex hardening (H3–H6) | +184 B | +8 B | Includes `#198` bounded write timeout |
| Drop huge-digit font (Lab trade-off only) | −4,396 B | 0 B | Falls back to big font |
| Drop Coax Test (Lab trade-off only) | −3,752 B | −448 B | Keeps Cable Check |
| Drop HF Overview (Lab trade-off only) | −1,436 B | 0 B | Bench users use band/wide sweeps |

### Projected & Prototype-Measured Build Totals
Starting from the **measured Lite 0.18 baseline** (`91,680 B` flash / `14,840 B` RAM with SD; `86,664 B` flash / `15,048 B` RAM for Smith without SD):

| Build | Estimated / Measured Flash | Free Flash | Estimated / Measured RAM | Free RAM | Margin Check |
|---|--:|--:|--:|--:|---|
| **Standard Lite** (Lite 0.18, with SD — unchanged) | 91,680 B *(measured)* | 6,624 B | 14,840 B *(measured)* | 1,544 B | Pass |
| **Smith Lite** (`SMITH=1`, Lite 0.18, no SD — unchanged) | 86,664 B *(measured)* | 11,640 B | 15,048 B *(measured)* | 1,336 B | Pass |
| **Choke Check Lite** (`CHOKE=1`, no SD, full screen) | ~88,200 B *(est. from 0.18 + delta)* | ~10,100 B | ~14,840 B | ~1,544 B | Pass (~5× margin) |
| **Smith + Choke combined** (`SMITH=1 CHOKE=1`, no SD) | ~90,400 B *(est. from 0.18 + delta)* | ~7,900 B | ~15,056 B | ~1,328 B | Pass (~4× margin) |
| **Lab Lite** (`LAB=1` proto: Smith + Choke + THRU + Loss/Gain + Filter, no SD/Huge/Coax/HF) | 85,840 B *(proto measured)* | 12,464 B | 14,656 B *(proto measured)* | 1,728 B | Pass (~6× margin) |

All builds stay well inside the 2,000 B flash and 1,000 B RAM margins, with room left for `DT_DEBUG=1` (~1,792 B flash) on diagnostic builds.

---

## 6. Remaining Stability & Polish Items for Lite 1.0

With `#174`, `#180` (SD-to-SPI), `#186` (PA10 pull-up), `#170`, and `#218` (`spi_buffer` alignment) already addressed in Lite 0.18, the remaining reliability and polish items to track for Lite 1.0 are:

- **`#198` USB `capture` hang & shell/thread hardening (+184 B flash, +8 B RAM measured):**
  - Add bounded write timeout (`chnWriteTimeout`) on Lite's USB shell output path so an unread host endpoint during `capture` cannot hang Thread1 indefinitely.
  - Restrict `CMD_RUN_IN_UI` mutex bypass on Lite to `touch` / `release` only; move `vbat` to `CMD_WAIT_MUTEX` (preventing concurrent ADC watchdog stalls); guard `osalThreadEnqueueTimeoutS` / `osalThreadDequeueNextI` with `osalSysLock()` / `osalSysUnlock()`.
- **`#268` Intermittent boot freeze with "Power on: last band":** reproduce with `DT_DEBUG=1` (`dtstack` / `dtlog`) and add bounded F072 I2C timeouts if implicated.
- **Minor UI / Coax Test polish:** `#184` (list paging on lists slightly over one page), `#215` (Coax Test units), `#212` (Coax Test sporadic length reading).
- **Storage rework alignment (`#147`):** defer any flash layout change until `#147` lands; once `#147` is ready, Lite can adopt unified calibration metadata, safe stock-firmware import, and flexible 5-slot allocation.

---

## 7. Verification & Release Criteria (When Code PRs Are Submitted)

Any implementation PR following this spec will meet all of the following gates before review/release:

1. **Byte-identical check:** Building with optional flags OFF produces byte-identical `H.bin` (Standard), `H-smith.bin` (`SMITH=1`), and `H4.bin` / `H4.dfu` (with fixed `SOURCE_DATE_EPOCH`).
2. **Font & printf safety:** `python3 tools/dtlfont.py` exits with zero diff (no extra font bloat in Standard/Smith), and `tools/check_argf.py` passes on every build option (`""`, `SMITH=1`, `CHOKE=1`).
3. **Symbol contract & limits:** `tools/check_lite.sh` reports 0 symbol issues, word-aligned `spi_buffer`, and >= 2,000 B flash / >= 1,000 B RAM free.
4. **Automated simulator & unit tests:** `tools/host_tests.sh` and `dtl_sim` pass with ASan/UBSan — Standard matches `lite_golden.txt` unchanged, while `-DDT_LITE_CHOKE` exercises a PORT 2 fixture model (lead delay, parallel-RLC ferrite choke, resistor, leakage, weak-unit `#45` signal, ISOLN, all 3 spans, straight-thru, cal restore on exit, and USB `scan` resume).
5. **Hardware testing (`RELEASING.md`):** Pre-release test build verified on at least two real 2.8" NanoVNA-H units using clean power-cycle reads, comparing Choke Check `|Z|` / dB against stock NanoVNA-D (and H4 DT-2.01) on a real HF common-mode choke.

---

## 8. Open Questions for Maintainer Feedback

1. **Build & download matrix:** Should Lite 1.0 ship **Standard** as the primary file with **Smith** and **Choke** listed below it as separate optional files (`SMITH=1`, `CHOKE=1`), or would you prefer **one** optional no-SD file combining Smith + Choke (`SMITH=1 CHOKE=1`, ~7.9 KB flash free) to keep the release list to two files?
2. **Scope of PORT 2 on Lite:** Should Lite 1.0 stop at **Choke Check** (`CHOKE=1`, RAM-only ZERO, no THRU cal UX changes), or is there appetite for a bench **`LAB=1`** build (Loss / Gain + Filter Check + saved THRU, dropping huge font / Coax Test / HF Overview)?
3. **Target branch & sequencing:** Should the first implementation PR (`CHOKE=1`, off by default, byte-identical Standard/Smith/H4) wait until Lite 0.18 merges to `main` (and `#141`/`#143`–`#145`/`#271` are reviewed), or target `lite018-test5` first?
4. **Versioning & About string:** Are `Lite 1.0` / `Lite 1.0-smith` / `Lite 1.0-choke` (or `Lite 0.19-choke` / `Lite 0.18-choke` if shipped earlier) the right naming conventions?
