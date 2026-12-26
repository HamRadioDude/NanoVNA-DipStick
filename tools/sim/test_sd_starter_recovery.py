#!/usr/bin/env python3
"""Exercise H4 startup recovery of the SD starter bundle in the UI simulator."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SIM = ROOT / "tools/sim"
SOURCES = (
    SIM / "dt_sim.c",
    ROOT / "vna_modules/dt_screens.c",
    ROOT / "vna_modules/dt_gfx.c",
    ROOT / "vna_modules/dt_fonts.c",
    ROOT / "vna_modules/dt_font_cache.c",
    SIM / "dt_font_asset_missing.c",
)
ASSET = ROOT / "sdcard/dipstick/data/STARTERS.DAT"

with tempfile.TemporaryDirectory() as temporary:
    temporary = Path(temporary)
    binary = temporary / "dt_sim_starter_recovery"
    (temporary / "out").mkdir()
    subprocess.run([
        "gcc", "-O1", "-g", "-w", "-fsanitize=address,undefined",
        "-fno-sanitize=object-size", "-fno-sanitize-recover=undefined",
        "-DSD_ASSETS", "-D__USE_SD_CARD__", "-DDTAPI", "-DDT_H4_PCLINK",
        "-DDT_STARTERS=0", "-DDT_SIM_SD_STARTERS",
        "-I", str(ROOT), "-I", str(ROOT / "vna_modules"), "-o", str(binary),
        *(str(source) for source in SOURCES), "-lm",
    ], cwd=ROOT, check=True)
    environment = os.environ.copy()
    environment["ASAN_OPTIONS"] = "detect_leaks=0"
    corrupted = temporary / "corrupt_STARTERS.DAT"
    data = bytearray(ASSET.read_bytes())
    data[-1] ^= 0x80
    corrupted.write_bytes(data)
    for asset, invalid in ((ASSET, False), (corrupted, True), (temporary / "missing.DAT", True)):
        environment["DT_SIM_STARTER_FILE"] = str(asset)
        if invalid:
            environment["DT_SIM_EXPECT_BAD_STARTERS"] = "1"
        else:
            environment.pop("DT_SIM_EXPECT_BAD_STARTERS", None)
        result = subprocess.run([str(binary)], cwd=temporary, env=environment,
                                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                errors="replace", check=False)
        if result.returncode or "ALL PASSED: 0 failure(s)" not in result.stdout:
            raise SystemExit(result.stdout)
print("H4 startup restores SD starters with DT_STARTERS=0")