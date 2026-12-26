# Wiki

Status: placeholder. The Wiki companion app has not been implemented yet; this
file records current H4 development notes and source documentation for a future
offline companion wiki.

## H4 DTAPI development build

Build the H4 image with the ESP32 API, SD assets, overclocked SD SPI and no
built-in starter calibrations:

```sh
make TARGET=F303 DTAPI=1 SD_ASSETS=1 SD_SPI_OVERCLOCK=1 DT_STARTERS=0
```

The output is the two-part `build/H4.dfu` image. Enter USB DFU mode before
flashing (`reset dfu` over the USB serial connection or Settings → Firmware
update pressed twice), then run:

```sh
make TARGET=F303 DTAPI=1 SD_ASSETS=1 SD_SPI_OVERCLOCK=1 DT_STARTERS=0 flash
```

Since `DT_STARTERS=0` omits built-in starter calibrations, copy `STARTERS.DAT`
to `DIPSTICK/DATA/` on the card or calibrate ranges manually. The 36 MHz SD SPI
setting is experimental and may not work with every card or board.

## Companion link status

The ESP32 companion must send `dtapi status` at least every 30 seconds, including
while idle. If the H4 receives no update for 30 seconds, it shows the red crossed
Wi-Fi/link-failure icon; a fresh status restores the reported Wi-Fi state.

## Documentation sources

- [Project README](../../../../README.md#sd-card-files-on-the-h4) — SD assets,
  calibration files and the combined development build.
- [DTAPI reference](../../../../docs/DTAPI.md) — status command, protocol and
  SD file-transfer details.