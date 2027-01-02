# DipStick VNA: questions people ask

Most of these came from the comments on the Short and from Discussion 487. The short answer to many of them is in the
README under "How we decide what goes in": one question decides it, is it good for most people?

## About the project

**Is this just a quick AI project?** AI tools do help me build it, and the front page says so. But the ideas are what
matter to me: a learning mode that explains the theory in plain words and then walks you through the measurement, with
the guided screens, the advanced screens and the original NanoVNA-D screens all in one unit. I have not seen a handheld
VNA that teaches as it measures, and I think it could help a lot more hams put a VNA to real use. It is also why the
design is published for review before anything is built: nothing here is trusted until people with RF experience have
checked it.

## Buying and timing

**When can I buy one?** I cannot give a time frame yet. Revision A has not been reviewed or built. When the project is
ready to be sold, it will be announced here, and I will have some for sale too.

**Someone is selling one already. Should I buy it?** No. Anyone selling one today is selling you an untested and probably
non-working device.

**Should I wait for this, or buy a NanoVNA now?** Do not wait. There is no time frame, and DipStick runs today on units
you can buy now.

**What happens to DipStick on the NanoVNA I own?** It carries on. This concept does not replace it.

**What will it cost?** Not known yet. The aim is a budget unit.

**Will there be a Kickstarter?** Maybe. When it is near ready, and if there is enough interest, I would be happy to run
one. It would help with the cost of an injection-molded case.

## Connectors

**Why type N? Why not SMA, BNC or SO-239?** No connector pleases everyone. SMA sockets wear out with daily use. Type N is
made to be connected again and again, it bolts to the case, and it is good well beyond this unit's range. It does cost a
little more. Adapters from N to SMA, BNC and SO-239 are cheap and easy to find: fit one and leave it on.

**Can there be an SMA or BNC version, or a port that swaps?** Not from this project. One connector means one board and one
case, and that keeps the cost down. The design is open, so anyone may build that version from it.

## What it measures

**Why does it stop at about 1.5 GHz? Why not 3, 4 or 6 GHz?** See "Why revision A stops at about 1.5 GHz" in the README.
In short: it builds on the radio section of hugen79's NanoVNA-H4, and going higher takes a new RF design.

**Will it have a lower noise floor than a NanoVNA-H4?** Nobody knows until one is built and measured. The radio section is
the H4's, so expect about what an H4 does. The board adds a shield frame over the radio section, with the aim of better
isolation. That is an aim and not a measurement.

**Will it have built-in attenuators?** Not in revision A.

**Will it be a spectrum analyzer, a signal generator or a power meter too?** No. It is a VNA and nothing else. A power
meter would not fit in any case: a VNA's ports cannot take transmit power.

## Screen, case and power

**Will the screen be readable outdoors? Is it a real touchscreen?** That is the goal: a 4.0 inch IPS touch screen you can
read outdoors. No panel is chosen yet. See "The screen" in the README.

**Will the case be metal?** Not in this revision. The first case is 3D printed, so anyone can make one, and my goal for
the units I sell is an injection-molded case. The shielding is a frame over the radio section on the board.

**Can I change the battery?** The battery is one protected lithium cell on a plug, so it can be replaced by opening the
case. There is no battery door, and the exact cell is not chosen yet.

**Can I always get it into update mode?** Yes. The board has BOOT and RESET buttons and a programming header, and the case
has pin holes for both buttons.

**Will it have Bluetooth or Wi-Fi?** The board carries a module for both, switched off by default. No software for it
exists yet.

## Firmware ideas

**Will it have a matching network calculator, impedance in plain words, or a transformer check?** Those are firmware
ideas, and room for ideas like them is the point of the extra memory. None of them is a promise. See "What the extra
memory is for" in the README.

**Could it speak or beep its readings, for hams who cannot see the screen well?** There is no speaker on revision A. It
is a good idea, and I will note it on the list of ideas.

## Rules

**Will this need an FCC ID?** From my research, I am under the impression that it will not need an FCC ID of its own. That
is my reading and not legal advice, and it will be checked with a test lab before any unit is sold. The rules I am going by
are in Title 47 of the Code of Federal Regulations, Part 15:

- **§ 15.103, Exempted devices.** It lists devices that answer only to the general conditions of operation in §§ 15.5 and
  15.29 and are exempt from the specific technical standards of Part 15. Paragraph (c) is the one that fits a VNA:
  "A digital device used exclusively as industrial, commercial, or medical test equipment."
- **§ 15.103(i).** Equipment that holds more than one device is exempt only if every device in it meets the criteria. That
  matters here, because the board also carries a Wi-Fi and Bluetooth module.
- **§ 15.212, Modular transmitters.** The wireless module on the board, an ESP32-C3-WROOM-02, is sold with its own FCC
  certification as a module. A product with a certified module inside carries a label that refers to it, in words such as
  "Contains FCC ID: XYZMODEL1", with the module's own number in place of the example.
- **§ 15.5** applies to every device, exempt or not: it must not cause harmful interference, and it must stop operating if
  it does.

Two things are not settled. One is whether a handheld sold to radio amateurs counts as "industrial, commercial, or medical"
test equipment. The other is what the rest of the board needs once a radio module is on it, which is often a Supplier's
Declaration of Conformity and not an FCC ID. Other countries have their own rules.

The full text is at [§ 15.103](https://www.ecfr.gov/current/title-47/chapter-I/subchapter-A/part-15/subpart-B/section-15.103)
and [§ 15.212](https://www.ecfr.gov/current/title-47/chapter-I/subchapter-A/part-15/subpart-C/section-15.212). Rules change,
so read them there.
