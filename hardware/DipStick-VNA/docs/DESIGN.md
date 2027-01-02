# DipStick VNA, revision A: design notes

**Status: prototype candidate.** The circuit, parts list, schematic and a first board layout exist.
The layout is autorouted and has had no RF review. Nothing has been simulated or measured.
The board has never been ordered or built. Do not order boards from these files.

This design was produced with AI assistance and has not been reviewed by an RF engineer.

The RF section is the NanoVNA-H4's. Nothing has been measured on this design, so these notes give
no frequency range and no performance figure. Dynamic range, isolation and port match are unknown.

## Files this document refers to

- `kicad/`: KiCad 7 project, schematic, board, and the `dipstick.pretty` footprint library.
- `docs/DipStickVNA-revA-schematic.pdf`: the schematic in pin-table style. Each pin is labeled with its net.
- `docs/DipStickVNA-revA-netlist.txt`: every connection, net by net.
- `docs/DipStickVNA-revA-DRC.txt`: a design rule check report (see section 9 for which board it covers).
- `bom/DipStickVNA-revA-BOM.csv`: full parts list with manufacturer parts, hand-fit parts and notes.
- `case/`: first-draft case as STEP and STL.
- `scripts/`: the Python scripts that generated the files above (section 10).

Fabrication outputs (Gerbers, drill files, placement file, the assembler's parts list) are not
published yet. They are held back until an RF review has happened.

## 1. What it is

A handheld two-port VNA built on the NanoVNA-H4 circuit. It is meant to run the DipStick firmware
once a new board target exists (section 3). The changes from the H4 are: N connectors, a
512 KB / 80 KB processor, a power-path charger, real keys plus an encoder, a buffered SD card,
16 MB of extra storage, and a Bluetooth/Wi-Fi module on its own switched supply that is off by default.

| | NanoVNA-H4 | DipStick VNA rev A |
|---|---|---|
| Processor | STM32F303CCT6, 256 KB flash, 48 KB RAM | STM32F303RET6, 512 KB flash, 80 KB RAM |
| Ports | SMA | N (4-hole flange, bolted to the case) |
| Clock | Si5351 or MS5351, plus 26 MHz TCXO | Si5351A-B-GTR only, 26 MHz TCXO 0.5 ppm |
| Mixers | 3 x SA612 (Rev 4.4: ZeeTK NE602A) | 3 x SA612AD/01, footprint also takes NE602A |
| Codec | TLV320AIC3204 | same |
| Screen | 4.0 inch 480x320 ST7796S, resistive touch | same connector and pin-out; panel not fixed yet (section 11) |
| Controls | jog lever | 5 keys (LEFT, OK, RIGHT, MENU, BACK) plus rotary encoder with push |
| Charger | TP4056, up to about 0.8 A, diode power path | BQ24073, 500 mA input limit by default, true power path |
| Storage | microSD on the screen's SPI bus | microSD behind a bus buffer, plus 16 MB flash on its own bus |
| Wireless | none | ESP32-C3 module on its own switched regulator |

## 2. Licensing

The facts:

- **Firmware lineage** (NanoVNA, NanoVNA-D, DipStick): GPL v3, stated in the source headers and LICENSE file.
- **Hardware schematics**: none of the three source hardware repositories that were checked
  (the original NanoVNA, the NanoVNA-H and the NanoVNA-H4) contains a license file. The schematic
  PDFs carry no license text.
- The only written statement found is in the user guide in hugen79's repository
  (`doc/NanoVNA User Guide_20190711.pdf`):
  "NanoVNA is an open source hardware project, everyone can be free to clone and DIY".
- This is not legal advice.

hugen79 was asked before publication and answered in writing
([issue 110 on hugen79/NanoVNA-H](https://github.com/hugen79/NanoVNA-H/issues/110)): he publishes his hardware
design but not his board files, and this project is free to modify the design and decide how to share it.

LICENSE: CERN Open Hardware Licence Version 2, Strongly Reciprocal (CERN-OHL-S v2). See the `LICENSE` file.

Source drawing used: `Schematic_NanoVNA-H4_REV4_4.pdf`, dated 2025-02-19, by hugen79.

## 3. Firmware pin table

**No H4 signal moved.** Every signal in `NANOVNA_STM32_F303/board.h` is on the same port pin.
Only the package pin numbers differ (LQFP-64 in place of LQFP-48).

Unchanged: PA1 LEVER1/LEFT, PA2 PUSH/OK, PA3 LEVER2/RIGHT, PA5 backlight, PA6 X+, PA7 Y+,
PA8 MCO (test point), PA9/PA10 USART1, PA11/PA12 USB, PA13/PA14 SWD, PA15 LCD reset,
PB0 X-, PB1 Y-, PB3/PB4/PB5 SPI1, PB6 LCD CS, PB7 LCD DC, PB8/PB9 I2C1, PB10 SD detect,
PB11 SD CS, PB12 I2S WCLK, PB13 I2S BCLK, PB14 codec reset (link not fitted, as H4),
PB15 I2S data, PC13 LED, PC14/PC15 32.768 kHz, PF0/PF1 8 MHz, BOOT0.

New signals. All are on pins the H4 package does not have, except PA0, PA4 and PB2, which the H4 leaves free.

| Pin | Signal | Direction | Purpose | With unchanged H4 firmware |
|---|---|---|---|---|
| PA0 | VBAT_SENSE | analog in (ADC1_IN1) | cell voltage through a 100k/100k divider (reads half the cell voltage) | ignored |
| PB2 | VBAT_SENSE_EN | out, high = on | switches the divider onto the cell | driven high, so the divider is always on (about 20 uA) |
| PA4 | CHG_PGOOD | in, low = USB power good | charger open-drain output | ignored |
| PC8 | CHG_STAT | in, low = charging | charger status (also drives the red LED) | ignored |
| PC3 | CHG_FAST | out, high = fast | raises the USB input limit from 500 mA to about 1 A | floats low: 500 mA |
| PC0 / PC1 | CC1_SENSE / CC2_SENSE | analog in (ADC12_IN6/7) | USB-C source rating: about 0.4 V default, 0.9 V = 1.5 A, 1.7 V = 3 A | ignored |
| PC2 | HW_REV | analog in (ADC12_IN8) | board revision strap; rev A = half scale (10k/10k) | ignored |
| PC4 | KEY_MENU | in, high = pressed | new key | ignored |
| PC9 | KEY_BACK | in, high = pressed | new key | ignored |
| PC6 / PC7 | ENC_A / ENC_B | in (TIM8 CH1/CH2) | rotary encoder, hardware quadrature | ignored |
| PC5 | ESP_EN | out, high = on | powers the wireless module | floats low: module off |
| PC10 / PC11 / PC12 | FL_SCK / FL_MISO / FL_MOSI | SPI3 | 16 MB flash | ignored |
| PD2 | FL_CS | out, low = selected | 16 MB flash chip select | pulled high |

Notes on the table:

- **Encoder timer.** PC6/PC7 are to be used as TIM8 CH1/CH2, not TIM3. TIM3 is the firmware's
  1 kHz tick and touch timer. ST's F303 pin table lists both TIM8_CH1/CH2 and TIM3_CH1/CH2 on
  PC6/PC7. The alternate function number for TIM8 on the RE part must be read from the datasheet
  when the board target is written. An earlier draft of this design assigned TIM3. The board did not change.
- **PB2.** The current firmware drives PB2 high, so the battery divider stays on until the firmware changes.
- **HW_REV.** Rev A is half scale (10k / 10k, 1 %). Later revisions are to be spaced at least 10 %
  of full scale apart and kept off both rails.
- **USART1 (PA9/PA10)** is the existing serial console. The ESP32 link shares it through 1k series
  resistors, with the module on a switched supply. A UART-to-Bluetooth bridge on the module
  therefore needs no change in DipStick.

Firmware changes needed, all additive:

1. A new board target for the STM32F303xE (memory map and the pins above).
2. Battery reading from PA0 in place of the internal VBAT channel. The VBAT pin is now fed a
   regulated 3.3 V for the clock, so the old reading would always show 3.3 V.
3. Optional: encoder, MENU/BACK keys, charger status, fast-charge control, revision strap,
   16 MB flash, wireless power control.

**USB update mode.** An 8 MHz crystal and a fixed 1.5k pull-up from D+ to VDD are fitted, as on
the H4. ST guidance: the ROM bootloader needs the external crystal for USB and recommends 8 MHz or lower.

## 4. Deviations from the H4 Rev 4.4 schematic

RF and audio core (bridge, attenuators, mixers, IF filters, codec, clock): **copied value for
value**, with H4 designators kept. H4 designators are kept for copied parts (R9 to R50, C9 to C63,
U5 to U9, L1 to L5, Y1) so each one can be traced to the H4 drawing. New parts use designators from 100 up.

Deviations inside that core:

| Change | Why |
|---|---|
| N flange connectors in place of SMA | SMA center sockets wear; N is the durable choice and still good at 915 MHz |
| ESD diode (0.25 pF) on each port, on the instrument side of the DC block | ports were unprotected; 0.25 pF is small against 50 ohms at 900 MHz but its effect is not measured |
| DC-block capacitors C55/C56 are 10 uF 25 V 0805 | H4 value kept, voltage rating raised. Maximum DC on a port: 25 V |
| TCXO is a 0.5 ppm 3225 part (1XTW26000MAA) | H4 part number is not on the drawing; same 26 MHz, same pin-out |
| Mixer listed as SA612AD/01 | proven part; the H4 Rev 4.4 NE602A substitute is unproven here and fits the same pads |
| 2.7 nF IF filter capacitors are C0G | H4 type not stated; C0G avoids value drift |
| R50 and R48 (not fitted on the H4) are left out | unused options |
| Shield: solder land for a frame over the RF section; no shield part chosen | H4 uses spring clips; the aim is better than 70 dB port-to-port. This is a target, not a measurement |

Outside the core:

| Change | Why |
|---|---|
| STM32F303RET6 | more flash and RAM, same family |
| BQ24073 power-path charger in place of TP4056 + diode + FET | 500 mA default input limit, no reset on plug or unplug, status to the processor |
| System rail is 4.4 V on USB (was about 4.7 V) | follows from the charger; less heat in the regulators |
| On/off slide switch drives a FET gate | the switch carries no load current |
| ME6211 regulators in place of XC6204 | lower dropout, stocked |
| Clock supply: small regulator from the cell to the VBAT pin, in place of a diode | the diode put up to about 3.8 V on a 3.6 V pin and caused the 0.3 V gauge error |
| Battery gauge: switched divider on the cell to PA0 | direct measurement, off when not reading |
| Reverse-battery protection: Q104, AO3401A P-FET, between the battery connector (net BATT_RAW) and VBAT. Drain to connector, source to VBAT, gate to GND | a reversed cell holds the FET off. Not bench-tested (see below) |
| USB-C CC lines readable by the processor | lets the firmware detect a higher-current source before raising the limit |
| USBLC6-2SC6 in place of SR05 | stocked equivalent |
| SD card data-out through a 74LVC1G125 gated by SD_CS | a card can no longer hold the shared SPI line; firmware unchanged |
| 16 MB flash on SPI3 | extra storage that never touches the screen's bus |
| I2C: 33 ohm series resistors added, 2.2k pull-ups kept | bus robustness |
| Backlight: 1 uF added at the control node | PA5 can be PWM (TIM2_CH1) or DAC, same pin as the H4 |
| Keys and encoder in place of the jog lever | every screen works without touch; LEFT/OK/RIGHT use the H4 lever pins |
| BOOT button and RESET button, SWD header, 16 test points | service access; hold BOOT while switching on for USB update mode |
| Revision strap on PC2 | one firmware file can tell board revisions apart |
| ESP32-C3-WROOM-02 on its own regulator, off by default | intent: wireless with no effect on readings when off. Not measured |
| SD detect goes to PB10 through 10k | the H4 firmware drives PB10 as an output |

**Reverse-battery protection, limits.** Q104 was added to the routed board after the first layout.
It has not been bench-tested. Behavior with USB power present and a reversed cell depends on the
charger limiting its battery-pin current. Check this on the bench with a current-limited supply
before trusting it. The battery reading is taken after the FET, so it reads low by the FET drop
(about 15 mV at 250 mA).

## 5. Flash and RAM plan for 512 KB

The H4 build keeps 7 calibration slots of 10 KB each (`hardware.h`: `SAVEAREA_MAX 7`,
`SAVE_PROP_CONFIG_SIZE 0x2800`).

The plan follows the firmware's existing scheme: storage anchored at the top of flash.

| Region | Size | Use |
|---|---|---|
| start of flash up to 0x08043000 | 268 KB | firmware code (DipStick 2.0 uses about 163 KB) |
| 0x08043000 to the top of flash | 244 KB | storage, including 24 calibration slots of 0x2800 (10 KB) each |

Saved results stay one 2 KB page. The firmware is a single-part file.

An earlier plan (calibrations from 0x08040000 and 14 KB of saved results) is withdrawn.

RAM: 64 KB main plus 16 KB CCM (H4: 40 KB plus 8 KB). The linker script must say so.

## 6. Parts

Counts below are taken from the parts list in `bom/`.

- 206 parts are placed by machine. The full parts list has 77 lines.
- 55 part numbers were checked against a distributor catalog snapshot: the number exists and matches the
  manufacturer part.
- **Processor source.** Whether the stocked STM32F303RET6 comes from an ST-authorized channel was not verified.
- **Mixers.** In the parts list as SA612AD/01,118. They were hard to find in stock when checked. The footprint
  also takes the NE602A, which is unproven in this circuit.
- **Clock chip.** Si5351A-B-GTR only. Do not substitute MS5351 or SWC5351.
- **Battery connector.** WAFER-PH2.0-2PWB. Same pad pattern and pin-1 side as the JST part it replaced.
- **Hand-fit:** two N jacks, the encoder, pin headers, the screen and the battery.
- The parts list carries manufacturer part numbers on every line that has a chosen part.

## 7. The board

- 74 x 150 mm, 4 layers, 1.6 mm, rounded corners, four M2.5 mounting holes.
- Layers: back = parts and signals, inner 1 = solid ground plane, inner 2 = signals and power,
  front = keys, encoder, LEDs and signals.
- Top edge: two N edge launches. Below them is the RF section (bridge, mixers, clock, codec)
  inside a solder land for a 60 x 41.8 mm shield frame.
- Middle: processor, flash, microSD on the left edge, wireless module on the right edge with a
  copper-free antenna area.
- A 30 x 3 mm slot at y = 106.5 to 109.5 mm lets the screen flex pass to its connector on the back.
- Bottom: keys and encoder on the front; charger, battery connector, power switch and USB-C on the back.
- Track 0.16 mm, power 0.3 mm, port traces 0.35 mm, clearance 0.15 mm, vias 0.6 / 0.3 mm.
- The board file holds 2,673 track segments and 1,050 vias, of which about 800 are ground vias.
- Two test points planned for the LO and RF source nets were removed. They sat 100 mm away and
  turned both nets into long stubs. Probe those nets at C11 and C12.
- The front of the board under the screen carries tracks and vias. The screen's metal back needs
  an insulating layer or spacing.

## 8. Case

A first draft is in `case/`, generated by `scripts/case.py`.

- 80 x 156 x 26.4 mm, two shells split on the N-jack axis.
- Hooded screen window, 5 key caps, encoder hole.
- Openings for USB-C, microSD and the power switch. Pin holes for BOOT and RESET.
- Battery cradle for an 8 x 50 x 60 mm cell.
- Screen and N-jack sizes are assumptions. They are set at the top of `scripts/case.py`.
- No draft angles yet.
- Battery position and case fit were not designed together with the board.

## 9. What was checked

Checked by script, all passing at the time each check was run:

- Design netlist: every pad has a net, no single-pin nets, every footprint pad matches the pin list.
- Part numbers against a distributor catalog snapshot, as described in section 6.
- The schematic's exported netlist equals the design netlist (153 nets, 0 differences).
- The board's pad-to-net assignment equals the design netlist (153 nets, 0 differences).
- KiCad design rule check on the routed board: **0 unconnected items, 0 clearance, short, hole or edge errors.**
- After Q104 was added, the board was checked again: 0 unconnected, 0 clearance errors, pad nets
  match the design. The Q104 change added one net (BATT_RAW), so the netlist file here lists 154 nets.

About the DRC report in `docs/`: its header names the board file from before Q104 was added. The
report for the check after Q104 is not in this folder.

What the rule check still lists, and why it is left (counts from the included report, 233 entries):

- 199 "footprint differs from library" notices. The check has no library table to compare with. Not a board fault.
- 27 silkscreen notices (text over pads, over other silkscreen, or near the edge). Cosmetic; the fab clips silkscreen.
- 7 "thermal relief has one spoke" warnings on ground pads. The pads are connected.

Checked by eye: each copied H4 value against the Rev 4.4 PDF, the processor pin numbers against
JLCPCB's symbol, and pictures of the placed and routed board.

Pin-outs checked against JLCPCB's own symbol for each part number, all matching the design:
BQ24073 (charger), ME6211 (3.3 V regulators), ME2135 (5 V boost), XC6206 (clock supply),
ESP32-C3-WROOM-02, DM3AT card socket signals, MSK12C02 slide switch pads, STM32F303RET6.

TCXO 1XTW26000MAA: output, supply and ground pins match. Pin 1 is labeled OE# in JLCPCB's symbol
and is left unconnected here, as the H4 does with its pin 1.

Placement data was corrected against JLCPCB's assembly preview: rotations for U3, U4, U5, U9, U10,
U11, U101, U102, U103, U105, D1, D101, D102, Y1, Q102, J104, J105, and a 1.46 mm position offset
for the USB-C socket. All were checked again in the preview afterward. The placement file and the
export script that holds the correction table are held back with the fabrication outputs.

## 10. What was not checked, and known weak points

- **RF layout is autorouted.** Port traces are 0.35 mm, a width estimated for 50 ohms on JLCPCB's
  standard 4-layer stack. The impedance was not calculated against the actual stack-up, and
  controlled impedance was not specified. The N pad is much wider than the trace, which is a
  mismatch at UHF. Bridge, mixer and LO routing are not symmetric or length-matched.
  RF source net: 23 mm. LO distribution: 21 mm with 2 vias.
- **No simulation or measurement.** Isolation, port match and dynamic range are unknown.
- **Never built.** The board has not been ordered, assembled or powered.
- **No electrical rule check.** KiCad 7's command line has no ERC, and the schematic here is a
  generated pin table without pin types. A KiCad ERC was NOT run. What was run instead: no
  single-pin nets, footprint pad names match the pin tables, board pads match the netlist.
  Opening the project in KiCad 8 or later and running ERC there remains worth doing.
- **Passive placement is automatic.** Decoupling capacitors are near their chips but not
  hand-optimized. The MCLK line is about 80 mm long because its test point is far from the codec.
- **Placement rotations for assembly** start from KiCad's values. An assembler's preview must be
  checked part by part; per-package corrections are often needed (SOT-23, SOIC, QFN, LQFP, connectors).
- **Mixer rotation is NOT confirmed.** The placement value for the mixers (+90 degrees) was set
  by analogy, not checked.
- **Footprints not verified against datasheets:** the N edge launch (generic), the shield frame
  land (no part chosen), the FPC connector orientation and pin-1 side (needs the panel in hand),
  the encoder, and the battery connector polarity against the chosen pack.
- **TCXO pin 1.** It is left open. The datasheet must confirm that an open pin 1 leaves the output running.
- **Reverse-battery protection** is not bench-tested (section 4).
- **The NE602A substitute** is unproven in this circuit.
- **ESD diodes on the ports.** Their effect on the measurement is not measured.
- **Processor supply channel** is not verified (section 6).
- **Case.** First draft on assumed sizes (section 8).
- **Fabrication outputs made before the Q104 change are out of date.** Gerbers, parts list and
  placement file all changed with Q104.
- **Scripts.** They are a record of how the files were made, not a one-command build (section 10a).

**Mixer acceptance test, for whoever first builds one.** Raw OPEN, SHORT and LOAD must read far
apart. The PORT 2 floor with nothing connected should be past 60 dB. Compare with a known H4.
These are pass criteria for a future bench test, not results.

### 10a. The scripts

`scripts/design.py` is the single source for parts and connections. The other scripts read it.

| Script | What it does |
|---|---|
| `design.py` | parts, footprints, part numbers, pin-to-net tables |
| `check.py` | netlist and footprint pad checks, catalog check |
| `gen.py` | writes the BOM files and the netlist text |
| `gen_sch.py` | writes the pin-table schematic |
| `build.py` | creates the board: fixed placement for the main parts, automatic placement for the rest, outline, slot, ground plane, project rules |
| `prefan.py` | ground fan-out vias, then export for an external autorouter (Specctra `.dsn`) |
| `stitch.py` | helper: grid router for short manual routes, ground vias |
| `finish.py` | imports the autorouter result (`.ses`), reroutes a few codec, RF source and LO connections, adds ground stitching and zones, runs the rule check |
| `addq104.py` | adds Q104 to the routed board |
| `case.py` | builds the case with CadQuery |

Limits:

- The scripts use working file names (`vna.kicad_pcb`, `vna_routed.kicad_pcb`, `out/`) in the
  current directory. The published KiCad files carry different names.
- `check.py` and `gen.py` need a catalog snapshot database that is not included.
- `finish.py` needs the autorouter result file, which is not included.
- `check.py` and `build.py` expect the KiCad footprint libraries in `/usr/share/kicad/footprints/`.
- The scripts have been syntax-checked in this layout. They have not been run in this layout.

## 11. Open items

These must close before the layout can be called final.

1. **Screen panel.** The connector copies the H4 pin-out (40-pin, 0.5 mm, ST7796S, 4-wire SPI,
   resistive touch). No datasheet has been found for one specific 4.0 inch IPS panel with this
   pin-out, so no panel is fixed yet. Needed: one part number with a drawing, to confirm the
   pin-out, which side pin 1 is on, the backlight current, and the outline for the case.
   Revision A keeps the H4-style 40-pin 4.0 inch ST7796S panel so the board is unchanged. A
   sunlight-readable (transflective) or bright IPS panel would be a later revision.
2. **N connector part.** The footprint is a generic edge launch for a 25.4 mm 4-hole flange
   jack. The exact jack (pin diameter and length) has to be chosen and the pad checked against it.
3. **Mixer supply**, and the mixer placement rotation.
4. **Hardware license.** Set: CERN-OHL-S v2. See section 2.
5. **Battery.** A protected single cell with a JST-PH plug. Capacity and size set the case.
   Polarity must be checked against the chosen pack.
6. **Wireless firmware.** The ESP32 needs its own small program. None exists yet.
7. **Shield.** No frame or lid part is chosen for the solder land.
8. **RF layout review.** Trace impedance, the N launch, and the symmetry of the bridge, mixer and LO routing.
9. **Electrical rule check** in KiCad 8 or later.
10. **TCXO pin 1**, **TIM8 alternate function number**, **reverse-battery behavior with USB power**,
    and **processor supply channel**, as described above.
11. **Firmware board target** for the STM32F303xE (section 3).

## 12. Recommendation

Someone with RF layout experience should review the schematic and layout before any board is
ordered. Revision A is a prototype for one bench (a batch of 5 boards), not a product.

## Credits

- NanoVNA by edy555 (https://github.com/ttrftech/NanoVNA).
- NanoVNA-H and NanoVNA-H4 hardware by hugen79 (https://github.com/hugen79/NanoVNA-H). The RF and audio core of this
  board is copied value for value from his NanoVNA-H4 Rev 4.4 schematic (section 4). The board layout is new: none of
  his board files were used.
- NanoVNA-D firmware by DiSlord.
- DipStick firmware by Dude Tested and its contributors.
