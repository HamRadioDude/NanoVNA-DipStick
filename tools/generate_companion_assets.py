#!/usr/bin/env python3
"""Export the LCD bitmap fonts and Dude Tested theme data for a companion UI."""

from __future__ import annotations

import argparse
import json
import os
import re
import shlex
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
FONT_SOURCES = (
    ("1x", Path("vna_modules/dt_fonts.c"), 1.0),
    ("1.5x", Path("NANOVNA_F_V2/dt_fonts_x15.c"), 1.5),
)
FONT_UNICODE = {
    0x01: "↓",
    0x02: "↑",
    0x7F: "Ω",
    0x80: "·",
    0x81: "−",
    0x82: "°",
    0x83: "–",
    0x84: "★",
}
THEME_FIELDS = (
    "bg", "panel", "text", "strong", "muted", "para", "border", "rule",
    "accent", "accent_text", "on_accent", "good", "warn", "trace_color",
    "band_fill", "two_line",
)
FONT_PROFILE = {
    "dt_font_huge": "large numeric readout",
    "dt_font_title": "screen and section titles",
    "dt_font_big": "large labels and values",
    "dt_font_body": "regular body text",
    "dt_font_bodyb": "bold body text and soft keys",
    "dt_font_small": "compact labels and status text",
    "dt_font_smallb": "compact bold labels",
    "dt_font_star16": "small rating star",
    "dt_font_star24": "large rating star",
}


def write_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def compiler_command(value: str) -> list[str]:
    command = shlex.split(value)
    if not command:
        raise ValueError("The C compiler command cannot be empty")
    return command


def compile_host_program(cc: list[str], output: Path, *sources: Path) -> None:
    command = [
        *cc,
        "-std=c11",
        "-O2",
        "-I",
        str(ROOT),
        "-I",
        str(ROOT / "vna_modules"),
        "-o",
        str(output),
        *(str(ROOT / source) for source in sources),
    ]
    subprocess.run(command, cwd=ROOT, check=True)


def export_font_dump(cc: list[str], source: Path) -> dict:
    with tempfile.TemporaryDirectory(prefix="dipstick-font-export-") as temp_dir:
        executable = Path(temp_dir) / "font_dump"
        compile_host_program(cc, executable, Path("tools/dtfont_companion_dump.c"), source)
        result = subprocess.run([str(executable)], cwd=ROOT, check=True, capture_output=True, text=True)
    dump = json.loads(result.stdout)
    if dump.get("format") != "dipstick-bitmap-font-dump-v1":
        raise ValueError(f"Unexpected bitmap font dump from {source}")
    actual_names = {font["name"] for font in dump["fonts"]}
    if actual_names != set(FONT_PROFILE):
        raise ValueError(f"Unexpected font set in {source}: {sorted(actual_names)}")
    return dump


def _glyph_character(code: int) -> str:
    if code in FONT_UNICODE:
        return FONT_UNICODE[code]
    if 0x20 <= code <= 0x7E:
        return chr(code)
    return ""


def write_rgba_png(path: Path, width: int, height: int, rgba: bytearray) -> None:
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    stride = width * 4
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        start = y * stride
        rows.extend(rgba[start:start + stride])
    data = b"\x89PNG\r\n\x1a\n"
    data += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    data += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
    data += chunk(b"IEND", b"")
    path.write_bytes(data)


def write_font_atlas(font: dict, directory: Path, scale: float) -> None:
    glyphs = font["glyphs"]
    atlas_width = 1024
    x = y = row_height = 1
    used_width = 1
    placements = []
    for glyph in glyphs:
        glyph["character"] = _glyph_character(glyph["code"])
        width, height = glyph["width"], glyph["height"]
        if not width or not height:
            placements.append(None)
            continue
        if width + 2 > atlas_width:
            raise ValueError(f"Glyph {glyph['code']} in {font['name']} exceeds the atlas width")
        if x + width + 1 > atlas_width:
            x = 1
            y += row_height + 1
            row_height = 0
        if len(glyph["pixels"]) != width * height:
            raise ValueError(f"Invalid pixel data for {font['name']} glyph {glyph['code']}")
        placements.append((x, y))
        x += width + 1
        row_height = max(row_height, height)
        used_width = max(used_width, x)

    atlas_height = y + row_height + 1
    atlas_width = used_width
    rgba = bytearray(atlas_width * atlas_height * 4)
    for glyph, placement in zip(glyphs, placements):
        if placement is None:
            continue
        width, height = glyph["width"], glyph["height"]
        px, py = placement
        for index, value in enumerate(glyph["pixels"]):
            alpha = int(value, 16) * 17
            if alpha:
                gx, gy = index % width, index // width
                offset = ((py + gy) * atlas_width + px + gx) * 4
                rgba[offset:offset + 4] = bytes((255, 255, 255, alpha))
        glyph["atlas"] = {"x": placement[0], "y": placement[1], "width": width, "height": height}
        glyph.pop("pixels")

    atlas_path = directory / f"{font['name']}.png"
    atlas_path.parent.mkdir(parents=True, exist_ok=True)
    write_rgba_png(atlas_path, atlas_width, atlas_height, rgba)

    metadata = {
        "format": "dipstick-companion-bitmap-font-v1",
        "name": font["name"],
        "description": FONT_PROFILE[font["name"]],
        "source": "LCD firmware bitmap tables",
        "bitmapScale": scale,
        "pixelFormat": "RGBA atlas; white pixels with 4-bit glyph coverage in alpha",
        "metricUnits": {
            "glyphBoundsOffsetsAdvance": "physical bitmap pixels",
            "lineHeightAscent": "logical layout pixels",
        },
        "lineHeight": font["height"],
        "lineHeightBitmapPixels": int(font["height"] * scale),
        "ascent": font["ascent"],
        "ascentBitmapPixels": int(font["ascent"] * scale),
        "rleInFirmware": bool(font["rle"]),
        "atlas": atlas_path.name,
        "glyphs": glyphs,
    }
    write_json(directory / f"{font['name']}.json", metadata)


def write_companion_fonts(cc: list[str], root: Path) -> dict:
    fonts_root = root / "companion" / "fonts"
    variants = []
    for variant, source, scale in FONT_SOURCES:
        dump = export_font_dump(cc, source)
        variant_dir = fonts_root / variant
        for font in dump["fonts"]:
            write_font_atlas(font, variant_dir, scale)
        manifest = {
            "format": "dipstick-companion-font-set-v1",
            "displayScale": scale,
            "source": source.as_posix(),
            "fonts": [
                {"name": font["name"], "metadata": f"{font['name']}.json", "atlas": f"{font['name']}.png"}
                for font in dump["fonts"]
            ],
        }
        write_json(variant_dir / "fonts.json", manifest)
        variants.append({"directory": variant, "displayScale": scale, "fontCount": len(dump["fonts"])})
    write_json(fonts_root / "fonts.json", {"format": "dipstick-companion-font-index-v1", "variants": variants})
    license_path = ROOT / "vna_modules/FONTS-LICENSE.md"
    (fonts_root / "LICENSES.md").write_text(license_path.read_text(encoding="utf-8"), encoding="utf-8")
    (fonts_root / "README.md").write_text(
        "# Companion bitmap fonts\n\n"
        "These atlases and glyph metrics are exported from the same generated bitmap tables used by the LCD firmware. "
        "They are not installable desktop fonts: render glyphs from the PNG alpha atlas using the matching JSON metrics. "
        "The `1x` set matches the H4 and 2.8-inch layout bitmaps; `1.5x` matches the denser F V2 LCD bitmaps. "
        "Glyph `code` values are the firmware byte codes, and `character` provides their Unicode mapping where one exists. "
        "Glyph bounds, offsets, advances and atlas coordinates are physical bitmap pixels; line height and ascent are logical layout pixels. "
        "The firmware SD-card files remain in `../dipstick/fonts/`. See `LICENSES.md` for the upstream font notices.\n",
        encoding="utf-8",
    )
    return variants


def write_dipstick_fonts(cc: list[str], root: Path) -> None:
    target = root / "dipstick" / "fonts"
    target.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dipstick-font-pack-") as temp_dir:
        executable = Path(temp_dir) / "font_pack"
        compile_host_program(cc, executable, Path("tools/dtfont_pack.c"), Path("vna_modules/dt_fonts.c"))
        subprocess.run([str(executable), str(target)], cwd=ROOT, check=True)


def rgb565(r: int, g: int, b: int) -> tuple[int, str]:
    value = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
    r8 = ((value >> 11) & 0x1F) * 255 // 31
    g8 = ((value >> 5) & 0x3F) * 255 // 63
    b8 = (value & 0x1F) * 255 // 31
    return value, f"#{r8:02X}{g8:02X}{b8:02X}"


def parse_themes(source: str) -> list[dict]:
    match = re.search(r"const\s+dt_theme_t\s+dt_themes\[DT_THEME_COUNT\]\s*=\s*\{(.*?)\n\};", source, re.S)
    if not match:
        raise ValueError("Could not find dt_themes in dt_screens.c")
    entries = re.findall(r'\{\s*"([^\"]+)"\s*,(.*?)\},', match.group(1), re.S)
    themes = []
    for name, body in entries:
        colors = re.findall(r"DT_RGB\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", body)
        if len(colors) != len(THEME_FIELDS):
            raise ValueError(f"Theme {name} has {len(colors)} colors; expected {len(THEME_FIELDS)}")
        palette = {}
        for role, rgb in zip(THEME_FIELDS, colors):
            packed, css = rgb565(*(int(channel) for channel in rgb))
            palette[role] = {"css": css, "rgb565": f"0x{packed:04X}"}
        slug = re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")
        themes.append({"id": slug, "name": name, "palette": palette})
    if len(themes) != 5:
        raise ValueError(f"Found {len(themes)} themes; expected 5")
    return themes


def parse_screens(header: str) -> list[dict]:
    match = re.search(r"enum\s*\{\s*(DT_SCR_MENU.*?)\n\s*\};", header, re.S)
    if not match:
        raise ValueError("Could not find the DT_SCR screen enum")
    screens = []
    next_id = 0
    for line in match.group(1).splitlines():
        found = re.match(r"\s*(DT_SCR_[A-Z0-9_]+)(?:\s*=\s*(\d+))?\s*,?\s*//\s*(.*?)\s*$", line)
        if not found:
            continue
        name, explicit_id, description = found.groups()
        screen_id = int(explicit_id) if explicit_id is not None else next_id
        screens.append({"id": screen_id, "name": name.removeprefix("DT_SCR_"), "description": description.strip()})
        next_id = screen_id + 1
    if not screens:
        raise ValueError("No LCD screens were exported")
    return screens


def check_layout_source(header: str) -> None:
    required = {
        "DT_STATUS_H": {"22"},
        "DT_KEYS_Y": {"468", "(DT_H - 36)", "444"},
        "DT_KEYS_H": {"(DT_H - DT_KEYS_Y)"},
        "DT_MENU_ROW_H": {"36"},
        "DT_HERO_H": {"(DT_SMALL ? 92 : 100)"},
        "DT_CHOKE_ROW_H": {"30"},
        "DT_CAL_ROWS_Y": {"224"},
        "DT_CAL_ROW_H": {"38"},
        "DT_CHECK_ROW_H": {"29"},
        "DT_CHART_Y": {"96", "116"},
        "DT_CHART_H": {"188", "296"},
        "DT_CHART_PX": {"10", "12"},
        "DT_CHART_PY": {"(DT_CHART_Y + 4)"},
        "DT_CHART_PW": {"220", "296"},
        "DT_CHART_PH": {"162", "270"},
        "DT_KP_Y": {"(DT_SMALL ? 100 : 128)"},
        "DT_KP_ROW_H": {"(DT_SMALL ? 46 : 76)"},
        "DT_LIST_ROW_H": {"(DT_SMALL ? 30 : 38)"},
    }
    for name, expected in required.items():
        values = {
            re.sub(r"\s+", " ", value.strip())
            for value in re.findall(rf"^\s*#define\s+{name}\s+([^/\n]+)", header, re.M)
        }
        if values != expected:
            raise ValueError(f"Layout source changed for {name}: found {sorted(values)}, expected {sorted(expected)}")


def lcd_profiles() -> list[dict]:
    definitions = (
        ("h4-4-inch", 320, 480, 1.0, False, False),
        ("f-v2-4-inch", 320, 532, 1.5, False, True),
        ("v2-2.8-inch", 240, 320, 1.0, True, False),
    )
    profiles = []
    for name, width, height, scale, small, fv2 in definitions:
        keys_y = 468 if fv2 else height - 36 if small else 444
        compact = {
            "statusBarHeight": 22,
            "menuRowHeight": 36,
            "listRowHeight": 30 if small else 38,
            "checkRowHeight": 29,
            "heroHeight": 92 if small else 100,
            "keysY": keys_y,
            "keysHeight": height - keys_y,
            "chart": {
                "x": 10 if small else 12,
                "y": 96 if small else 116,
                "width": 220 if small else 296,
                "height": 188 if small else 296,
                "plotX": 10 if small else 12,
                "plotY": 100 if small else 120,
                "plotWidth": 220 if small else 296,
                "plotHeight": 162 if small else 270,
            },
            "keypad": {"columns": 3, "rows": 4, "y": 100 if small else 128, "rowHeight": 46 if small else 76},
        }
        profiles.append({
            "id": name,
            "coordinateSystem": "logical LCD pixels",
            "layout": {"width": width, "height": height},
            "physical": {"width": round(width * scale), "height": round(height * scale)},
            "pixelScale": scale,
            "smallDisplayLayout": small,
            "components": compact,
        })
    return profiles


def design_tokens(theme: dict) -> dict:
    return {
        "format": "dipstick-companion-design-tokens-v1",
        "theme": theme["id"],
        "colors": theme["palette"],
        "typography": {
            "rendering": "LCD bitmap atlas; use the companion font manifest rather than browser text metrics",
            "families": {name.removeprefix("dt_font_"): name for name in FONT_PROFILE},
        },
        "shape": {"cornerRadius": 0, "outlineWidth": 1, "selectionBarWidth": 6},
        "spacing": {"softKeyGap": 4, "softKeyInsetX": 2, "softKeyInsetTop": 4, "listTextLeft": 18},
    }


def controls_data(theme: dict, profiles: list[dict]) -> dict:
    return {
        "format": "dipstick-companion-controls-v1",
        "theme": theme["id"],
        "components": {
            "statusBar": {
                "height": "layout.components.statusBarHeight",
                "brandBlock": {"x": 0, "width": 26, "background": "accent", "foreground": "on_accent"},
                "title": {"font": "dt_font_small", "color": "accent_text"},
                "helpButton": {"size": [15, 15], "border": "muted"},
                "bottomRule": "border",
            },
            "listRow": {
                "height": "layout.components.listRowHeight",
                "labelFont": "dt_font_body",
                "valueFont": "dt_font_body",
                "separator": "rule",
                "selected": {"background": "panel", "leadingBarWidth": 6, "leadingBar": "accent"},
            },
            "softKeys": {
                "maxCount": 5,
                "positioning": "equal-width; a flagged primary action receives twice the width",
                "smallDisplayOverflow": "redistribute width using label widths when equal-width labels do not fit",
                "y": "layout.components.keysY",
                "height": "layout.components.keysHeight",
                "buttonInset": [2, 4, 2, 3],
                "secondary": {"background": "panel", "border": "border", "text": "accent_text"},
                "primary": {"background": "accent", "text": "on_accent"},
            },
            "keypad": {"grid": "layout.components.keypad", "columns": 3, "rows": 4, "order": ["1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "backspace"]},
            "chart": {"plotArea": "layout.components.chart", "trace": "trace_color", "grid": "rule", "marker": "accent"},
            "statusValues": {"good": "good", "warning": "warn", "muted": "muted"},
        },
        "profiles": [profile["id"] for profile in profiles],
    }


def css_for(theme: dict) -> str:
    palette = theme["palette"]
    lines = [":root {"]
    for role, color in palette.items():
        lines.append(f"  --dt-{role.replace('_', '-')}: {color['css']};")
    lines.extend([
        "  --dt-font-renderer: dipstick-bitmap-atlas;",
        "  --dt-outline-width: 1px;",
        "  --dt-corner-radius: 0px;",
        "}",
        ".dt-lcd { background: var(--dt-bg); color: var(--dt-text); }",
        ".dt-status-bar { height: 22px; border-bottom: 1px solid var(--dt-border); }",
        ".dt-status-brand, .dt-primary-key { background: var(--dt-accent); color: var(--dt-on-accent); }",
        ".dt-panel, .dt-selected-row, .dt-secondary-key { background: var(--dt-panel); }",
        ".dt-selected-row { border-inline-start: 6px solid var(--dt-accent); }",
        ".dt-secondary-key { border: 1px solid var(--dt-border); color: var(--dt-accent-text); }",
        ".dt-rule { border-color: var(--dt-rule); }",
        ".dt-good { color: var(--dt-good); }",
        ".dt-warning { color: var(--dt-warn); }",
        ".dt-trace { color: var(--dt-trace-color); }",
        "/* Text glyphs are rendered from the matching companion bitmap atlas. */",
        "",
    ])
    return "\n".join(lines)


def preview_svg(theme: dict, profile: dict) -> str:
    colors = {role: value["css"] for role, value in theme["palette"].items()}
    soft_y = profile["components"]["keysY"]
    soft_h = profile["components"]["keysHeight"]
    width, height = profile["layout"]["width"], profile["layout"]["height"]
    if width != 320 or height != 480:
        width, height = 320, 480
        soft_y, soft_h = 444, 36
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 320 480" role="img" aria-label="{theme['name']} LCD theme sample">
  <rect width="320" height="480" fill="{colors['bg']}"/>
  <rect width="320" height="21" fill="{colors['bg']}" stroke="{colors['border']}"/>
  <rect width="26" height="21" fill="{colors['accent']}"/>
  <text x="13" y="15" text-anchor="middle" fill="{colors['on_accent']}" font-family="monospace" font-size="10" font-weight="bold">DT</text>
  <text x="34" y="15" fill="{colors['accent_text']}" font-family="monospace" font-size="10">{theme['name']} THEME</text>
  <text x="278" y="15" fill="{colors['text']}" font-family="monospace" font-size="9">20m</text>
  <rect x="12" y="34" width="296" height="100" fill="{colors['panel']}" stroke="{colors['border']}"/>
  <text x="24" y="55" fill="{colors['muted']}" font-family="monospace" font-size="10">ANTENNA CHECK</text>
  <text x="24" y="106" fill="{colors['strong']}" font-family="monospace" font-size="42" font-weight="bold">1.24</text>
  <text x="192" y="104" fill="{colors['good']}" font-family="monospace" font-size="12">GOOD</text>
  <rect x="0" y="146" width="320" height="37" fill="{colors['panel']}"/>
  <rect x="0" y="146" width="6" height="36" fill="{colors['accent']}"/>
  <text x="18" y="169" fill="{colors['text']}" font-family="monospace" font-size="12">20m</text>
  <text x="302" y="169" text-anchor="end" fill="{colors['accent_text']}" font-family="monospace" font-size="12">14.200 MHz</text>
  <line x1="0" y1="183" x2="320" y2="183" stroke="{colors['rule']}"/>
  <text x="18" y="210" fill="{colors['muted']}" font-family="monospace" font-size="11">Accent, borders, values and panels follow this theme.</text>
  <line x1="0" y1="{soft_y}" x2="320" y2="{soft_y}" stroke="{colors['accent']}"/>
  <rect x="2" y="{soft_y + 4}" width="102" height="{max(1, soft_h - 7)}" fill="{colors['panel']}" stroke="{colors['border']}"/>
  <text x="51" y="{soft_y + 25}" text-anchor="middle" fill="{colors['accent_text']}" font-family="monospace" font-size="11">MENU</text>
  <rect x="108" y="{soft_y + 4}" width="102" height="{max(1, soft_h - 7)}" fill="{colors['panel']}" stroke="{colors['border']}"/>
  <text x="159" y="{soft_y + 25}" text-anchor="middle" fill="{colors['accent_text']}" font-family="monospace" font-size="11">BAND</text>
  <rect x="214" y="{soft_y + 4}" width="104" height="{max(1, soft_h - 7)}" fill="{colors['accent']}"/>
  <text x="266" y="{soft_y + 25}" text-anchor="middle" fill="{colors['on_accent']}" font-family="monospace" font-size="11">TARGET</text>
</svg>
'''


def write_theme_bundle(theme: dict, profiles: list[dict], screens: list[dict], root: Path) -> None:
    directory = root / "companion" / "theme" / "dipstick" / theme["id"]
    directory.mkdir(parents=True, exist_ok=True)
    layout = {"format": "dipstick-companion-layout-v1", "theme": theme["id"], "source": "vna_modules/dt_screens.h and dt_gfx.h", "profiles": profiles}
    write_json(directory / "theme.json", {"format": "dipstick-companion-theme-v1", **theme})
    write_json(directory / "layout.json", layout)
    write_json(directory / "controls.json", controls_data(theme, profiles))
    write_json(directory / "design-tokens.json", design_tokens(theme))
    write_json(directory / "screens.json", {"format": "dipstick-companion-screen-catalog-v1", "screens": screens})
    (directory / "theme.css").write_text(css_for(theme), encoding="utf-8")
    (directory / "preview.svg").write_text(preview_svg(theme, profiles[0]), encoding="utf-8")


def write_companion_readme(directory: Path) -> None:
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "README.md").write_text(
        "# DipStick companion assets\n\n"
        "This directory contains web-ready resources exported from the Dude Tested LCD implementation. "
        "The bitmap font atlases use the firmware glyph shapes and metrics; they are intended for a canvas or equivalent bitmap-font renderer, not `@font-face`. "
        "Each directory under `theme/dipstick/` contains the five LCD theme roles, shared layout profiles, control styling, design tokens, a screen catalog, CSS variables, and a small SVG style sample. "
        "The layout and control files describe the shared LCD contract and theme styling; dynamic screen contents remain driven by the firmware's screen model.\n\n"
        "Regenerate the companion atlases, firmware SD-card font files, and theme exports from the repository root with:\n\n"
        "```sh\npython3 tools/generate_companion_assets.py\n```\n\n"
        "The generator requires Python 3 and a host C compiler; its PNG writer uses the Python standard library.\n",
        encoding="utf-8",
    )


def generate(sdcard_root: Path, cc: list[str]) -> None:
    write_dipstick_fonts(cc, sdcard_root)
    variants = write_companion_fonts(cc, sdcard_root)
    screens_source = (ROOT / "vna_modules/dt_screens.c").read_text(encoding="utf-8")
    screens_header = (ROOT / "vna_modules/dt_screens.h").read_text(encoding="utf-8")
    graphics_header = (ROOT / "vna_modules/dt_gfx.h").read_text(encoding="utf-8")
    check_layout_source(screens_header)
    required_dimensions = ("#define DT_W 240", "#define DT_W 320", "#define DT_H 320", "#define DT_H 480", "#define DT_H 532")
    if any(dimension not in graphics_header for dimension in required_dimensions):
        raise ValueError("The standard LCD layout dimensions changed; update the companion export profiles")
    themes = parse_themes(screens_source)
    profiles = lcd_profiles()
    screens = parse_screens(screens_header)
    theme_root = sdcard_root / "companion" / "theme" / "dipstick"
    for theme in themes:
        write_theme_bundle(theme, profiles, screens, sdcard_root)
    write_json(theme_root / "index.json", {
        "format": "dipstick-companion-theme-index-v1",
        "themes": [{"id": theme["id"], "name": theme["name"], "directory": theme["id"]} for theme in themes],
    })
    write_companion_readme(sdcard_root / "companion")
    print(f"Exported {len(variants)} companion font variants ({sum(item['fontCount'] for item in variants)} atlases), {len(themes)} LCD themes, and the DIPSTICK/FONTS assets.")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdcard-root", type=Path, default=ROOT / "sdcard", help="output root containing dipstick/ and companion/")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"), help="host C compiler command")
    args = parser.parse_args()
    generate(args.sdcard_root.resolve(), compiler_command(args.cc))


if __name__ == "__main__":
    main()