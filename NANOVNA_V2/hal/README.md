# hal: DipStick's own replacement for mculib

The NanoVNA V2 firmware was written against **mculib**, a small hardware library
whose repository has no licence, so nothing built with it can be released from
this project. This folder replaces all of it with code written for DipStick under
the GNU GPL v3 or later. The build no longer fetches or links mculib.

The headers keep mculib's names and paths (`mculib/fastwiring.hpp` and so on) so
the V2 firmware's own files do not change: they include `mculib/...` as before and
get the header here.

None of the code here is copied from mculib. Where a piece follows the NanoVNA-F
V2 port's code in this repository, the file says so.

| Piece | Status |
|---|---|
| USB serial port | `../usb_serial.cpp` |
| `small_function` (callbacks) | here |
| Pins, delays (`fastwiring`) | here |
| printf, printk, message log | `message_log.cpp`; checked on a PC against the C library's `snprintf` |
| Software I2C and SPI | here (`softi2c.hpp`, `softspi.hpp`) |
| ADF4350 driver | here (`adf4350.hpp`); checked on a PC: 20,000 random settings give the same 35,124 register words as mculib |
| Si5351 driver | `si5351.cpp`; checked on a PC with the V2's own calls, see `../tests/si5351` |
| DMA channels and ADC sampling | here (`dma_adc.hpp`), from the chip's reference manual; run in an emulator beside mculib's: the same final registers and the same ADC control sequence, see `../tests/dma`. **Not yet run on a real unit** |
