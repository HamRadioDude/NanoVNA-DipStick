#!/usr/bin/env python3
"""
DipStick installer for the NanoVNA-H4.

A step-by-step console wizard that:
  1. finds the newest NanoVNA-H4 DipStick release on GitHub and downloads it,
  2. checks the download against the SHA-256 published with the release,
  3. gets dfu-util (downloads the official 0.11 build on Windows, otherwise
     uses the one on your PATH),
  4. waits for the H4 in update (DFU) mode,
  5. backs up what is on the H4 now,
  6. flashes DipStick and restarts the H4.

Python 3.8 or later, standard library only. Nothing is written to the H4
until you type "flash" at the last step.

    python tools/dipstick_installer.py                  install the newest release
    python tools/dipstick_installer.py --prerelease     also consider test builds
    python tools/dipstick_installer.py --file fw.bin    flash a file you already have
    python tools/dipstick_installer.py --restore b.bin  put a backup back on the H4
    python tools/dipstick_installer.py --dry-run        stop before the backup

This is the H4 (4 inch, STM32F303) installer only. It does not handle the
2.8 inch NanoVNA-H or the NanoVNA-F.
"""

import argparse
import hashlib
import json
import os
import queue
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path

REPO = "HamRadioDude/NanoVNA-DipStick"
RELEASES_API = "https://api.github.com/repos/%s/releases?per_page=100" % REPO
USER_AGENT = "dipstick-installer"

# Every H4 firmware file in Releases starts with this, whatever follows it.
H4_FILE_PREFIX = "NanoVNA-H4_"
# NanoVNA-D prints the board name in its "info" command, so every H4 build
# (stock and DipStick) holds this text. The 2.8 inch H holds "Board: NanoVNA-H"
# with nothing after it, and the NanoVNA-F ports don't have the line at all.
H4_BOARD_TEXT = b"Board: NanoVNA-H 4"

# The official dfu-util 0.11 Windows build. The SHA-256 was computed from the
# archive at this address after its MD5 matched the .md5 file published beside
# it. The same value is given in tools/windows-kit-h4/README.txt.
DFU_UTIL_URL = "https://dfu-util.sourceforge.net/releases/dfu-util-0.11-binaries.tar.xz"
DFU_UTIL_SHA256 = "6450de30a7dcd8d8c1273f43f0b153f054fd24d85f7f38296b1ad8edbd2ddb25"

USB_ID = "0483:df11"                # ST's update-mode bootloader
FLASH_BASE = 0x08000000
H4_FLASH_BYTES = 256 * 1024         # what the H4's bootloader reports
H_FLASH_BYTES = 128 * 1024          # what the 2.8 inch H's bootloader reports
FLASHED = "File downloaded successfully"
SECONDS_TO_EXIT = 10                # how long dfu-util gets to exit once FLASHED is shown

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
    return hashlib.sha256(path.read_bytes()).hexdigest()


# ---------------------------------------------------------------- release ---

def h4_assets(release):
    return [asset for asset in release.get("assets", [])
            if asset.get("name", "").startswith(H4_FILE_PREFIX)
            and asset["name"].endswith(".bin")]


def find_release(allow_prerelease):
    """The most recently published release that carries an H4 firmware file."""
    releases = json.loads(http_get(RELEASES_API, "application/vnd.github+json"))
    candidates = [release for release in releases
                  if not release.get("draft")
                  and (allow_prerelease or not release.get("prerelease"))
                  and h4_assets(release)]
    if not candidates:
        raise Stop("No NanoVNA-H4 DipStick release was found on GitHub.")
    release = max(candidates, key=lambda r: r.get("published_at") or "")
    assets = h4_assets(release)
    if len(assets) > 1:
        raise Stop("%s has more than one H4 file:\n  %s\n"
                   "Download the one you want and use --file."
                   % (release.get("name"), "\n  ".join(a["name"] for a in assets)))
    return release, assets[0]


def download_firmware(release, asset):
    print("Release  : %s%s" % (release.get("name") or release.get("tag_name"),
                               "  (PRE-RELEASE)" if release.get("prerelease") else ""))
    print("Published: %s" % (release.get("published_at") or "unknown"))
    print("File     : %s (%d bytes)" % (asset["name"], asset["size"]))
    print("Notes    : %s" % release.get("html_url"))
    if release.get("prerelease"):
        print("This is a test build. Its notes say how far it has been tested.")

    FIRMWARE_DIR.mkdir(parents=True, exist_ok=True)
    path = FIRMWARE_DIR / asset["name"]
    path.write_bytes(http_get(asset["browser_download_url"]))
    actual = sha256_of(path)
    print("SHA-256  : %s" % actual)

    # Two places a checksum can come from: GitHub's own digest for the file,
    # and the SHA-256 the author writes in the release notes.
    published = set(re.findall(r"\b[0-9a-f]{64}\b", (release.get("body") or "").lower()))
    digest = asset.get("digest") or ""
    if digest.startswith("sha256:"):
        published.add(digest[7:].lower())

    if actual in published:
        print("Checksum matches the one published with the release.")
    elif published:
        path.unlink()
        raise Stop("The download does not match the published SHA-256. It was deleted.\n"
                   "Try again. If it keeps happening, open an issue.")
    else:
        print("No SHA-256 was published with this release, so it could not be checked.")
        if not yes("Continue anyway?"):
            raise Stop("Stopped.")
    return path


def read_image(path):
    """Read a firmware file and check it is an STM32 image built for 0x08000000."""
    if not path.is_file():
        raise Stop("%s was not found." % path)
    data = path.read_bytes()
    stack, reset = struct.unpack("<II", data[:8].ljust(8, b"\0"))
    if not (0x20000000 <= stack <= 0x20010000 and FLASH_BASE <= reset < FLASH_BASE + len(data)):
        raise Stop("%s does not look like STM32 firmware for address 0x08000000." % path.name)
    return data


def require_h4_firmware(path, data):
    """Refuse firmware for another model, by its file name and by what is inside it."""
    name = path.name
    if name.lower().startswith("nanovna-") and not name.startswith(H4_FILE_PREFIX):
        raise Stop("%s is named for another model. H4 files start with %s\n"
                   "Nothing was changed." % (name, H4_FILE_PREFIX))
    if H4_BOARD_TEXT not in data:
        raise Stop("%s is not NanoVNA-H4 firmware: it does not hold the H4's board name.\n"
                   "Nothing was changed." % name)


# --------------------------------------------------------------- dfu-util ---

def get_dfu_util():
    on_path = shutil.which("dfu-util")
    if on_path:
        print("Using dfu-util at %s" % on_path)
        return on_path

    if sys.platform != "win32":
        raise Stop("dfu-util is not installed. Install it, then run this again:\n"
                   "  Mac    : brew install dfu-util\n"
                   "  Debian : sudo apt install dfu-util\n"
                   "  Fedora : sudo dnf install dfu-util\n"
                   "  Arch   : sudo pacman -S dfu-util")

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
                (target / os.path.basename(member.name)).write_bytes(tar.extractfile(member).read())
    if not exe.exists():
        raise Stop("dfu-util.exe was not in the downloaded archive.")
    print("dfu-util unpacked to %s" % target)
    return str(exe)


def run_dfu(dfu_util, arguments, show=True, finished_text=None):
    """Run dfu-util and return everything it printed.

    With finished_text, dfu-util gets SECONDS_TO_EXIT to exit once that text has
    appeared, and is then stopped. dfu-util 0.11 on a Mac can stay at
    "Transitioning to dfuMANIFEST state" after a complete flash (see the README).
    """
    process = subprocess.Popen([dfu_util] + arguments, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
    chunks = queue.Queue()

    def pump():
        for chunk in iter(lambda: process.stdout.read1(4096), b""):
            chunks.put(chunk)
        chunks.put(None)

    threading.Thread(target=pump, daemon=True).start()
    output, give_up_at = "", None
    while True:
        try:
            chunk = chunks.get(timeout=0.5)
        except queue.Empty:
            if give_up_at and time.monotonic() > give_up_at:
                process.kill()
                print("\ndfu-util did not exit after the flash finished, so it was stopped.")
                break
            continue
        if chunk is None:
            break
        text = chunk.decode("utf-8", "replace")
        output += text
        if show:
            sys.stdout.write(text)
            sys.stdout.flush()
        if finished_text and give_up_at is None and finished_text in output:
            give_up_at = time.monotonic() + SECONDS_TO_EXIT
    process.wait()
    return output


INTERNAL_FLASH = re.compile(
    r'Found DFU: \[0483:df11\].*?alt=(\d+), name="@Internal Flash\s*/0x08000000/([^"]+)"')


def parse_devices(listing):
    """One {alt, flash_bytes} for each ST bootloader in `dfu-util -l` output.

    The serial number in the listing is left alone on purpose: it must not end
    up in console output or file names that people paste into issues.
    """
    units = {" ": 1, "K": 1024, "M": 1024 * 1024}
    return [{"alt": alt,
             "flash_bytes": sum(int(count) * int(size) * units[unit]
                                for count, size, unit in re.findall(r"(\d+)\*(\d+)([ KM])", layout))}
            for alt, layout in INTERNAL_FLASH.findall(listing)]


def wait_for_h4(dfu_util):
    heading("Put the H4 in update (DFU) mode")
    print("Connect the H4 with a good USB data cable, then use one of these:")
    print("  - Already on DipStick: Settings > Firmware update (press twice)")
    print("  - Stock firmware     : CONFIG > EXPERT SETTINGS > DFU > RESET AND ENTER DFU")
    print("  - Any firmware       : hold the jog button in while switching on")
    print("The screen stays dark in update mode. That is normal.")
    print()
    print("Waiting for the H4 (Ctrl+C to give up) ...")

    hinted = False
    while True:
        listing = run_dfu(dfu_util, ["-l"], show=False)
        devices = parse_devices(listing)
        if len(devices) > 1:
            raise Stop("More than one device in update mode is connected. Unplug all but the H4.")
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
                print("    then leave this running. It will carry on by itself.")
            else:
                print("  - On Linux, run this with sudo or add a udev rule for %s." % USB_ID)
            print()
        time.sleep(2)


def require_h4(device):
    """The H4 and the 2.8 inch H look the same in update mode, except for flash size."""
    size = device["flash_bytes"]
    if size == H_FLASH_BYTES:
        raise Stop("This looks like a 2.8 inch NanoVNA-H, not a 4 inch NanoVNA-H4.\n"
                   "Nothing was changed. The 2.8 inch H takes DipStick Lite.")
    if size == H4_FLASH_BYTES:
        print("Found it.")
    else:
        print("Found a device, but it reports %d KB of flash. An H4 reports %d KB."
              % (size // 1024, H4_FLASH_BYTES // 1024))
    if not yes("Is the connected device a NanoVNA-H4 (the 4 inch model)?"):
        raise Stop("Stopped. This installer is for the NanoVNA-H4 only.")


# ------------------------------------------------------- backup and flash ---

def backup(dfu_util, device):
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    path = BACKUP_DIR / ("h4-backup-%s.bin" % time.strftime("%Y%m%d-%H%M%S"))
    run_dfu(dfu_util, ["-d", USB_ID, "-a", device["alt"],
                       "-s", "0x%08X:%d" % (FLASH_BASE, device["flash_bytes"]),
                       "-U", str(path)])
    print()
    data = path.read_bytes() if path.exists() else b""
    if len(data) != device["flash_bytes"] or data.count(0xFF) == len(data):
        raise Stop("The backup did not complete, so nothing was flashed. The H4 is unchanged.")
    print("Backup saved: %s" % path)
    return path


def flash(dfu_util, device, image):
    output = run_dfu(dfu_util, ["-d", USB_ID, "-a", device["alt"],
                                "-s", "0x%08X:leave" % FLASH_BASE,
                                "-D", str(image)], finished_text=FLASHED)
    print()
    # dfu-util's exit code is not the test: the H4 can leave USB so fast after
    # a complete write that dfu-util reports an error. This line is the test.
    if FLASHED not in output:
        raise Stop("The flash did not complete.\n"
                   "Update mode is built into the chip, so the H4 can be flashed again:\n"
                   "hold the jog button in while switching on, then run this again,\n"
                   "or use --restore with your backup.")


def write_to_h4(dfu_util, image, data, restoring, dry_run):
    device = wait_for_h4(dfu_util)
    require_h4(device)
    if restoring and len(data) != device["flash_bytes"]:
        raise Stop("%s is not a full backup of this device (%d bytes, expected %d)."
                   % (image.name, len(data), device["flash_bytes"]))
    if len(data) > device["flash_bytes"]:
        raise Stop("%s (%d bytes) does not fit this device." % (image.name, len(data)))

    if dry_run:
        print("Dry run: stopping here. Nothing was read from or written to the H4.")
        return

    saved = None
    if not restoring:
        heading("Back up what is on the H4 now")
        saved = backup(dfu_util, device)
        print("Keep this file. It is how you go back, and it holds your calibrations.")

    heading("Flash")
    print("About to write: %s" % image)
    if restoring:
        print("This puts back everything in the backup, calibrations included.")
    print("Do not unplug the H4 while it is writing.")
    if ask('Type "flash" to write it to the H4, anything else to stop: ').lower() != "flash":
        raise Stop("Stopped. Nothing was written to the H4.")
    flash(dfu_util, device, image)

    heading("Done")
    print("%s is on the H4." % image.name)
    print("The H4 restarts by itself. If the screen stays dark, switch it off and on.")
    if not restoring:
        print("In DipStick, check Settings > Generator chip matches your H4.")
        print("To go back to what was on the H4 before:")
        print('  python %s --restore "%s"' % (sys.argv[0], saved))


# ------------------------------------------------------------------- main ---

def main():
    parser = argparse.ArgumentParser(description="Install DipStick on a NanoVNA-H4.")
    parser.add_argument("--prerelease", action="store_true",
                        help="also consider test builds (pre-releases)")
    parser.add_argument("--file", type=Path, metavar="BIN",
                        help="flash this H4 firmware file instead of downloading one")
    parser.add_argument("--restore", type=Path, metavar="BIN",
                        help="write a backup made by this installer back to the H4")
    parser.add_argument("--dry-run", action="store_true",
                        help="download and detect the H4, but do not back up or flash")
    options = parser.parse_args()
    if options.file and options.restore:
        parser.error("use --file or --restore, not both")

    print("DipStick installer for the NanoVNA-H4")
    print("Files are kept in %s" % WORK_DIR)
    print("Free software with no warranty. You install it at your own risk.")
    print('Nothing is written to the H4 until you type "flash".')

    if options.restore:
        heading("Restore a backup")
        image = options.restore
        data = read_image(image)
        print("File     : %s" % image)
    elif options.file:
        heading("Firmware file")
        image = options.file
        data = read_image(image)
        require_h4_firmware(image, data)
        print("File     : %s" % image)
        print("SHA-256  : %s" % sha256_of(image))
        print("This file was not checked against a published checksum.")
    else:
        heading("Find the newest DipStick for the H4")
        image = download_firmware(*find_release(options.prerelease))
        data = read_image(image)
        require_h4_firmware(image, data)

    heading("dfu-util")
    dfu_util = get_dfu_util()

    write_to_h4(dfu_util, image, data, bool(options.restore), options.dry_run)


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
