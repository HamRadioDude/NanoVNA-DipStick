#!/usr/bin/env python3
"""End-to-end checks for the LCD font and theme asset exporter."""

import importlib.util
import json
import struct
import tempfile
import unittest
import zlib
from pathlib import Path


SCRIPT = Path(__file__).with_name("generate_companion_assets.py")
SPEC = importlib.util.spec_from_file_location("generate_companion_assets", SCRIPT)
assets = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(assets)


class CompanionAssetGenerationTest(unittest.TestCase):
    def test_theme_colors_are_extracted_as_rgb565_values(self):
        source = (assets.ROOT / "vna_modules/dt_screens.c").read_text(encoding="utf-8")
        themes = assets.parse_themes(source)

        self.assertEqual([theme["id"] for theme in themes], ["dt", "night", "day", "phosphor", "cb-safe"])
        self.assertEqual(len(themes[0]["palette"]), len(assets.THEME_FIELDS))
        self.assertEqual(themes[0]["palette"]["bg"], {"css": "#000000", "rgb565": "0x0000"})

    def test_generated_png_has_valid_rgba_payload(self):
        with tempfile.TemporaryDirectory(prefix="dipstick-png-test-") as temp_dir:
            path = Path(temp_dir) / "sample.png"
            rgba = bytearray((255, 255, 255, 128))
            assets.write_rgba_png(path, 1, 1, rgba)

            data = path.read_bytes()
            self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
            self.assertEqual(struct.unpack(">II", data[16:24]), (1, 1))
            offset = 8
            compressed = bytearray()
            while offset < len(data):
                length = struct.unpack(">I", data[offset:offset + 4])[0]
                kind = data[offset + 4:offset + 8]
                payload = data[offset + 8:offset + 8 + length]
                crc = struct.unpack(">I", data[offset + 8 + length:offset + 12 + length])[0]
                self.assertEqual(crc, zlib.crc32(kind + payload) & 0xFFFFFFFF)
                if kind == b"IDAT":
                    compressed.extend(payload)
                offset += length + 12
            self.assertEqual(zlib.decompress(compressed), b"\x00\xff\xff\xff\x80")

    def test_complete_export_contains_firmware_and_companion_assets(self):
        with tempfile.TemporaryDirectory(prefix="dipstick-companion-test-") as temp_dir:
            output = Path(temp_dir) / "sdcard"
            assets.generate(output, assets.compiler_command("cc"))

            fonts = output / "companion/fonts"
            for variant, expected_scale in (("1x", 1.0), ("1.5x", 1.5)):
                manifest = json.loads((fonts / variant / "fonts.json").read_text(encoding="utf-8"))
                self.assertEqual(manifest["displayScale"], expected_scale)
                self.assertEqual(len(manifest["fonts"]), 9)
                for entry in manifest["fonts"]:
                    metadata = json.loads((fonts / variant / entry["metadata"]).read_text(encoding="utf-8"))
                    png = fonts / variant / entry["atlas"]
                    self.assertTrue(png.is_file())
                    self.assertEqual(metadata["bitmapScale"], expected_scale)
                    self.assertEqual(metadata["metricUnits"]["glyphBoundsOffsetsAdvance"], "physical bitmap pixels")
                    self.assertTrue(metadata["glyphs"])
                    self.assertEqual(png.read_bytes()[:8], b"\x89PNG\r\n\x1a\n")

            expected_sizes = {"HUGE.FNT": 3985, "TITLE.FNT": 6905, "BIG.FNT": 6810, "BODYB.FNT": 1838}
            for name, expected_size in expected_sizes.items():
                path = output / "dipstick/fonts" / name
                data = path.read_bytes()
                self.assertEqual(len(data), expected_size)
                self.assertEqual(data[:4], b"DTF1")
                payload_size = struct.unpack("<I", data[12:16])[0]
                self.assertEqual(payload_size, len(data) - 20)
                self.assertEqual(struct.unpack("<I", data[16:20])[0], zlib.crc32(data[20:]) & 0xFFFFFFFF)

            theme_index = json.loads((output / "companion/theme/dipstick/index.json").read_text(encoding="utf-8"))
            self.assertEqual(len(theme_index["themes"]), 5)
            for theme in theme_index["themes"]:
                directory = output / "companion/theme/dipstick" / theme["directory"]
                self.assertTrue((directory / "theme.css").is_file())
                self.assertTrue((directory / "preview.svg").is_file())
                layout = json.loads((directory / "layout.json").read_text(encoding="utf-8"))
                self.assertEqual([profile["id"] for profile in layout["profiles"]], ["h4-4-inch", "f-v2-4-inch", "v2-2.8-inch"])
                self.assertEqual(layout["profiles"][0]["components"]["chart"]["plotX"], 12)
                screens = json.loads((directory / "screens.json").read_text(encoding="utf-8"))
                self.assertEqual(len(screens["screens"]), 15)


if __name__ == "__main__":
    unittest.main()