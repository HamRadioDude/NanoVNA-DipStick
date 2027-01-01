#!/usr/bin/env python3
"""Run the H4 UI simulator with and without SD fonts, then compare every frame."""

import argparse
import csv
import datetime
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib


ROOT = Path(__file__).resolve().parents[2]
SIM_DIR = ROOT / "tools" / "sim"
FONT_NAMES = ("HUGE.FNT", "TITLE.FNT", "BIG.FNT", "BODYB.FNT")
SIM_SOURCES = (
    SIM_DIR / "dt_sim.c",
    ROOT / "vna_modules" / "dt_screens.c",
    ROOT / "vna_modules" / "dt_gfx.c",
    ROOT / "vna_modules" / "dt_fonts.c",
    ROOT / "vna_modules" / "dt_font_cache.c",
    SIM_DIR / "dt_font_asset_missing.c",
)


def ppm_token(data, pos):
    while pos < len(data):
        if data[pos] in b" \t\r\n\v\f":
            pos += 1
        elif data[pos] == ord("#"):
            end = data.find(b"\n", pos)
            pos = len(data) if end < 0 else end + 1
        else:
            break
    start = pos
    while pos < len(data) and data[pos] not in b" \t\r\n\v\f#":
        pos += 1
    if start == pos:
        raise ValueError("unexpected end of PPM header")
    return data[start:pos], pos


def read_ppm(path):
    data = path.read_bytes()
    magic, pos = ppm_token(data, 0)
    width, pos = ppm_token(data, pos)
    height, pos = ppm_token(data, pos)
    max_value, pos = ppm_token(data, pos)
    if magic != b"P6" or max_value != b"255":
        raise ValueError(f"unsupported PPM format: {path}")
    if data[pos:pos + 2] == b"\r\n":
        pos += 2
    elif pos < len(data) and data[pos] in b" \t\r\n\v\f":
        pos += 1
    else:
        raise ValueError(f"missing PPM header delimiter: {path}")
    width, height = int(width), int(height)
    pixels = data[pos:]
    if len(pixels) != width * height * 3:
        raise ValueError(f"unexpected pixel data size: {path}")
    return width, height, pixels


def png_chunk(chunk_type, data):
    body = chunk_type + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xffffffff)


def write_png(path, width, height, pixels):
    row_size = width * 3
    scanlines = b"".join(b"\0" + pixels[y * row_size:(y + 1) * row_size]
                         for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header) +
                     png_chunk(b"IDAT", zlib.compress(scanlines, 9)) +
                     png_chunk(b"IEND", b""))


def compare_images(with_path, without_path, comparison_dir, with_png, without_png):
    width, height, with_pixels = read_ppm(with_path)
    other_width, other_height, without_pixels = read_ppm(without_path)
    if (width, height) != (other_width, other_height):
        raise ValueError(f"image dimensions differ: {with_path.name}")

    absolute_error = 0
    exact_pixels = 0
    diff = bytearray(len(with_pixels))
    side_by_side = bytearray()
    row_size = width * 3
    for y in range(height):
        start = y * row_size
        end = start + row_size
        left = with_pixels[start:end]
        right = without_pixels[start:end]
        side_by_side.extend(left)
        side_by_side.extend(right)
        for i in range(start, end):
            delta = abs(with_pixels[i] - without_pixels[i])
            absolute_error += delta
            diff[i] = min(delta * 4, 255)
        for i in range(0, row_size, 3):
            if left[i:i + 3] == right[i:i + 3]:
                exact_pixels += 1

    channels = len(with_pixels)
    pixels = width * height
    similarity = 100.0 * (1.0 - absolute_error / (255.0 * channels))
    exact_similarity = 100.0 * exact_pixels / pixels
    stem = with_path.stem
    write_png(with_png, width, height, with_pixels)
    write_png(without_png, width, height, without_pixels)
    write_png(comparison_dir / f"{stem}_side_by_side.png", width * 2, height, side_by_side)
    write_png(comparison_dir / f"{stem}_diff_x4.png", width, height, diff)
    return {
        "frame": stem,
        "width": width,
        "height": height,
        "similarity": similarity,
        "exact_similarity": exact_similarity,
        "absolute_error": absolute_error,
        "channels": channels,
        "exact_pixels": exact_pixels,
        "pixels": pixels,
    }


def compile_simulator(output_dir, name, with_assets):
    binary = output_dir / name
    command = [
        "gcc", "-O1", "-g", "-w", "-fsanitize=address,undefined",
        "-fno-sanitize=object-size", "-fno-sanitize-recover=undefined",
        "-DSD_ASSETS", "-DDTAPI",
    ]
    if with_assets:
        command.append("-DDT_SIM_SD_FONT_FILES")
    command.extend(("-I", str(ROOT), "-I", str(ROOT / "vna_modules"), "-o", str(binary)))
    command.extend(str(source) for source in SIM_SOURCES)
    command.append("-lm")
    subprocess.run(command, cwd=ROOT, check=True)
    return binary


def run_simulator(binary, run_dir, font_dir=None):
    image_dir = run_dir / "out"
    image_dir.mkdir(parents=True)
    env = os.environ.copy()
    env["ASAN_OPTIONS"] = "detect_leaks=0"
    if font_dir is not None:
        env["DT_SIM_SD_FONT_DIR"] = str(font_dir)
    with (run_dir / "run.log").open("w", encoding="utf-8") as log:
        subprocess.run([str(binary)], cwd=run_dir, env=env, stdout=log,
                       stderr=subprocess.STDOUT, check=True)
    output = (run_dir / "run.log").read_text(encoding="utf-8", errors="replace")
    if not re.search(r"ALL PASSED: 0 failure\(s\)\s*$", output):
        raise RuntimeError(f"simulator did not report a clean run; see {run_dir / 'run.log'}")
    return sorted(image_dir.glob("*.ppm"))


def unique_output_dir(requested):
    if requested:
        path = requested.resolve()
        if path.exists():
            raise FileExistsError(f"output directory already exists: {path}")
        path.mkdir(parents=True)
        return path
    base = SIM_DIR / "out" / ("sd-font-comparison-" + datetime.datetime.now().strftime("%Y%m%d-%H%M%S"))
    path = base
    suffix = 1
    while path.exists():
        path = base.with_name(f"{base.name}-{suffix}")
        suffix += 1
    path.mkdir(parents=True)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font-dir", type=Path, default=ROOT / "sdcard" / "dipstick" / "fonts",
                        help="directory containing the four H4 .FNT assets")
    parser.add_argument("--output-dir", type=Path,
                        help="new output directory (must not already exist)")
    args = parser.parse_args()

    font_dir = args.font_dir.resolve()
    missing = [name for name in FONT_NAMES if not (font_dir / name).is_file()]
    if missing:
        parser.error(f"missing SD font assets in {font_dir}: {', '.join(missing)}")

    output_dir = unique_output_dir(args.output_dir)
    try:
        assets_binary = compile_simulator(output_dir, "dt_sim_with_assets", True)
        fallback_binary = compile_simulator(output_dir, "dt_sim_without_assets", False)
        with_assets = run_simulator(assets_binary, output_dir / "with_assets", font_dir)
        without_assets = run_simulator(fallback_binary, output_dir / "without_assets")

        with_by_name = {path.name: path for path in with_assets}
        without_by_name = {path.name: path for path in without_assets}
        if not with_by_name or with_by_name.keys() != without_by_name.keys():
            only_assets = sorted(with_by_name.keys() - without_by_name.keys())
            only_fallback = sorted(without_by_name.keys() - with_by_name.keys())
            raise RuntimeError(f"simulator frame sets differ; only with assets: {only_assets}; "
                               f"only without assets: {only_fallback}")

        comparison_dir = output_dir / "comparisons"
        comparison_dir.mkdir()
        results = []
        for name in sorted(with_by_name):
            stem = Path(name).stem
            results.append(compare_images(
                with_by_name[name], without_by_name[name], comparison_dir,
                output_dir / "with_assets" / "out" / f"{stem}.png",
                output_dir / "without_assets" / "out" / f"{stem}.png"))
        for image in with_assets + without_assets:
            image.unlink()
        total_error = sum(item["absolute_error"] for item in results)
        total_channels = sum(item["channels"] for item in results)
        total_exact = sum(item["exact_pixels"] for item in results)
        total_pixels = sum(item["pixels"] for item in results)
        overall_similarity = 100.0 * (1.0 - total_error / (255.0 * total_channels))
        overall_exact = 100.0 * total_exact / total_pixels

        report_path = output_dir / "report.csv"
        with report_path.open("w", newline="", encoding="utf-8") as report:
            writer = csv.writer(report)
            writer.writerow(("frame", "width", "height", "RGB_similarity_percent",
                             "exact_pixel_similarity_percent"))
            for item in results:
                writer.writerow((item["frame"], item["width"], item["height"],
                                 f"{item['similarity']:.4f}", f"{item['exact_similarity']:.4f}"))

        print(f"Compared {len(results)} matching H4+DTAPI frames.")
        print("Similarity = 100% - mean absolute RGB channel error / 255; exact-pixel "
              "similarity counts RGB pixels that are identical.")
        print(f"Overall RGB similarity: {overall_similarity:.2f}%")
        print(f"Overall exact-pixel similarity: {overall_exact:.2f}%")
        for frame_name in ("01_menu_first_run", "02_check_starter", "32_settings"):
            frame = next((item for item in results if item["frame"] == frame_name), None)
            if frame:
                print(f"{frame_name}: RGB {frame['similarity']:.2f}%, "
                      f"exact pixels {frame['exact_similarity']:.2f}%")
        print(f"Per-frame metrics: {report_path}")
        print(f"With SD assets (PNG): {output_dir / 'with_assets' / 'out'}")
        print(f"Fallback (PNG): {output_dir / 'without_assets' / 'out'}")
        print(f"Side-by-side and amplified diff PNGs: {comparison_dir}")
        return 0
    except Exception:
        print(f"Comparison failed; partial outputs are in {output_dir}", file=sys.stderr)
        raise


if __name__ == "__main__":
    sys.exit(main())