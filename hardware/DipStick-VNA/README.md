# DipStick VNA, revision A

> **Status: a concept in development. Do not order boards from these files.**
>
> The layout is autorouted. It has had no RF review. It has never been built, powered or measured, and it may not work as drawn. The files a board house needs are left out on purpose.
>
> **If someone is selling one of these today, they are selling you an untested and probably non-working device.**

## Built and tested in public

This is a project of building and testing in public. You can watch every step, and what you see here is work in progress,
not a finished product.

Nobody likes paying for a device and then finding out they are the tester. That is why nothing is for sale yet: the testing
happens here first, in the open. When a revision has been built, measured and found good, it will be announced, and I will
have some for sale too. I cannot give a time frame yet.

If someone is selling one of these today, they are selling you an untested and probably non-working device.

## What it is

DipStick VNA is an open hardware concept for a handheld two-port vector network analyzer that runs the free DipStick firmware
(the firmware in [this repository](../../README.md), GPL v3).

Revision A reuses the radio section of the NanoVNA-H4 and adds a larger processor (STM32F303RET6, twice the H4's memory),
type N connectors, a 4.0 inch display, five keys plus a rotary encoder, microSD plus 16 MB of flash, an ESP32-C3 module,
and a 3D-printed case.

**One unit, one set of features.** Type N connectors only. It is a vector network analyzer and nothing else: not a spectrum
analyzer, not a signal generator, not many tools in one.

## Why build it

DipStick runs on many NanoVNA models today, and the two most-owned ones are out of memory. Every new feature has to be fitted
to each model or left out. One open unit with room to grow means one platform and one set of features, in place of a version
for every VNA on the market.

## How we decide what goes in

One question decides it: **is it good for most people?**

Every ham has a use of their own, and every one of them is a fair ask. But this is a budget project, and a device that
tries to be everything never gets finished. We hams could happily talk for ten years about what it should have. So there
is a cap: a simple, affordable VNA that does the common jobs well.

That means some good ideas will get a "not in this one". That is no judgment of the idea. Suggestions are welcome, and the
design is open, so anyone can build the version they need from it.

## Why revision A stops at about 1.5 GHz

- **It builds on the NanoVNA-H4's radio section.** That circuit runs in a great many units, it is documented, and its designers
  publish it. hugen79 wrote that this project is free to modify it and decide how to share it
  ([issue 110 on hugen79/NanoVNA-H](https://github.com/hugen79/NanoVNA-H/issues/110)). The H4 covers 10 kHz to 1.5 GHz.
- **3 to 4 GHz takes a different radio section.** The handhelds that reach it are not free to build on. The LiteVNA 64's board
  is not published, and the NanoVNA V2 files are public but carry a non-commercial license.
- **So a higher-frequency version means a new RF design** by someone with microwave layout experience. That is a bigger and
  costlier step than this project can take today. It is not ruled out for a later revision.

## What the extra memory is for

Ideas this hardware makes room for. None of them is a promise.

- DipStick's screens and the original NanoVNA-D screens in one firmware, for owners who want both.
- A learning mode: firmware that explains the theory in a basic, approachable way, then walks you through each
  measurement.
- Features that no longer fit on the NanoVNA-H4.

## The screen

- 4.0 inch, 480 x 320, with a touch layer.
- **The goal is a screen you can read outdoors and still touch:** a bright IPS panel, or a sunlight-readable one.
- **Honest status: no panel is chosen.** The board copies the NanoVNA-H4's 40-pin screen connector, so an H4-style panel
  (ST7796S, resistive touch) plugs in. No datasheet has been found yet for one specific 4.0 inch IPS panel with that
  connector and pin-out. Until one is found and checked, the pin-out, which side pin 1 is on, the backlight current and the
  outline for the case are all unconfirmed.
- The touch layer is resistive: it works with a stylus, a fingernail or a glove. A capacitive panel would need different
  wiring and new firmware.
- **If you know a 4.0 inch IPS panel with this connector, please say so.** A part number with a drawing is what is needed.

## Where it stands

**Done**

- Schematic, board layout (autorouted), parts list with manufacturer part numbers, and a first-draft case.
- Checked by script: the schematic, the design netlist and the board agree; the design rule check shows no unconnected
  items and no clearance or short errors; the pin-outs of the main parts match the assembler's symbols.

**Needs analysis.** Nobody has done these yet.

- Trace impedance against a real stack-up. The port traces are an estimate.
- Simulation or measurement of isolation, port match and dynamic range.
- An electrical rule check in KiCad 8 or later.
- The effect of the ESD diodes on the ports, and the reverse-battery protection.

**Needs review by someone with RF experience.** This comes first.

- The RF layout: the N edge launch, the symmetry of the bridge, mixer and LO routing, shielding and grounding.
- Footprints not yet checked against datasheets: the N jack, the shield frame, the screen connector, the encoder and the
  battery connector.
- The mixers: placement rotation, supply route, and the NE602A substitute.

The full lists, with the reasons, are in [`docs/DESIGN.md`](docs/DESIGN.md), sections 9 to 11.

## What is in this folder

| Path | Contents |
|---|---|
| `FAQ.md` | Answers to the questions people ask most |
| `docs/DESIGN.md` | Design notes: what was copied from the H4, what changed and why, pin table, parts, known problems, open items |
| `docs/DipStickVNA-revA-schematic.pdf` | Schematic in pin-table style. Each pin is labeled with its net |
| `docs/DipStickVNA-revA-netlist.txt` | Every connection, net by net |
| `docs/DipStickVNA-revA-DRC.txt` | A design rule check report. Its header names the board file from before the last change. See `docs/DESIGN.md`, section 9 |
| `kicad/` | KiCad 7 project, schematic, board, and the `dipstick.pretty` footprint library |
| `bom/DipStickVNA-revA-BOM.csv` | Full parts list with manufacturer parts, hand-fit parts and notes |
| `case/` | First-draft case as STEP and STL, for 3D printing. Screen and N-jack sizes are assumptions. The goal for the units Dude Tested sells is an injection-molded case |
| `scripts/` | Python scripts that generated the files. A record of how the files were made, not a one-command build |

## What is deliberately not here yet

The files a board house needs: Gerbers, drill files, the placement file, the assembler's parts list, and the script that
exports them. They stay out until an RF review has happened. Please do not generate them yourself and send this to be made.
A board from the current layout may simply not work.

## How to help

1. **Review the RF layout.** That is the most useful thing anyone can do for this project right now.
2. Pick an open item from `docs/DESIGN.md`, section 11, and say what you find. The open items are also on the
   [project board](https://github.com/users/HamRadioDude/projects/1): what needs review, what needs analysis, and what
   is done.
3. Post in [Discussion 487](https://github.com/HamRadioDude/NanoVNA-DipStick/discussions/487), or open an issue and start
   its title with "Hardware:".
4. **Tell your club, your friends and other builders.** Word of mouth is how this project finds the reviewers and builders
   it needs. If there is enough interest when it is near ready, a Kickstarter could follow.
5. **When you share it, please link to this page:**
   https://github.com/HamRadioDude/NanoVNA-DipStick/tree/main/hardware/DipStick-VNA

Other versions will surely appear, and that is fine. But reviews, fixes and ideas help most when they land in one place,
and this is that place. **Anyone is welcome to contribute here.**

## Making and selling it

Not yet. Revision A is not ready to be made, and anyone selling one today is selling an untested and probably
non-working device.

Once a revision has been reviewed, built and measured, **any maker or factory, anywhere,** is welcome to manufacture and sell
it under the license below. That is intended: more makers keep the price low for the community. Two requests: keep the
credits, and say which revision a unit is built from.

When the project is ready to be sold, it will be announced here, and I will have some for sale too. I cannot give a time
frame yet.

When it is near ready, and if there is enough interest, I would be happy to run a Kickstarter. That would help with the
cost of an injection-molded case.

## Questions people ask

The common ones have their own page: [FAQ.md](FAQ.md). When it can be bought, whether to wait for it, why type N and not
SMA or BNC, why it stops at 1.5 GHz, the screen, the case, the battery, and whether it will need an FCC ID.

## Building on this

You are welcome to build on this design under the license below. If you take it higher in frequency, three friendly notes on
sources:

- **AetherVNA** is open firmware for the LiteVNA 64 (GPL v3 or later), and DipStick's LiteVNA 64 port stands on it with thanks.
  Its terms travel with its code: keep its license and credit the AetherSDR project.
- **The LiteVNA 64's own board and stock firmware** are not published under an open license. Please do not copy them.
- **The NanoVNA V2 design files** are public but non-commercial. Ask their authors before building on them.

Designing from the chip makers' datasheets and reference designs is the clean way.

## License

The hardware design in this folder (schematic, board, parts list, case, scripts and design notes) is licensed under
the **CERN Open Hardware Licence Version 2, Strongly Reciprocal (CERN-OHL-S v2)**. The full text is in the `LICENSE` file.

Copyright 2026-2027 Dude Tested. The radio section follows the NanoVNA-H4 Rev 4.4 schematic by hugen79, which builds on
the NanoVNA by edy555.

In plain words, and the license text is what counts: you may use, change, make and sell this design. Keep the notices, say
what you changed and when, publish your changes under the same license, and show where the source is on anything you make
from it. It comes with no warranty.

Source location: https://github.com/HamRadioDude/NanoVNA-DipStick/tree/main/hardware/DipStick-VNA

The DipStick firmware in the rest of this repository is a separate work under the GPL v3.

## Credits

- **edy555**, for the original [NanoVNA](https://github.com/ttrftech/NanoVNA). Everything here descends from it.
- **hugen79**, for the [NanoVNA-H and NanoVNA-H4](https://github.com/hugen79/NanoVNA-H) hardware. The radio section of this
  board (bridge, attenuators, mixers, IF filters, codec and clock) is copied value for value from his NanoVNA-H4 Rev 4.4
  schematic, and his part numbers are kept on the drawing so each part can be traced back to it. He answered the question
  about publishing in writing ([issue 110](https://github.com/hugen79/NanoVNA-H/issues/110)). The board layout here is
  new: none of his board files were used. Thank you, hugen79.
- **DiSlord**, for the [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) firmware that DipStick is built on.
- DipStick firmware by Dude Tested and its contributors.

This design was produced with AI assistance and has not been reviewed by an RF engineer.
