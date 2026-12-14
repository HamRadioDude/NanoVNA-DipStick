"""PC test of tools/fv2_shell_replay.py's layout comparison (no unit needed): python3 tools/test_fv2_shell_replay.py"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fv2_shell_replay import layout_diffs, scan_diffs, PREP

fails = 0
def expect(what, ok):
    global fails
    print(("  ok   " if ok else "  FAIL ") + what)
    fails += 0 if ok else 1

STOCK_DATA = b"data 0\r\n1.003516 0.015097\r\n0.998808 0.000486\r\nch> "
expect("same layout, other values and more decimals: no difference",
       layout_diffs("data 0", STOCK_DATA, b"data 0\r\n0.999658880 0.005211778\r\n0.999173312 0.004365008\r\nch> ") == [])
expect("a missing line is a difference",
       any("lines" in d for d in layout_diffs("data 0", STOCK_DATA, b"data 0\r\n0.999658880 0.005211778\r\nch> ")))
expect("a missing field is a difference",
       any("fields" in d for d in layout_diffs("data 0", STOCK_DATA, b"data 0\r\n0.99 0.01\r\n0.99\r\nch> ")))
expect("a number where stock has text (or the other way) is a difference",
       any("number" in d for d in layout_diffs("data 0", STOCK_DATA, b"data 0\r\n0.99 x\r\n0.99 0.01\r\nch> ")))
expect("no echo is a difference",
       any("echo" in d for d in layout_diffs("data 0", STOCK_DATA, b"0.99 0.01\r\n0.99 0.01\r\nch> ")))
expect("no prompt at the end is a difference",
       any("prompt" in d for d in layout_diffs("data 0", STOCK_DATA, b"data 0\r\n0.99 0.01\r\n0.99 0.01\r\n")))
expect("LF without CR is a difference",
       any("CR LF" in d for d in layout_diffs("data 0", STOCK_DATA, b"data 0\n0.99 0.01\n0.99 0.01\nch> ")))

def scan(lines):
    return ("scan 1000000 30000000 3 0b111\r\n" + "".join(l + "\r\n" for l in lines) + "ch> ").encode()
expect("scan 0b111, 3 points: frequency + 4 numbers on 3 lines is right",
       scan_diffs("scan 1000000 30000000 3 0b111", scan(["1000000 1.0 0.0 0.0 0.0", "15500000 1.0 0.0 0.0 0.0", "30000000 1.0 0.0 0.0 0.0"])) == [])
expect("scan 0b111 with only 2 lines for 3 points is a difference",
       scan_diffs("scan 1000000 30000000 3 0b111", scan(["1000000 1.0 0.0 0.0 0.0", "30000000 1.0 0.0 0.0 0.0"])) != [])
expect("scan 0b001: one whole number a line",
       scan_diffs("scan 1000000 30000000 3 0b001", scan(["1000000", "15500000", "30000000"]).replace(b"0b111", b"0b001")) == [])
expect("scan 0b001 with a fraction for a frequency is a difference",
       scan_diffs("scan 1000000 30000000 3 0b001", scan(["1000000", "15500000.5", "30000000"]).replace(b"0b111", b"0b001")) != [])

expect("frequencies and data are read after a 101-point scan, as NanoVNA-Saver does with stock",
       all(PREP.get(c) == "scan 1000000 30000000 101" for c in ("frequencies", "data 0", "data 1")))

print(f"\n{'ALL PASSED' if not fails else 'FAILED'}: {fails} failure(s)")
sys.exit(1 if fails else 0)
