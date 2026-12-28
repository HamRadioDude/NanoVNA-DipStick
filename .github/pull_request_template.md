## What this changes

<!-- What does it do, and why? Screenshots from the simulator (tools/sim/out) are great. -->

## Checklist

- [ ] One change per pull request (a fix and a new feature go in two)
- [ ] Says whether it is a **fix** or a **feature**. Features wait for the next feature round while the project is on fixes for DipStick 2.0, and are built for every model, not one
- [ ] Builds: `make TARGET=F303` (H4), `make TARGET=F072` (Lite), or `make -C NANOVNA_F_V2` (F V2)
- [ ] Says which unit it was tried on, or that it was only run in the simulator
- [ ] The simulator tests pass (`tools/sim`), and new behaviour has a test
- [ ] Still fits: the automatic check shows firmware and fixed RAM under their limits
- [ ] No personal information or local paths in the code or commits

By opening this pull request you agree to license your contribution under
GPL v3 or later, like the rest of DipStick.
