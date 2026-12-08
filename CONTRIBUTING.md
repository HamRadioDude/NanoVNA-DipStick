# Contributing to DipStick

Thanks for helping! Bug reports, testing on different H4s, docs fixes and code
are all welcome. Every contribution is credited in the changelog, the release
notes and the README.

## Reporting a bug

Use the **Bug report** form under Issues. The most useful details:

- the DipStick version (Settings → About)
- the H4 hardware version from the back label (for example 4.3_MS, 4.4_ZK)
- for flashing problems: the NVM size STM32CubeProgrammer shows, and the log
- a photo of the screen

## Sending code

1. Fork the repository and make a branch.
2. Build: `make TARGET=F303` (needs `arm-none-eabi-gcc`, tested with 13.2).
3. Test on a PC with the simulator. It runs the real DipStick code against a
   simulated antenna, calibration parts, jog, touch and screen:
   ```
   cd tools/sim
   gcc -O1 -w -I../.. -I../../vna_modules -o dt_sim dt_sim.c \
       ../../vna_modules/dt_screens.c ../../vna_modules/dt_gfx.c ../../vna_modules/dt_fonts.c -lm
   mkdir -p out && ./dt_sim
   ```
   It must end with `ALL PASSED`. Screenshots of every screen land in `out/`.
4. Add a simulator test for anything new (see how the existing ones in
   `tools/sim/dt_sim.c` drive the jog, keys and touch).
5. Open a pull request. GitHub builds it and runs the tests automatically, and
   reports the firmware size and RAM use.

## House rules

- **Space is tight.** The firmware has room to grow before the calibration
  area, but fixed RAM must stay under **32 KB**: that is all an H4 whose chip
  reports 128 KB is guaranteed, and the build stops if it goes over. Small,
  focused changes are easiest to accept.
- **Keep the screens simple.** DipStick answers "is my antenna (or cable)
  good, and what do I change?" Features that help with that fit best.
- **Don't break saved data.** Calibrations, settings and saved results must
  survive an update. If you need a setting, look at how existing ones are
  stored in `config._reserved` before adding one.
- **No personal information or local paths** in code, comments or commits.
- Text on screen: short, plain English, no jargon where a plain word works.

## License

DipStick is GPL v3 or later, like NanoVNA-D. By sending a pull request you
agree to license your contribution the same way.
