#!/usr/bin/env python3
"""
DipStick installer for the NanoVNA-H4.

A step-by-step console wizard that:
  1. finds the newest NanoVNA-H4 DipStick release on GitHub and downloads it,
  2. checks the download against the SHA-256 published with the release,
  3. gets dfu-util (downloads the official 0.11 build on Windows, otherwise
     uses the one on your PATH),
  4. waits for the H4 in DFU mode,
  5. backs up the firmware that is on the H4 now,
  6. flashes DipStick and restarts the H4.

Python 3.8 or later, standard library only. Nothing is written to the H4
until you type "flash" at the last step.

    python tools/dipstick_installer.py                  install the newest release
    python tools/dipstick_installer.py --prerelease     also consider pre-releases
    python tools/dipstick_installer.py --file fw.bin    flash a file you already have
    python tools/dipstick_installer.py --restore b.bin  put a backup back on the H4
    python tools/dipstick_installer.py --dry-run        do everything except backup and flash

This is the H4 (4 inch, STM32F303) installer only. It does not handle the
2.8 inch NanoVNA-H or the NanoVNA-F.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import time
import urllib.error
import urllib.request
from pathlib import Path

REPO = "HamRadioDude/NanoVNA-DipStick"
RELEASES_API = "https://api.github.com/repos/%s/releases?per_page=100" % REPO
ASSET_PATTERN = re.compile(r"^NanoVNA-H4_DT-(\d+)\.(\d+)\.bin$")

DFU_UTIL_URL = "https://dfu-util.sourceforge.net/releases/dfu-util-0.11-binaries.tar.xz"
DFU_UTIL_SHA256 = "6450de30a7dcd8d8c1273f43f0b153f054fd24d85f7f38296b1ad8edbd2ddb25"

USB_ID = "0483:df11"          # ST's DFU bootloader
FLASH_BASE = 0x08000000
USER_AGENT = "dipstick-installer"

WORK_DIR = Path.home() / "DipStick-Installer"
TOOLS_DIR = WORK_DIR / "tools"
FIRMWARE_DIR = WORK_DIR / "firmware"
BACKUP_DIR = WORK_DIR / "backups"


class Stop(Exception):
    """A problem the user needs to read. Ends the wizard without a traceback."""


# ---------------------------------------------------------------- console ---

def heading(text):
    print()
    print(text)
    print("-" * len(text))


def ask(prompt):
    try:
        return input(prompt).strip()
    except EOFError:
        raise Stop("No answer given.")


def yes(prompt):
    return ask(prompt + " [y/N] ").lower() in ("y", "yes")


# -------------------------------------------------------------- downloads ---

def http_get(url, accept=None):
    headers = {"User-Agent": USER_AGENT}
    if accept:
        headers["Accept"] = accept
    request = urllib.request.Request(url, headers=headers)
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            return response.read()
    except urllib.error.URLError as error:
        raise Stop("Could not download %s\n  %s" % (url, error))


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(65536), b""):
            digest.update(block)
    return digest.hexdigest()


# ---------------------------------------------------------------- release ---

def find_release(allow_prerelease):
    """Newest release that carries an H4 firmware file, by DT version number."""
    releases = json.loads(http_get(RELEASES_API, "application/vnd.github+json"))
    best = None
    for release in releases:
        if release.get("draft"):
            continue
        if release.get("prerelease") and not allow_prerelease:
            continue
        for asset in release.get("assets", []):
            match = ASSET_PATTERN.match(asset.get("name", ""))
            if not match:
                continue
            version = (int(match.group(1)), int(match.group(2)))
            if best is None or version > best["version"]:
                best = {"version": version, "release": release, "asset": asset}
    if best is None:
        raise Stop("No NanoVNA-H4 DipStick release was found on GitHub.")
    return best


def download_firmware(found):
    release, asset = found["release"], found["asset"]
    print("Release  : %s%s" % (release.get("name") or release.get("tag_name"),
                               "  (PRE-RELEASE)" if release.get("prerelease") else ""))
    print("Published: %s" % (release.get("published_at") or "unknown"))
    print("File     : %s (%d bytes)" % (asset["name"], asset["size"]))
    print("Notes    : %s" % release.get("html_url"))
    if release.get("prerelease"):
        print("This is a pre-release. Read its notes: some are not tested on real hardware.")

    FIRMWARE_DIR.mkdir(parents=True, exist_ok=True)
    path = FIRMWARE_DIR / asset["name"]
    path.write_bytes(http_get(asset["browser_download_url"]))
    actual = sha256_of(path)
    print("SHA-256  : %s" % actual)

    # Two places a checksum can come from: GitHub's own digest for the file,
    # and the SHA-256 the author writes in the release notes.
    expected = set(re.findall(r"\b[0-9a-f]{64}\b", (release.get("body") or "").lower()))
    digest = asset.get("digest") or ""
    if digest.startswith("sha256:"):
        expected.add(digest[7:].lower())

    if actual in expected:
        print("Checksum matches the one published with the release.")
    elif expected:
        path.unlink()
        raise Stop("The download does not match the published SHA-256. It was deleted.\n"
                   "Try again; if it keeps happening, tell the DipStick author.")
    else:
        print("No SHA-256 was published with this release, so it could not be checked.")
        if not yes("Continue anyway?"):
            raise Stop("Stopped.")
    return path


def check_firmware_image(path):
    """Cheap sanity check: does this look like an STM32 image built for 0x08000000?"""
    data = path.read_bytes()
    if len(data) < 8:
        raise Stop("%s is too small to be firmware." % path)
    stack, reset = struct.unpack("<II", data[:8])
    if not (0x20000000 <= stack <= 0x20010000) or not (FLASH_BASE <= reset < FLASH_BASE + len(data)):
        raise Stop("%s does not look like STM32 firmware for address 0x08000000." % path)
    return len(data)


# --------------------------------------------------------------- dfu-util ---

def get_dfu_util():
    on_path = shutil.which("dfu-util")
    if on_path:
        print("Using dfu-util at %s" % on_path)
        return on_path

    if sys.platform != "win32":
        raise Stop("dfu-util is not installed. Install it, then run this again:\n"
                   "  macOS  : brew install dfu-util\n"
                   "  Debian : sudo apt install dfu-util\n"
                   "  Fedora : sudo dnf install dfu-util")

    folder = "win64" if struct.calcsize("P") == 8 else "win32"
    target = TOOLS_DIR / "dfu-util-0.11" / folder
    exe = target / "dfu-util.exe"
    if exe.exists():
        print("Using dfu-util at %s" % exe)
        return str(exe)

    print("Downloading dfu-util 0.11 from dfu-util.sourceforge.net ...")
    TOOLS_DIR.mkdir(parents=True, exist_ok=True)
    archive = TOOLS_DIR / "dfu-util-0.11-binaries.tar.xz"
    archive.write_bytes(http_get(DFU_UTIL_URL))
    if sha256_of(archive) != DFU_UTIL_SHA256:
        archive.unlink()
        raise Stop("The dfu-util download does not match its known SHA-256. It was deleted.")

    # Take only the files in the one folder we need, by plain file name.
    target.mkdir(parents=True, exist_ok=True)
    wanted = "dfu-util-0.11-binaries/%s/" % folder
    with tarfile.open(archive, "r:xz") as tar:
        for member in tar:
            if member.isfile() and member.name.startswith(wanted):
                source = tar.extractfile(member)
                (target / os.path.basename(member.name)).write_bytes(source.read())
    if not exe.exists():
        raise Stop("dfu-util.exe was not in the downloaded archive.")
    print("dfu-util unpacked to %s" % target)
    return str(exe)


def run_dfu(dfu_util, arguments, show=True):
    """Run dfu-util, pass its progress through, and return (exit code, output)."""
    process = subprocess.Popen([dfu_util] + arguments, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
    chunks = []
    while True:
        chunk = process.stdout.read1(4096)
        if not chunk:
            break
        chunks.append(chunk)
        if show:
            sys.stdout.write(chunk.decode("utf-8", "replace"))
            sys.stdout.flush()
    return process.wait(), b"".join(chunks).decode("utf-8", "replace")


DEVICE_LINE = re.compile(
    r'Found DFU: \[0483:df11\].*?alt=(\d+), name="@Internal Flash\s*/0x08000000/([^"]+)", serial="([^"]*)"')


def parse_devices(listing):
    """Return [{alt, serial, flash_bytes}] for each ST bootloader in `dfu-util -l` output."""
    devices = []
    for alt, layout, serial in DEVICE_LINE.findall(listing):
        total = 0
        for count, size, unit in re.findall(r"(\d+)\*(\d+)([ KM])", layout):
            total += int(count) * int(size) * {" ": 1, "K": 1024, "M": 1024 * 1024}[unit]
        devices.append({"alt": alt, "serial": serial, "flash_bytes": total})
    return devices


def wait_for_h4(dfu_util):
    heading("Put the H4 in DFU mode")
    print("Connect the H4 with a good USB data cable, then use one of these:")
    print("  - Already on DipStick: Settings > Firmware update (press twice)")
    print("  - Stock firmware     : CONFIG > EXPERT SETTINGS > DFU > RESET AND ENTER DFU")
    print("  - Any firmware       : hold the jog button in while switching on")
    print("The screen stays dark in DFU mode. That is normal.")
    print()
    print("Waiting for the H4 (Ctrl+C to give up) ...")

    hinted = False
    while True:
        _, listing = run_dfu(dfu_util, ["-l"], show=False)
        devices = parse_devices(listing)
        if len(devices) > 1:
            raise Stop("More than one device in DFU mode is connected. Unplug all but the H4.")
        if devices:
            return devices[0]
        if not hinted and "Cannot open DFU device %s" % USB_ID in listing:
            hinted = True
            print()
            print("The H4 is connected but dfu-util cannot open it.")
            if sys.platform == "win32":
                print("  - Close STM32CubeProgrammer if it is open.")
                print("  - If that is not it, Windows needs the WinUSB driver for")
                print('    "STM32 BOOTLOADER". Install it with Zadig (zadig.akeo.ie),')
                print("    then leave this running; it will carry on by itself.")
            else:
                print("  - On Linux, run this with sudo or add a udev rule for %s." % USB_ID)
            print()
        time.sleep(2)


# ------------------------------------------------------- backup and flash ---

def backup(dfu_util, device):
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    name = "h4-backup-%s-%s.bin" % (device["serial"] or "unknown", time.strftime("%Y%m%d-%H%M%S"))
    path = BACKUP_DIR / name
    code, _ = run_dfu(dfu_util, [
        "-d", USB_ID, "-a", device["alt"],
        "-s", "0x%08X:%d" % (FLASH_BASE, device["flash_bytes"]),
        "-U", str(path)])
    print()
    data = path.read_bytes() if path.exists() else b""
    if code != 0 or len(data) != device["flash_bytes"] or data.count(0xFF) == len(data):
        raise Stop("The backup did not complete, so nothing was flashed. The H4 is unchanged.")
    print("Backup saved: %s" % path)
    return path


def flash(dfu_util, device, image):
    code, output = run_dfu(dfu_util, [
        "-d", USB_ID, "-a", device["alt"],
        "-s", "0x%08X:leave" % FLASH_BASE,
        "-D", str(image)])
    print()
    # Some bootloaders drop off USB so fast on "leave" that dfu-util reports an
    # error after a complete write. The download line is the one that counts.
    if "File downloaded successfully" not in output:
        raise Stop("The flash did not complete (dfu-util exit code %d).\n"
                   "The H4 can always get back to DFU mode: hold the jog button in while\n"
                   "switching on, then run this again, or use --restore with your backup." % code)


def write_to_h4(dfu_util, image, image_size, what, make_backup, dry_run):
    device = wait_for_h4(dfu_util)
    print("Found it. Serial %s, bootloader reports %d KB of flash."
          % (device["serial"] or "unknown", device["flash_bytes"] // 1024))

    if image_size > device["flash_bytes"]:
        raise Stop("This file (%d bytes) does not fit that device. If it is a 2.8 inch\n"
                   "NanoVNA-H and not an H4, it needs DipStick Lite, not this installer."
                   % image_size)
    if not yes("Is the connected device a NanoVNA-H4 (the 4 inch model)?"):
        raise Stop("Stopped. This installer is for the NanoVNA-H4 only.")

    if dry_run:
        print("Dry run: stopping here. Nothing was read from or written to the H4.")
        return

    saved = None
    if make_backup:
        heading("Back up the firmware on the H4 now")
        saved = backup(dfu_util, device)

    heading("Flash")
    print("About to write : %s" % what)
    print("File           : %s" % image)
    if saved:
        print("Backup         : %s" % saved)
    if make_backup:
        print("Calibrations are kept.")
    else:
        print("This puts back everything in the backup, calibrations included.")
    print("Do not unplug the H4 while it is writing.")
    if ask('Type "flash" to write it to the H4, anything else to stop: ').lower() != "flash":
        raise Stop("Stopped. Nothing was written to the H4.")
    flash(dfu_util, device, image)

    heading("Done")
    print("%s is on the H4." % what)
    print("  1. Switch the H4 off and on.")
    if make_backup:
        print("  2. In DipStick, check Settings > Generator chip matches your unit.")
    if saved:
        print("To go back to what you had before:")
        print('  python %s --restore "%s"' % (os.path.basename(sys.argv[0]), saved))


# ------------------------------------------------------------------- main ---

def main():
    parser = argparse.ArgumentParser(description="Install DipStick on a NanoVNA-H4.")
    parser.add_argument("--prerelease", action="store_true",
                        help="also consider pre-release builds")
    parser.add_argument("--file", type=Path, metavar="BIN",
                        help="flash this firmware file instead of downloading one")
    parser.add_argument("--restore", type=Path, metavar="BIN",
                        help="write a backup made by this installer back to the H4")
    parser.add_argument("--dry-run", action="store_true",
                        help="download and detect the H4, but do not back up or flash")
    options = parser.parse_args()
    if options.file and options.restore:
        parser.error("use --file or --restore, not both")

    print("DipStick installer for the NanoVNA-H4")
    print("Files are kept in %s" % WORK_DIR)
    print("Flashing is at your own risk. Nothing is written until you type \"flash\".")

    if options.restore:
        heading("Restore a backup")
        image, what, make_backup = options.restore, "the backup %s" % options.restore.name, False
        if not image.is_file():
            raise Stop("%s was not found." % image)
    elif options.file:
        heading("Firmware file")
        image, what, make_backup = options.file, options.file.name, True
        if not image.is_file():
            raise Stop("%s was not found." % image)
        print("SHA-256  : %s" % sha256_of(image))
        print("This file was not checked against a published checksum.")
    else:
        heading("Find the newest DipStick for the H4")
        found = find_release(options.prerelease)
        image = download_firmware(found)
        what, make_backup = "DipStick (%s)" % image.name, True

    image_size = check_firmware_image(image)

    heading("dfu-util")
    dfu_util = get_dfu_util()

    write_to_h4(dfu_util, image, image_size, what, make_backup, options.dry_run)


if __name__ == "__main__":
    try:
        main()
    except Stop as problem:
        print()
        print(problem)
        sys.exit(1)
    except KeyboardInterrupt:
        print()
        print("Stopped.")
        sys.exit(1)
