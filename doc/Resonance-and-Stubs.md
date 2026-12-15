# Resonance, and cutting a stub to length (NanoVNA-H4)

The Resonance screen finds the frequency where the reactance (X) crosses zero.
Use it to see where an antenna is resonant, or to cut a quarter or half wave
stub to length from coax, ribbon or ladder line.

It is in the H4 firmware and the NanoVNA-F V2 port. DipStick Lite does not have
it. **It has only run in the simulator so far, not on a real unit.** The
pictures are simulator screenshots.

| Antenna | Cutting a stub | On target | Pick the cable | Type the target | Outside the bands |
|---|---|---|---|---|---|
| ![Resonance](dt/resonance.png) | ![Cutting a stub](dt/stub-cut.png) | ![Stub on target](dt/stub-on-target.png) | ![Cable list](dt/stub-cable-list.png) | ![Target keypad](dt/target-keypad.png) | ![Outside the ham bands](dt/stub-off-band.png) |

## Before you start

Calibrate the range you will use, at the point where the antenna or stub
connects. Any lead between that point and the stub is measured as part of it.

## Antennas

1. Connect the antenna to PORT 1 and open **Main menu → Advanced → Resonance**.
2. Read the big number: the resonant frequency nearest your TARGET. Under it are
   R and the SWR at that frequency.
3. Follow the SHORTEN or LENGTHEN hint until it says ON TARGET (within 0.3%).

*Series* means X rises through zero, as at the resonance of a dipole or a
vertical. *Parallel* means X falls through zero with a high R, as at the end of
a half wave wire. Other crossings in the sweep are listed under ALSO X = 0 AT.

The resonant frequency is not always where the SWR is lowest. Antenna Check
shows the lowest SWR.

## Cutting a stub

1. Set the TARGET (see below).
2. Tap **TYPE** until it shows your stub. The screen title changes to CUT A STUB
   and the sweep goes to WIDE.

   | TYPE | At the target frequency it looks like |
   |---|---|
   | 1/4 wave, open end | a short (low R) |
   | 1/4 wave, shorted end | an open circuit (high R) |
   | 1/2 wave, open end | an open circuit (high R) |
   | 1/2 wave, shorted end | a short (low R) |

3. Tap **CABLE** and pick the cable, or press CUSTOM to type its velocity
   factor (VF).
4. **LENGTH AT TARGET** is the length to aim for. Cut the cable a little longer
   than that.
5. Connect the stub straight to PORT 1, with nothing else in parallel. Leave the
   far end open, or short it, to match TYPE.
6. The hint says how much to CUT or ADD. Take off part of it, look again, and
   repeat until it says ON TARGET (within 0.1%).

If the stub is so far off that its resonance is outside the sweep, the hint says
only SHORTEN or LENGTHEN. Start near LENGTH AT TARGET: a stub that is a long way
off, such as a half wave one at less than half its length, can get the wrong
direction.

**Cable and velocity factor.** VF sets the lengths on the screen, but not the
resonant frequency or ON TARGET, which are measured. If the VF is a little
wrong, the CUT figure is a little wrong too, which is why you cut in steps.

The cable list also has three that are not coax:

| Cable | VF in the list |
|---|---|
| 300 Ω ribbon (twin-lead) | 0.82 |
| 450 Ω ladder (window line) | 0.91 |
| Flat ribbon (computer ribbon cable) | 0.70 |

These are typical values, and makes differ. The cable's impedance does not move
the resonance, so ribbon is measured the same way as coax. Keep ribbon and
ladder line straight and clear of metal, your hands and the bench while you
measure, because they pick up whatever is near them. They are also balanced
and PORT 1 is not, so check the result again once the stub is in place.

After those come four Messi & Paoloni coax: Airborne 5 (0.85), Ultraflex 7
(0.83), Ultraflex 10 (0.83) and Extraflex Bury (0.87), from the makers'
datasheets. Ultraflex 10's datasheet gives 87% as well as 83%; if a stub comes
out off, measure your own with Advanced > Coax Test and use CUSTOM.

## Setting the target

- **Jog:** roll it to move the target.
- **▲ / ▼:** the next band up or down.
- **Type it:** tap the boxed **TARGET** row, type the frequency and press **kHz** or
  **MHz**. In a ham band, the screen moves to that band. Outside every band, the
  sweep is centred on your frequency, for traps and phasing lines.
- **RESET** on the keypad goes back to the band's normal target.

## WIDE and BAND

**WIDE** (or a push of the jog) sweeps about 17% each side, to find a resonance
that is well outside the band. **BAND** goes back to the narrow view.

## Messages

| Message | What it means |
|---|---|
| SHORTEN or LENGTHEN, "try WIDE" | The resonance is outside this sweep. Press WIDE. |
| NO RESONANCE | Dummy load, lossy coax or a broadband antenna. For a stub: the far end must be open or shorted, with no load. |
| No stub | Nothing that behaves like a stub is connected. |
| NOT CALIBRATED / NO CAL | No calibration covers this frequency. Calibrate that range first. |

TYPE goes back to Antenna when the unit is switched off. The cable choice is
kept, and Cable Check uses the same one.
