# hal: DipStick's own replacement for mculib

The NanoVNA V2 firmware was written against **mculib**, a small hardware library
whose repository has no licence, so nothing built with it can be released from
this project. This folder replaces it, one piece at a time, with code written for
DipStick under the GNU GPL v3 or later.

The headers keep mculib's names and paths (`mculib/fastwiring.hpp` and so on) so
the V2 firmware's own files do not change: the Makefile puts `hal/` ahead of the
mculib submodule, so a header here is used instead of mculib's. Once every piece
is here, the submodule is no longer needed.

None of the code here is copied from mculib. Where a piece follows the NanoVNA-F
V2 port's code in this repository, the file says so.

| Piece | Status |
|---|---|
| USB serial port | `../usb_serial.cpp` |
| `small_function` (callbacks) | here |
| Pins, delays (`fastwiring`) | here |
| Software I2C and SPI | to do |
| Si5351, ADF4350 drivers | to do |
| DMA sampling | to do |
| printf, printk, message log | `message_log.cpp` |
