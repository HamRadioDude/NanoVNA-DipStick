# DMA and ADC comparison test

Checks that `hal/mculib/dma_adc.hpp` sets the chip up the way mculib's DMA and ADC
classes did. These are the receiver's sample path (ADC1 into a ring buffer through
DMA1 channel 1) and the screen's block transfers (DMA1 channel 3 to SPI1).

`harness.cpp` holds the calls the V2 firmware makes, statement for statement, from
`main2.cpp` and `board_v2_1/board.cpp`. It is compiled for the chip twice, once with
mculib and once with `hal/`. `run.py` runs each function of both builds in an emulator
(Unicorn) and records every write to the DMA, ADC and clock registers.

Run it with `sh tests/dma/run.sh` from `NANOVNA_V2`, after `make -C NANOVNA_V2` has
built libopencm3. It needs python3 with the packages in `tools/emu/requirements.txt`
and a copy of mculib to compare with: clone it to `NANOVNA_V2/mculib` (git ignores
that folder), or set `MCULIB` to where it is. The firmware build itself does not use
it. Add `-v` after an output folder to print every write.

| Run | Result |
|---|---|
| `t_adc`: set the ADC up and start it, with two sample times | The same final registers, and the ADC's control register gets the same values in the same order: off, continuous, DMA on, power on, calibration reset, calibrate, start. The DMA channel is switched on last in both |
| `t_spi`, `t_spi2`: one block to the screen, then a second one | The same final registers |
| `t_fin`: finished or not, and stop | The same answers and writes |
| `t_pos`: where the ring buffer is, for six counter values | The same index after the mask `adc_read()` applies |

Where they differ, on purpose:

- mculib builds a DMA channel's settings with several writes to the same register;
  this code works the value out and writes it once.
- This code switches a DMA channel off before it changes its addresses and count, as
  the reference manual asks. The V2 always stops the channel first anyway.
- mculib's `position()` returns a negative count that only becomes an index after the
  caller's mask. This one returns the index itself, so the mask changes nothing.

What the emulator cannot show is timing on the real chip. The wait between powering
the ADC on and calibrating it is kept about as long as it was (some tens of
milliseconds). The first run on a real unit is the check that matters.
