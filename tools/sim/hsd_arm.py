"""Run the linked H-SD calibration and menu code in a Cortex-M0 with 16 KiB SRAM.

Usage: python tools/sim/hsd_arm.py build/hsd/H-SD.elf
Requires unicorn 2.1, pyelftools, dosfstools and mtools. Calls firmware
functions, not reset. The SD sectors, RF samples, clock and LCD are simulated.
"""
import argparse
import cmath
import math
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE, UC_HOOK_MEM_READ
from unicorn.arm_const import (
    UC_CPU_ARM_CORTEX_M0, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP,
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
)

FLASH = 0x08000000
RAM = 0x20000000
RETURN = FLASH + 128 * 1024 - 2
ARGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]


class Instrument:
    def __init__(self, elf):
        self.cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        self.cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M0)
        self.cpu.mem_map(FLASH, 128 * 1024)
        self.cpu.mem_map(RAM, 16 * 1024)
        for seg in elf.iter_segments():
            if seg["p_type"] == "PT_LOAD" and seg["p_filesz"]:
                self.cpu.mem_write(seg["p_vaddr"], seg.data())
        self.symbols = {s.name: s for s in elf.get_section_by_name(".symtab").iter_symbols()}
        wa = self.symbol("waThread1")
        self.top = wa["st_value"] + wa["st_size"]
        self.usage = 0
        self.rows = 0
        self.frame = bytearray()
        self.card = b""
        for name, value in [("adc_vbat_read", 0), ("lcd_bulk_finish", 0)]:
            self.cpu.mem_write(self.addr(name), bytes([value, 0x20, 0x70, 0x47]))  # movs r0,#n; bx lr
        self.stub("disk_initialize", self.mount_card)
        self.stub("disk_read", self.read_sectors)
        transfer = self.addr("lcd_bulk_buffer")
        self.cpu.mem_write(transfer, b"\x70\x47")
        self.cpu.hook_add(UC_HOOK_CODE, self.transfer, begin=transfer, end=transfer)

    def symbol(self, name):
        if name in self.symbols:
            return self.symbols[name]
        # GCC LTO gives local implementations .constprop.N and .lto_priv.N names.
        matches = [s for k, s in self.symbols.items() if k.startswith(name + ".")]
        if len(matches) != 1:
            raise ValueError(f"Need one symbol for {name}; build the documented GCC H-SD profile")
        return matches[0]

    def addr(self, name):
        symbol = self.symbol(name)
        value = symbol["st_value"]
        return value & ~1 if symbol["st_info"]["type"] == "STT_FUNC" else value

    def stub(self, name, function):
        entry = self.addr(name)
        self.cpu.mem_write(entry, b"\x70\x47")  # bx lr

        def callback(cpu, address, size, data):
            result = function(*(cpu.reg_read(reg) for reg in ARGS))
            cpu.reg_write(UC_ARM_REG_R0, result or 0)

        self.cpu.hook_add(UC_HOOK_CODE, callback, begin=entry, end=entry)

    def mount_card(self, *_):
        self.cpu.mem_write(self.addr("CardStatus"), bytes([0x88 if self.card else 0]))
        return 0 if self.card else 1

    def read_sectors(self, drive, dest, sector, count):
        data = self.card[sector * 512:(sector + count) * 512]
        assert drive == 0 and count and len(data) == count * 512
        self.cpu.mem_write(dest, data)

    def transfer(self, cpu, address, size, data):
        x, y, w, h = [cpu.reg_read(reg) for reg in ARGS]
        assert x == 0 and y == self.rows and w == 240 and 0 < h <= 320 - y
        self.frame.extend(cpu.mem_read(self.addr("spi_buffer"), 2 * w * h))
        self.rows += h

    def call(self, name, *args):
        # Fill the application portion only, not ChibiOS's thread/control space.
        low = self.top - 1536
        pattern = b"\xa5" * 1536
        self.cpu.mem_write(low, pattern)
        self.cpu.reg_write(UC_ARM_REG_SP, self.top)
        self.cpu.reg_write(UC_ARM_REG_LR, RETURN | 1)
        for reg, value in zip(ARGS, args):
            self.cpu.reg_write(reg, value & 0xffffffff)
        self.cpu.emu_start(self.addr(name) | 1, RETURN, count=150_000_000)
        assert self.cpu.reg_read(UC_ARM_REG_PC) == RETURN, f"{name} did not return"
        stack = self.cpu.mem_read(low, len(pattern))
        changed = next((i for i, pair in enumerate(zip(pattern, stack)) if pair[0] != pair[1]), len(pattern))
        assert changed >= 64, f"{name}: insufficient simulated stack margin"
        self.usage = max(self.usage, len(pattern) - changed)
        return self.cpu.reg_read(UC_ARM_REG_R0)


def properties_layout(elf):
    for cu in elf.get_dwarf_info().iter_CUs():
        for die in cu.iter_DIEs():
            name = die.attributes.get("DW_AT_name")
            if die.tag == "DW_TAG_structure_type" and name and name.value == b"properties":
                fields = {}
                for m in die.iter_children():
                    if m.tag != "DW_TAG_member":
                        continue
                    offset = m.attributes["DW_AT_data_member_location"].value
                    label = m.attributes.get("DW_AT_name")
                    if label:
                        fields[label.value.decode()] = offset
                    else:
                        union = m.get_DIE_from_attribute("DW_AT_type")
                        if any(x.attributes.get("DW_AT_name") and x.attributes["DW_AT_name"].value == b"_cal_data"
                               for x in union.iter_children()):
                            fields["_cal_data"] = offset
                if "_cal_data" in fields:
                    return fields
    raise ValueError("properties layout missing: use the unstripped H-SD ELF")


def test(elf):
    board = Instrument(elf)
    test_usb(board)
    # Equivalent to si5351_set_band_mode(0), which boot normally calls.
    board.cpu.mem_write(board.addr("band_s"), struct.pack("<I", board.addr("band_strategy_33H_SI5351")))
    fields = properties_layout(elf)
    props = board.addr("current_props")
    points = 401
    for field, value in [("_sweep_points", points), ("_cal_sweep_points", points), ("_cal_status", 7)]:
        board.cpu.mem_write(props + fields[field], struct.pack("<H", value))
    board.cpu.mem_write(props + fields["_cal_frequency0"], struct.pack("<II", 1_000_000, 21_000_000))
    buf = board.addr("spi_buffer")
    max_error = 0
    for strength in (0.9, 0.04):
        def fixture(p):
            return (complex(.03, -.02), complex(-.12, .04), strength * complex(1 - p / 1000, .3))

        for p in range(points):
            ed, es, er = fixture(p)
            for standard, g in enumerate((0, 1, -1)):
                raw = ed + er * g / (1 - es * g)
                offset = fields["_cal_data"] + (standard * points + p) * 4
                board.cpu.mem_write(props + offset, struct.pack("<ee", raw.real, raw.imag))
        board.cpu.mem_write(props + fields["_cal_status"], struct.pack("<H", 7))
        board.call("cal_done")
        for p in range(points * 2 - 1):
            freq = 1_000_000 + 25_000 * p
            board.call("cal_interpolate", -1, freq, buf)
            values = struct.unpack("<10f", board.cpu.mem_read(buf, 40))
            ed, es, er = fixture(p / 2)
            for g in (0j, .1 + .2j, -.6 + .3j, .98j):
                raw = ed + er * g / (1 - es * g)
                signal = raw - complex(*values[:2])
                recovered = signal / (complex(*values[4:6]) + complex(*values[2:4]) * signal)
                max_error = max(max_error, abs(recovered - g))
    assert max_error < .003, max_error
    board.call("dt_go", 0, 0)
    board.call("dt_render")
    assert board.rows == 320 and len(set(board.frame)) > 10
    print(f"Cortex-M0: solved both {points}-point fixtures; max |gamma error| {max_error:.6f}.")
    test_acquisition(board, fields, fixture)
    print(f"Menu: 240 x 320 pixels. Max stack touched in tested calls: {board.usage}/1536 bytes.")


def test_usb(board):
    # Back the F072 USB registers and packet memory with RAM. Initialize
    # USBD1.config as usbStart would, then use the real endpoint-zero code.
    driver = board.addr("USBD1")
    pma = 0x40006000
    board.cpu.mem_map(0x40005000, 8192)
    board.cpu.mem_write(driver + 4, struct.pack("<I", board.addr("usbcfg")))
    board.call("_usb_reset", driver)
    tx, _, rx, _ = struct.unpack("<4H", board.cpu.mem_read(pma, 8))
    assert tx != rx and 64 <= min(tx, rx) and max(tx, rx) <= 1024 - 64

    for dtype, name, length in [(1, "vcom_device_descriptor_data", 18),
                                (2, "vcom_configuration_descriptor_data", 9)]:
        board.cpu.mem_write(pma + rx, struct.pack("<BBHHH", 0x80, 6, dtype << 8, 0, length))
        board.call("_usb_ep0setup", driver, 0)
        assert struct.unpack("<H", board.cpu.mem_read(pma + 2, 2))[0] == length
        assert board.cpu.mem_read(pma + tx, length) == board.cpu.mem_read(board.addr(name), length)

    # Deliberately misalign a packet and catch both unaligned loads and
    # reads past its end (Unicorn does not always fault on these itself).
    buf = board.addr("spi_buffer") + 1
    data = bytes(range(64))
    board.cpu.mem_write(buf, data)
    for length in (0, 1, 7, 18, 63, 64):
        def check_read(cpu, access, address, size, value, user):
            assert address % size == 0 and address + size <= buf + length
        hook = board.cpu.hook_add(UC_HOOK_MEM_READ, check_read, begin=buf, end=buf + 63)
        board.call("usbStartTransmitI", driver, 0, buf, length)
        board.cpu.hook_del(hook)
        assert board.cpu.mem_read(pma + tx, length) == data[:length]
    print("USB: endpoint zero returned device and configuration descriptors; unaligned transfers passed.")


def test_acquisition(board, fields, fixture):
    # Feed the production file reader the actual record bytes just solved in
    # emulated SRAM. Only disk_read is replaced; FatFS and the CRC run on ARM.
    points = 401
    props = board.addr("current_props")
    board.cpu.mem_write(props + fields["_frequency0"], struct.pack("<II", 1_000_000, 21_000_000))
    payload = board.cpu.mem_read(props, board.symbol("current_props")["st_size"])
    record = struct.pack("<4I", 0x31445348, 0, len(payload), 1) + payload
    with tempfile.TemporaryDirectory() as tmp:
        image = Path(tmp) / "card.img"
        slot = Path(tmp) / "R0.A"
        slot.write_bytes(record + struct.pack("<I", zlib.crc32(record)))
        subprocess.run(["mkfs.fat", "-C", image, "4096"], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(["mmd", "-i", image, "::HSD1"], check=True)
        subprocess.run(["mcopy", "-i", image, slot, "::HSD1/R0.A"], check=True)
        board.card = image.read_bytes()

    assert board.call("load_properties", 0) == 0
    frequencies, expected = [], [[], []]
    standard = None

    def tune(freq, *_):
        frequencies.append(freq)

    def sample(dest, *_):
        p = len(frequencies) - 1
        ed, es, er = fixture(p)
        if standard is None:
            ch = int(len(expected[0]) > len(expected[1]))
            g = complex((p - 350) / 800, -.125) if ch == 0 else complex(.625, p / 1000)
            expected[ch].append(g)
            raw = ed + er * g / (1 - es * g) if ch == 0 else g
        else:
            raw = ed + er * standard / (1 - es * standard)
        board.cpu.mem_write(dest, struct.pack("<ff", raw.real, raw.imag))

    board.stub("si5351_set_frequency", tune)
    board.stub("i2c_transfer", lambda *_: 0)
    board.stub("calculate_gamma", sample)
    board.stub("lcd_fill", lambda *_: 0)
    board.cpu.mem_map(0x48000000, 0x4000)  # GPIO LED
    board.cpu.mem_map(0x40000000, 0x1000)  # free-running timer
    wait = board.addr("wait_count")
    board.cpu.hook_add(UC_HOOK_MEM_READ, lambda cpu, *_: cpu.mem_write(wait, b"\0\0"),
                       begin=wait, end=wait)
    assert board.call("sweep", 0, 3 | 1 << 5) == 1  # S11 + S21 + calibration
    assert frequencies == [1_000_000 + p * 50_000 for p in range(points)]
    for ch in range(2):
        assert len(expected[ch]) == points
        data = board.cpu.mem_read(props + fields["_cal_data"] + ch * points * 8, points * 8)
        error = max(abs(complex(r, i) - g) for (r, i), g in zip(struct.iter_unpack("<ff", data), expected[ch]))
        assert error < .003, (ch, error)
    print("Linked sweep: acquired and corrected 401 distinct frequencies on each channel from a FAT-backed slot.")

    # A 512-point inverse transform pads past the end of a 401-point channel.
    # A single occupied bin has a known phase at every sample, including 400.
    arena = props + fields["_cal_data"]
    board.cpu.mem_write(props + fields["_mode"], struct.pack("<H", 9))  # bandpass, rectangular window
    bins = [400, 1]
    for ch, tone in enumerate(bins):
        channel = bytearray(points * 8)
        struct.pack_into("<ff", channel, tone * 8, 1, 0)
        board.cpu.mem_write(arena + ch * len(channel), bytes(channel))
    board.call("transform_domain", 3)
    for ch, tone in enumerate(bins):
        data = board.cpu.mem_read(arena + ch * points * 8, points * 8)
        for p, (r, i) in enumerate(struct.iter_unpack("<ff", data)):
            assert abs(points * complex(r, i) - cmath.exp(2j * math.pi * p * tone / 512)) < .0001
    print("Both 512-point transforms preserved the adjacent channel and matched the analytical waveforms.")

    board.cpu.mem_write(props + fields["_cal_status"], b"\0\0")
    for term, standard in [(1, 1), (2, -1), (0, 0)]:
        frequencies.clear()
        board.call("cal_collect", term)
        assert len(frequencies) == points
        data = board.cpu.mem_read(arena + term * points * 4, points * 4)
        for p, (r, i) in enumerate(struct.iter_unpack("<ee", data)):
            ed, es, er = fixture(p)
            assert abs(complex(r, i) - (ed + er * standard / (1 - es * standard))) < .0001
    board.call("cal_done")
    assert board.cpu.mem_read(arena, len(payload) - fields["_cal_data"] - 4) == payload[fields["_cal_data"]:-4]
    print("OPEN, SHORT and LOAD acquired directly into all 401 coefficient rows and reproduced the solved slot.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf")
    with open(parser.parse_args().elf, "rb") as stream:
        test(ELFFile(stream))
