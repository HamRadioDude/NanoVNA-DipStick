# Si5351 comparison test

Checks that `hal/si5351.cpp` drives the clock chip the way mculib's driver did.
Both drivers are built on a PC with the V2's own `synthesizers.cpp`, unchanged, and
an imitation of the chip's registers that records every write. The test then runs
the V2's start-up and its frequency changes: sweeps of 11 to 1024 points over eight
ranges, 300,000 random frequencies from 10 kHz to 140 MHz, and steps across the
500 kHz, 1 MHz and 100 MHz switch points. It also makes 200,000 random calls with
random settings.

Run it with `sh tests/si5351/run.sh` from `NANOVNA_V2`. It needs g++, python3 and a copy
of mculib to compare with: clone it to `NANOVNA_V2/mculib` (git ignores that folder), or
set `MCULIB` to where it is. The firmware build itself does not use it.

What it shows, and why each result is expected:

| Run | Result |
|---|---|
| `v2`: the V2's own calls, chip starting cleared | All 3,471,639 writes the same, in the same order, and the same final registers |
| `randinit`, `fuzz`: random starting registers, random settings | The same final registers. One write differs: during start-up, an in-between value goes to register 39 before PLL B is reset (see `quirk`) |
| `quirk`: PLL B with a fraction over 16 bits | Differs on purpose |

The `quirk` run shows a mistake in mculib that this driver does not copy: when it
set PLL B, mculib read PLL A's register 31 instead of PLL B's register 39, so the
top bits of PLL A's fraction ended up in PLL B. The V2 never uses fractions that
large for its PLLs, so this never changed a frequency.

The new driver also reads the chip less: about 11% fewer reads over the V2 run,
because mculib read the output-enable register on every output change and then
never used what it read.
