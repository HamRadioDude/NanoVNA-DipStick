# DTAPI reference

DTAPI is the optional, versioned text interface for the DipStick H4 firmware.
It is enabled when building with `make TARGET=F303 DTAPI=1` and is exposed by
the `dtapi` shell command over the configured serial connection (USART1 or USB
on supported H4 builds). The firmware's shell handles command framing; each
request below is shown as a shell command, without a trailing newline.

The protocol version is `DTAPI/1`. Replies are ASCII and use CRLF line endings;
successful query/measurement replies end with `END`. A successful `status`
update is silent, while errors are returned as `DTAPI/1 ERR ...` records.
Frequencies are in Hz. Numeric measurement values are sent as scaled integers
rather than floating-point strings; the scale is listed with the corresponding
record below. Use `dtapi caps` to discover the bands, modes, regions, and
advanced tools available in the running build.

The binary SD file-transfer service is a separate, optional feature enabled
only for H4/F303 builds with both `DTAPI=1` and `SD_ASSETS=1`; it is not present
in every released firmware image. Its complete frame contract and build
requirements are described in [SD file transfer](#sd-file-transfer).

The combined H4 development configuration used for the ESP32 companion is:

```sh
make TARGET=F303 DTAPI=1 SD_ASSETS=1 SD_SPI_OVERCLOCK=1 DT_STARTERS=0
```

It produces the two-part `build/H4.dfu` image. After entering USB DFU mode
(`reset dfu` on the running unit's USB serial port, or Settings → Firmware
update pressed twice), flash it with:

```sh
make TARGET=F303 DTAPI=1 SD_ASSETS=1 SD_SPI_OVERCLOCK=1 DT_STARTERS=0 flash
```

`DT_STARTERS=0` omits built-in starter calibrations, so copy `STARTERS.DAT` to
`DIPSTICK/DATA/` on the SD card or calibrate ranges manually. The SD SPI
overclock runs at 36 MHz and may not work reliably with every card or board.
For backup and recovery instructions, see the
[H4 installation guide](../README.md#install).

## Commands

### Capabilities

```text
dtapi caps
```

Returns the current band, region and mode, target frequency, calibration
state, supported feature names, band definitions, mode and region names, and
the names of Advanced tools. Records start with `N` (component name), `S`
(current state), `F` (feature), `B` (band), `M` (mode), `R` (region), or `A`
(Advanced item). Band indexes and mode indexes are build-specific; use the
records returned by this command instead of assuming a fixed list.

### Companion status update

```text
dtapi status <wifi-mode> <rssi-percent> <idle|busy> <source>
```

This command stores an ESP32 companion's latest status in the H4 firmware; it
is not a query. Wi-Fi mode is `OFF`, `STA`, `AP`, `AP+STA`, or `unknown`. RSSI
is an integer percentage from 0 to 100 in steps of 20. Use `idle none` when
the serial link is idle, or `busy webgui`, `busy tcp`, or `busy usb` while a
companion operation is using it. Send status updates at least every 30 seconds,
including while idle: after 30 seconds without an update the Wi-Fi indicator
changes to a red crossed icon, and the old status is no longer returned as
current. A fresh update restores the reported state.

```text
dtapi status AP+STA 80 busy webgui
```

The command returns no reply when accepted and `DTAPI/1 ERR ARG` if a field is
invalid.

### Configuration

```text
dtapi config
dtapi config set <setting> <value>
```

The first form reads settings supported by this build. The second writes one
setting and returns the resulting value. Available setting names are
`theme`, `brightness`, `screen`, `jog`, `reference`, `region`, `generator`,
`connection`, and `serial_speed`. A build may omit settings that its hardware
does not support. Values are unsigned decimal integers; check `dtapi config`
for the current values. Brightness, when available, is 0–100; `screen`, `jog`,
`generator`, and `connection` are 0 or 1; `reference` is 50 or 75 ohms;
`region` uses the region indexes from `caps`. Serial speed, when available,
must be one of 38400, 57600, 115200, 230400, 460800, or 921600.

```text
dtapi config
dtapi config set reference 75
```

An unsupported setting or out-of-range value returns `DTAPI/1 ERR RANGE`.
`theme` selects a built-in theme index; `screen` changes screen orientation;
`jog` reverses jog direction; `generator` selects the synthesizer band mode;
and `connection` enables/disables the connection mode. The configuration
query is authoritative for values supported by the current build.

### Band, region, and mode selection

```text
dtapi select <band-index> <region-index> <mode-index>
```

Selects a band and its tuning mode. The band and mode indexes come from
`caps`; the region index is 1, 2, or 3 (R1, R2, or R3). Mode 0 is the whole
band; other names are listed by `caps`. A mode that is not valid for the
selected band returns `DTAPI/1 ERR RANGE`.

```text
dtapi select 0 1 0
```

### Sweep data and charts

```text
dtapi scan <start-Hz> <stop-Hz> <points>
dtapi chart <swr|smith|rx|loss> <start-Hz> <stop-Hz> <points>
```

`scan` measures a calibrated reflection sweep. `chart` returns the same
sweep data with a chart-specific summary; `loss` uses the transmission
measurement path. Start and stop are inclusive. There must be 2–201 points,
the stop must be greater than the start, and the interval must be wide enough
for strictly increasing point frequencies. Limits also depend on the
hardware's frequency range.

```text
dtapi scan 14000000 14400000 101
dtapi chart smith 14000000 14400000 101
```

For `scan` and the `swr`, `smith`, and `rx` charts, `S` describes point count,
calibration slot/state, result flags, and sweep bounds; `A` contains summary
values; and each `P` row contains point index, frequency, SWR × 100, reflection
coefficient real/imaginary parts × 10000, and resistance/reactance × 10 ohms.
`chart loss` returns `P` rows with point index, frequency, and loss in dB ×
100. `ERR ARG` means malformed arguments, `ERR RANGE` means a value is outside
the accepted range, `ERR STATE` means the operation cannot run in the current
state, and `ERR NO_RESULT` means a usable sweep/result was not produced.

### Filter and choke tools

```text
dtapi filter <start-Hz> <stop-Hz> <points>
dtapi choke
```

`filter` measures and analyzes a transmission sweep. Its `F` row reports the
filter classification, peak loss in dB × 100, peak and notch frequencies, and
band edges; `P` rows contain frequency and loss in dB × 100. `choke` runs the
multi-band choke check and returns one `P` row per band with band name,
validity, signed loss/SWR value × 100, and impedance in ohms.

```text
dtapi filter 1000000 30000000 201
dtapi choke
```

### Single-frequency tuning

```text
dtapi tune <frequency-Hz>
```

Measures SWR and impedance at the requested frequency and returns the
calibration slot/state, SWR × 100, and resistance/reactance × 10 ohms.

```text
dtapi tune 14074000
```

### Calibration

```text
dtapi cal status
dtapi cal begin <range-index>
dtapi cal open
dtapi cal short
dtapi cal load
dtapi cal abort
```

`status` reports the current calibration flags, range, step, warning,
completion/active state, and frequency bounds. `begin` starts a calibration
range (valid indexes are 0 through 3); `open`, `short`, and `load` collect the
current step in order. `abort` cancels calibration. Collection commands may
take time while the unit measures.

```text
dtapi cal begin 0
dtapi cal open
dtapi cal short
dtapi cal load
dtapi cal status
```

### Cable and coax

```text
dtapi cable
dtapi coax open
dtapi coax short
```

`cable` runs the cable measurement and returns summary flags, delay in
picoseconds, measurement bounds, low/high-end loss in dB × 100, and `L` rows
of frequency and loss in dB × 100. `coax open` starts the open-end measurement;
`coax short` follows it and returns estimated characteristic impedance in
ohms and cable details. Run the two coax commands in order.

```text
dtapi cable
dtapi coax open
dtapi coax short
```

### Saved results

```text
dtapi results list
dtapi results save
dtapi results get <sequence>
dtapi results delete <sequence>
```

`list` returns saved-result summaries. `save` stores the current valid
measurement and returns its storage index and sequence number. `get` looks up
by sequence number and includes the stored SWR curve; `delete` removes by
sequence number. The `S` row includes index, sequence, band, SWR × 100, dip
frequency, result bounds, and curve point count; curve `C` rows contain point
index and SWR × 100.

```text
dtapi results list
dtapi results save
dtapi results get 1
dtapi results delete 1
```

An unknown sequence returns `DTAPI/1 ERR NOT_FOUND`. `ERR INTERNAL` is used
when a cable operation reports an internal failure.

## SD file transfer

The binary file service is available only in the H4 build made with
`make TARGET=F303 DTAPI=1 SD_ASSETS=1`. In that build, `dtapi caps` adds the
`files` feature to its `F` record. From the ordinary shell, send `dtapi file`
and wait for the binary ready frame before sending file-protocol frames. The
service consumes the serial stream directly: there is no shell echo, prompt,
or text record while the session is active. The shell prompt returns after a
valid `ABORT` or 30 seconds without input; a timed-out upload is discarded.
File operations run on the serialized H4 command/UI thread, so the UI pauses
while this mode is active and SD access does not overlap UI operations.

### Frame format

Each wire frame is `COBS(decoded-frame) || 0x00`. The decoded frame has these
fields, all multi-byte integers little-endian:

| Field | Bytes | Meaning |
|---|---:|---|
| Operation | 1 | Request or response type from the table below |
| Sequence | 2 | Request/block identifier; increments modulo 65,536 where specified |
| Offset | 4 | File byte offset, directory entry index, or operation-specific size |
| Payload length | 2 | Number of payload bytes that follow |
| Payload | 0–128 | Operation-specific bytes; may contain zeroes |
| CRC16 | 2 | CRC over the operation through the last payload byte; transmitted low byte first |

CRC is CRC-16/CCITT-FALSE (`init=0xFFFF`, `poly=0x1021`, no reflection,
`xorout=0`). COBS applies to the header, payload, and CRC together; the final
zero is the frame delimiter and is not included in the CRC. The payload limit
is 128 bytes, the largest encoded frame is 140 bytes before the delimiter
(141 bytes on the wire), and the receiver rejects longer frames.

| Value | Operation |
|---:|---|
| `0x01` | `LIST` |
| `0x02` | `STAT` |
| `0x03` | `GET` |
| `0x04` | `PUT_BEGIN` |
| `0x05` | `PUT_DATA` |
| `0x06` | `PUT_END` |
| `0x07` | `ABORT` |
| `0x08` | `DELETE` |
| `0x09` | `MKDIR` |
| `0x80` | `ACK` |
| `0x81` | `NAK` |
| `0x82` | `DATA` |

Entering `dtapi file` produces `ACK`, sequence 0, offset 0, empty payload. A
successful control-operation `ACK` has an empty payload unless the operation
below defines metadata. A `NAK` has one payload byte containing the error code:

| Code | Meaning |
|---:|---|
| 0 | `OK` (used in the `GET` metadata payload) |
| 1 | Invalid argument or frame |
| 2 | CRC failure |
| 3 | Invalid size or out-of-range offset |
| 4 | Wrong sequence or offset |
| 5 | Invalid or missing path |
| 6 | Target already exists or overwrite was not allowed |
| 7 | Busy or staging-name collision |
| 8 | SD I/O or finalization failure |
| 9 | No active upload/session state |
| 10 | Timeout |
| 11 | Value exceeds a protocol/filesystem limit |
| 12 | Path names a directory where a file is required |

For `DATA` replies, the receiver must acknowledge each block with an `ACK`
whose sequence and offset exactly match that `DATA` frame and whose payload is
empty. A matching `NAK` requests retransmission. The sender transmits a block
up to three times, waiting two seconds for each acknowledgment. An invalid
CRC is never processed as file data; the receiver returns `NAK` with code 2.
An invalid COBS frame, oversized frame, bad path, wrong order, or size mismatch
also returns a defined `NAK`. A request with an untrusted/corrupt header uses
sequence and offset zero in its error reply. Sequence numbers wrap at 16 bits;
offsets are authoritative for file data. The protocol checks each frame and
the final uploaded length; it does not calculate a whole-file checksum.

### Paths and operations

Paths are relative to the SD root and are sent as raw FatFs `TCHAR` bytes
(ASCII paths are the portable choice; this build does not promise UTF-8 path
conversion). A path is at most 126 bytes. Absolute paths, empty path
components, `.`/`..` components, backslashes, colons, control bytes, and the
reserved root names `DTAPhhhh.TMP` / `DTAPhhhh.BAK` are rejected. The configured
FatFs long-name limit is 22 characters. For `LIST`, an empty payload selects
the root directory.

| Request | Request fields | Response |
|---|---|---|
| `LIST` | Payload is a directory path (empty for root); offset is the first entry index; sequence may be any value. | One `DATA` per entry: offset is the entry index; payload is attributes (1 byte), size (4-byte LE), then the entry name. Acknowledge each entry. Completion is an empty `ACK` with the request sequence and offset equal to the next entry index. |
| `STAT` | Payload is a non-empty path; offset must be zero. | `ACK` with request sequence, offset zero, and payload `[attributes:1][size:u32le]`. |
| `GET` | Payload is a file path; offset is the first byte to read. | Initial `ACK` has request sequence, offset equal to total file size, and payload `[0]`. Then `DATA` frames contain at most 128 file bytes, with offset equal to the first byte in that block and sequence starting at request sequence + 1. After the last block is acknowledged, completion is an empty `ACK` at EOF with the next sequence. Starting at EOF returns metadata and an empty completion ACK without data. |
| `DELETE` | Sequence must be 1; offset must be zero; payload is a non-empty file path. | Empty `ACK` echoes the request sequence and offset after deletion. Directories are not deleted; a directory path returns `NAK` code 12. |
| `MKDIR` | Sequence must be 1; offset must be zero; payload is a non-empty directory path. Its parent directory must already exist. | Empty `ACK` echoes the request sequence and offset after creating the directory. An existing path returns `NAK` code 6. |
| `PUT_BEGIN` | Sequence must be zero; offset is the expected total file length; payload is `[overwrite:1][path bytes]`, where overwrite is 0 or 1. | Empty `ACK` with sequence zero and offset equal to the expected length. Repeating the same begin request for the active upload returns the same `ACK`. Existing targets are rejected unless overwrite is explicitly 1. |
| `PUT_DATA` | Sequence starts at 1 and must be consecutive; offset must equal bytes already written; payload contains 1–128 file bytes. | Empty `ACK` echoes the block sequence and starting offset after a successful write. An exact retransmission of the immediately previous block is acknowledged without writing it again. |
| `PUT_END` | Empty payload; sequence is the next expected upload sequence; offset and actual staged-file length must both equal the declared total length. | Empty `ACK` after the staged file is published at the target path. A repeated matching `PUT_END` is acknowledged again. A bad order/length, SD error, or failed finalization does not report completion and discards the staging file when safe. |
| `ABORT` | Empty payload; sequence and offset are echoed. It may also interrupt a `LIST`/`GET` while the server is waiting for a block acknowledgment. | Empty `ACK`, any active upload staging file is discarded, and the binary session exits. |

Uploads are written to generated root-level `DTAPhhhh.TMP` staging files and
are not visible at the destination until `PUT_END` validates their length.
When overwrite is allowed, the existing target is moved to a reserved
`DTAPhhhh.BAK` name before publishing the new file; the old target is restored
if the publish rename fails. The service never silently overwrites a target.
An interrupted session or timeout removes the active staging file; a reset or
power loss can leave a reserved temporary file, which clients should ignore.
Only one upload may be active, and other file operations receive `BUSY` until
it ends or is aborted.

For example, the following fields are shown before COBS encoding and CRC
calculation; each arrow is one complete zero-delimited wire frame:

```text
ESP32 -> STM32: shell line "dtapi file"
STM32 -> ESP32: ACK(seq=0, offset=0, payload=empty)       ; ready
ESP32 -> STM32: PUT_BEGIN(seq=0, offset=3, payload=00 || "demo.txt")
STM32 -> ESP32: ACK(seq=0, offset=3, payload=empty)
ESP32 -> STM32: PUT_DATA(seq=1, offset=0, payload=61 62 63)
STM32 -> ESP32: ACK(seq=1, offset=0, payload=empty)
ESP32 -> STM32: PUT_END(seq=2, offset=3, payload=empty)
STM32 -> ESP32: ACK(seq=2, offset=3, payload=empty)
ESP32 -> STM32: ABORT(seq=3, offset=0, payload=empty)
STM32 -> ESP32: ACK(seq=3, offset=0, payload=empty)       ; returns to shell
```

This example creates `demo.txt` containing the three bytes `abc`, without
overwrite permission. The initial `ACK` confirms entry into binary mode; it is
not a text reply to the shell command.

### Build footprint

For the H4 `DTAPI=1 SD_ASSETS=1` image, `arm-none-eabi-size` reports 161,724
bytes of `text`, 792 bytes of `data`, and 48,604 bytes of `bss`; the pre-transfer
reference image reports 158,064 / 792 / 48,604 bytes. The transfer adds 3,660
bytes of linked text/rodata: 2,812 bytes in part B and 848 bytes in part A.
Linker sections show `.bss` growing by 420 bytes while the `.heap` reservation
falls by 420 bytes. `.data`, `.bss`, and the two reserved stacks use 32,468 bytes
of the 32-KB H4 RAM guarantee, leaving 300 bytes of linker headroom; the
separate 8-KB RAM4 allocation is unchanged. The resulting image fits both
protected flash regions. No compression is used.

The H4 `DTAPI=1 SD_ASSETS=0` source build does not include `dtapi_file.c`, but
the tested full link still fails because part A exceeds its protected flash
region by 1,548 bytes. The F303 build without DTAPI and with SD assets links
successfully; this separate no-SD DTAPI footprint issue is not changed here.

## C interface

The C interfaces below are compiled only with `DTAPI` enabled. They are
firmware integration APIs declared in `nanovna.h` (and, for the command
dispatcher, `vna_modules/dtapi.h`), not a host-side library or a stable ABI.
Call them from the firmware's appropriate serialized command/UI context.
`dtapi_command()` writes its response through the firmware shell output.

### Dispatcher and measurement entry point

| Function | Description and example |
|---|---|
| `dtapi_command(int argc, char *argv[])` | Routes a parsed shell request to its handler. For `dtapi caps`, call with `argc = 1`, `argv[0] = "caps"`. Unknown or invalid requests print `DTAPI/1 ERR ARG`. |
| `dtapi_tune_measure(uint32_t frequency, int *slot, float *swr, float *r, float *x)` | Tunes to one frequency, performs a sweep, and writes the calibration slot, SWR, resistance, and reactance to the output pointers. Example: `dtapi_tune_measure(14074000U, &slot, &swr, &r, &x);`. All output pointers must be valid. |

### Service functions

The service functions accept/return firmware types declared in `nanovna.h`.
All frequency arguments and fields use Hz. Functions returning an `int`
typically return a non-negative result/count on success and `-1` on failure;
the individual return contract is noted below.

| Function | Description and example |
|---|---|
| `dt_api_config(uint8_t field, uint32_t value, bool write)` | Reads or writes a setting identified by `DT_API_CFG_*`; returns the current/new value or `-1` if unsupported/invalid. Example: `int32_t brightness = dt_api_config(DT_API_CFG_BRIGHTNESS, 0, false);`. |
| `dt_api_choke(dt_api_choke_result_t result[12])` | Runs the choke measurement and fills up to 12 records (`band`, `valid`, `loss100`, `impedance`); returns count or `-1` if unavailable/invalid. Example: `dt_api_choke(choke_rows);`. |
| `dt_api_status_store(int argc, char *argv[])` | Validates and stores a companion status argument vector. It expects exactly five strings: `status`, Wi-Fi mode, RSSI, serial state, source. Example: `char *args[] = {"status", "AP+STA", "80", "busy", "webgui"}; dt_api_status_store(5, args);`. |
| `dt_api_status_get(dt_api_esp32_status_t *status)` | Copies the latest companion status into the output struct; returns 0 or `-1` if no status has been received, the last update is at least 30 seconds old, or the pointer is invalid. Example: `dt_api_status_get(&status);`. |
| `dt_api_select_band(int band, int region, int mode)` | Selects band/region/mode and saves the selection; pass indexes from `caps` and a valid region. Returns calibration slot or `-2` if the mode is invalid for that band. Example: `dt_api_select_band(0, DT_ITU_R1, DT_MODE_BAND);`. |
| `dt_api_cal_begin(int range)` | Starts calibration for a range index from 0 to `DT_API_CAL_RANGE_COUNT - 1`; returns 0 or `-1` if the preset range cannot start without a selected band. Example: `dt_api_cal_begin(0);`. |
| `dt_api_cal_status(dt_api_calibration_t *state)` | Copies calibration flags, range, step, warning, active/completed state, and bounds into `state`. Example: `dt_api_cal_status(&cal);`. |
| `dt_api_cal_collect(int step, dt_api_calibration_t *state)` | Measures the expected current calibration step and updates `state`; returns `-1` if not ready, 0 for a normal step, 1 for a warning, or 2 when calibration is complete. Example: `int status = dt_api_cal_collect(step, &cal);`. |
| `dt_api_cal_abort(void)` | Cancels calibration and returns the UI to the calibration menu. Example: `dt_api_cal_abort();`. |
| `dt_api_cable_measure(dt_cable_t *result, freq_t frequencies[DT_API_CABLE_POINTS], float losses[DT_API_CABLE_POINTS])` | Runs cable measurement, fills the summary and frequency/loss arrays, and returns the number of table entries (at most `DT_API_CABLE_POINTS`, currently 12) or `-1` for invalid pointers. Example: `int n = dt_api_cable_measure(&cable, frequencies, losses);`. |
| `dt_api_coax_open(dt_cable_t *result)` | Runs the open-end phase and fills the cable result; returns 0 or `-1`. Example: `dt_api_coax_open(&cable);`. |
| `dt_api_coax_short(dt_cable_t *result)` | Runs the short-end phase after `dt_api_coax_open`; returns estimated characteristic impedance in ohms or a negative value on failure/not-ready. Example: `float z0 = dt_api_coax_short(&cable);`. |
| `dt_api_saved_count(void)` | Returns the number of stored results. Example: `int count = dt_api_saved_count();`. |
| `dt_api_saved_read(int index, dt_api_saved_result_t *result)` | Reads one result by zero-based storage index; returns 0 or `-1`. Example: `dt_api_saved_read(0, &saved);`. |
| `dt_api_saved_find(uint16_t seq)` | Finds a stored result by sequence number and returns its storage index, or `-1`. Example: `int index = dt_api_saved_find(1);`. |
| `dt_api_saved_curve(int index, int point, uint16_t *swr100)` | Reads one SWR curve point (SWR × 100) by storage index and point index; returns 0 or `-1`. Example: `dt_api_saved_curve(index, 0, &swr100);`. |
| `dt_api_saved_add(uint16_t *seq)` | Saves the current valid sweep, returns its zero-based storage index or `-1`, and optionally writes the sequence number when `seq` is non-null. Example: `int index = dt_api_saved_add(&sequence);`. |
| `dt_api_saved_delete(uint16_t seq)` | Deletes a result by sequence number; returns 0 or `-1` if not found. Example: `dt_api_saved_delete(sequence);`. |

The configuration field constants are `DT_API_CFG_THEME`,
`DT_API_CFG_BRIGHTNESS`, `DT_API_CFG_SCREEN`, `DT_API_CFG_JOG`,
`DT_API_CFG_REFERENCE`, `DT_API_CFG_REGION`, `DT_API_CFG_GENERATOR`,
`DT_API_CFG_CONNECTION`, and `DT_API_CFG_SERIAL_SPEED`. The companion status
structure uses the `DT_API_WIFI_*`, `DT_API_SERIAL_*`, and `DT_API_SOURCE_*`
constants declared beside it. `dt_api_calibration_t`,
`dt_api_saved_result_t`, `dt_api_choke_result_t`, and
`dt_api_esp32_status_t` are the corresponding output structures. The
calibration structure fields are `flags`, `range`, `step`, `warning`,
`complete`, `active`, `start`, and `stop`. Saved results provide `seq`,
`swr100`, `band`, `curve_n`, `f_dip`, `f0`, and `f1`. Choke results provide
`band`, `valid`, signed `loss100`, and `impedance`. Companion status provides
`valid`, `wifi_mode`, `rssi_percent`, `serial_state`, and `serial_source`.
The cable result type `dt_cable_t` contains `flags`, `delay` in seconds,
`loss_lo`/`loss_hi` in dB, and `f_lo`/`f_hi` in Hz.

### Command-handler callbacks

These functions are declared in `vna_modules/dtapi.h` for use by the
dispatcher. They take the parsed command words, including the DTAPI subcommand
as `argv[0]`; their boolean return says whether a handler claimed the request,
not whether the requested measurement succeeded. Normally call
`dtapi_command()` instead of calling a handler directly.

| Function | Commands routed to it | Example request |
|---|---|---|
| `dtapi_command_status(int argc, char *argv[])` | Companion status update | `dtapi status STA 60 idle none` |
| `dtapi_command_caps(int argc, char *argv[])` | Capabilities | `dtapi caps` |
| `dtapi_command_config(int argc, char *argv[])` | Read/write settings | `dtapi config set reference 50` |
| `dtapi_command_scan(int argc, char *argv[])` | `scan`, `chart`, `filter`, `choke` | `dtapi chart rx 14000000 14400000 101` |
| `dtapi_command_tune(int argc, char *argv[])` | Single-frequency tune | `dtapi tune 14074000` |
| `dtapi_command_select(int argc, char *argv[])` | Band/region/mode selection | `dtapi select 0 1 0` |
| `dtapi_command_cal(int argc, char *argv[])` | Calibration actions | `dtapi cal status` |
| `dtapi_command_cable(int argc, char *argv[])` | Cable measurement | `dtapi cable` |
| `dtapi_command_coax(int argc, char *argv[])` | Coax open/short measurement | `dtapi coax open` |
| `dtapi_command_results(int argc, char *argv[])` | Saved results | `dtapi results list` |

### Protocol parsing helpers

`vna_modules/dtapi_protocol.h` provides `static inline` helpers used by the
command handlers. They can also be used by firmware code that includes this
header:

| Helper | Behavior and example |
|---|---|
| `dtapi_parse_uint32(const char *text, uint32_t *value)` | Parses unsigned decimal digits; returns `DTAPI_UINT_OK`, `DTAPI_UINT_INVALID`, or `DTAPI_UINT_RANGE` (overflow). Example: `dtapi_parse_uint32("14000000", &hz);`. |
| `dtapi_scan_range_valid(uint32_t start, uint32_t stop, uint32_t points, uint32_t min_hz, uint32_t max_hz)` | Checks inclusive hardware bounds, increasing endpoints, 2–201 points, and enough frequency span for strictly increasing samples. Example: `dtapi_scan_range_valid(start, stop, 101, FREQUENCY_MIN, FREQUENCY_MAX);`. |
| `dtapi_parse_uint32_range(const char *text, uint32_t min, uint32_t max, uint32_t *value)` | Parses an unsigned integer and checks the inclusive value range. Example: `dtapi_parse_uint32_range("75", 50, 75, &ohms);`. |
| `dtapi_parse_scan_args(int argc, char *const argv[], int first, uint32_t min_hz, uint32_t max_hz, dtapi_scan_args_t *scan)` | Requires exactly three decimal arguments from `argv[first]`, validates the scan bounds and fills `scan`. Example: `dtapi_parse_scan_args(argc, argv, 1, FREQUENCY_MIN, FREQUENCY_MAX, &scan);`. |
| `dtapi_csv_field_valid(const char *name)` | Returns true only for non-empty fields without commas or CR/LF. Example: `dtapi_csv_field_valid("20m");`. |

`DTAPI_SCAN_POINTS_MAX` is 201. `dtapi_uint_status_t` and
`dtapi_scan_args_t` are defined in the same header. The
`DTAPI_PARTB_CODE` macro in `vna_modules/dtapi.h` marks code for the H4
part-B linker section and prevents inlining; it is a firmware linker aid, not
a runtime API call.