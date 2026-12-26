#!/usr/bin/env python3
"""Check that the checked-in starter SD bundle matches the source table."""
import pathlib
import subprocess
import tempfile
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
ASSET = ROOT / "sdcard/dipstick/data/STARTERS.DAT"

with tempfile.TemporaryDirectory() as temporary:
    temporary = pathlib.Path(temporary)
    executable = temporary / "dt_starter_pack"
    generated = temporary / "STARTERS.DAT"
    subprocess.run([
        "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
        str(ROOT / "tools/dt_starter_pack.c"), "-o", str(executable),
    ], check=True)
    subprocess.run([str(executable), str(generated)], check=True)
    data = generated.read_bytes()
    if data != ASSET.read_bytes():
        raise SystemExit("checked-in STARTERS.DAT differs from the generated starter table")
    if data[:4] != b"DTS1" or int.from_bytes(data[4:6], "little") != 1:
        raise SystemExit("invalid starter bundle header")
    count = int.from_bytes(data[6:8], "little")
    record_size = int.from_bytes(data[8:10], "little")
    expected_crc = int.from_bytes(data[12:16], "little")
    payload = data[16:]
    if count != 3 or record_size != 1236 or len(payload) != count * record_size:
        raise SystemExit("invalid starter bundle dimensions")
    if zlib.crc32(payload) != expected_crc:
        raise SystemExit("invalid starter bundle CRC")
print("starter SD bundle matches the source table")