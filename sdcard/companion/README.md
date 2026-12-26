# DipStick companion assets

This directory contains web-ready resources exported from the Dude Tested LCD implementation. The bitmap font atlases use the firmware glyph shapes and metrics; they are intended for a canvas or equivalent bitmap-font renderer, not `@font-face`. Each directory under `theme/dipstick/` contains the five LCD theme roles, shared layout profiles, control styling, design tokens, a screen catalog, CSS variables, and a small SVG style sample. The layout and control files describe the shared LCD contract and theme styling; dynamic screen contents remain driven by the firmware's screen model.

Regenerate the companion atlases, firmware SD-card font files, and theme exports from the repository root with:

```sh
python3 tools/generate_companion_assets.py
```

The generator requires Python 3 and a host C compiler; its PNG writer uses the Python standard library.
