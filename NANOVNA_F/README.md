# DipStick for the original NanoVNA-F (hardware check)

This folder is the start of a DipStick build for the original NanoVNA-F (the 4.3 inch unit by
BH5HNU / Deepelec, hardware 2.2, 2.3, 3.1 and the DeepVNA 101). It is **not** the NanoVNA-F V2.

**It has never run on a real unit.** Nobody on the project owns one. Follow
[issue #52](https://github.com/HamRadioDude/NanoVNA-DipStick/issues/52) if you can help test.

## What the check file does

`make` builds `build/NanoVNA-F_DipStick-check-1.bin`. It starts, draws one screen and reports what
it finds: the clock crystal, the processor, the screen's ID, whether the two signal chips answer,
the keys, the touch screen and the battery pin. A coloured square in each corner shows the
picture's size and which way up it is.

- It does **not** measure. There is no antenna check in it.
- It never writes to the unit's flash or to its update drive. The bootloader is not touched.
- The screen is left as the unit's own bootloader set it up.

## Trying it, and going back

1. First make sure you can put the stock firmware back: do one stock update and see the unit come
   back. Do not try the check file before that.
2. Rename the check file to `update.bin`.
3. Hold the middle key while switching on. The unit shows up as a drive.
4. Copy `update.bin` to the drive, then switch off and on.
5. To go back: the same steps with the stock `update.bin` and `update.all`.

## Where the wiring comes from

From the maker's public source, <https://github.com/flyoob/NanoVNA-F> (GPL v3, by BH5HNU), and from
the stock firmware files. The processor is an STM32F103VE with a 12.288 MHz crystal. The signal
chips are a Si5351 and a TLV320AIC3204, the same pair as the NanoVNA-H4. The shared code is in
`../NANOVNA_F_V2/hw.c` under `DT_F1`.
