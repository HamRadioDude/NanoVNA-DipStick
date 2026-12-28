#!/usr/bin/env python3
"""Compare the F V2 USB console's replies with the stock firmware's, by layout.

    python3 tools/fv2_shell_replay.py /dev/ttyACM0

Sends each command recorded from the stock firmware (docs/fv2-stock-shell/*.txt) and compares the layout of
the reply, not its values: the echo, CR LF line ends, the "ch> " prompt, the number of lines, the number of
fields on each line, and which fields are numbers. More or fewer decimals do not count: PC programs read the
numbers, not their width.

"scan" with a mask is checked against what NanoVNA-Saver reads from version 0.7.1 (one line a point, the
fields the mask asks for), because the stock firmware 0.5.0 prints nothing for it.
Prints one ok / DIFF line a command, then the number of differences.
"""
import os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fv2_capture import COMMANDS, PROMPT, capture, file_name

STOCK_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "fv2-stock-shell")
NUMBER = re.compile(r"^-?\d+(\.\d+)?([eE][-+]?\d+)?$")
SKIP = {"SN"}   # stock only: DipStick has no serial number command
# Sent first (reply not checked): frequencies and data are read after a 101-point scan, as NanoVNA-Saver does with
# firmware below 0.7.1 and as the stock replies were recorded, so both have the same number of points
PREP = {c: "scan 1000000 30000000 101" for c in ("frequencies", "data 0", "data 1")}


def _split(cmd, reply):
    """(problems, body lines) for one reply: echo first, prompt last, CR LF between."""
    problems = []
    text = reply.decode(errors="replace")
    if "\n" in text.replace("\r\n", ""):
        problems.append("line ends are not CR LF")
    if not reply.endswith(PROMPT):
        problems.append('no "ch> " prompt at the end')
    lines = text[:-len(PROMPT)].split("\r\n") if reply.endswith(PROMPT) else text.split("\r\n")
    if lines and lines[-1] == "":
        lines = lines[:-1]
    if not lines or lines[0] != cmd:
        problems.append("no echo of the command")
        return problems, lines
    return problems, lines[1:]


def _shape(line):
    return [bool(NUMBER.match(f)) for f in line.split()]


def layout_diffs(cmd, stock, ours):
    """What differs between two replies to cmd, by layout. [] when they match."""
    _, s_body = _split(cmd, stock)
    diffs, o_body = _split(cmd, ours)
    if diffs:
        return diffs
    if len(s_body) != len(o_body):
        return [f"{len(o_body)} lines, stock has {len(s_body)}"]
    for i, (a, b) in enumerate(zip(s_body, o_body)):
        sa, sb = _shape(a), _shape(b)
        if len(sa) != len(sb):
            return [f"line {i + 1}: {len(sb)} fields, stock has {len(sa)}"]
        if sa != sb:
            return [f"line {i + 1}: a number where stock has text, or the other way round"]
    return []


def _mask(word):
    return int(word[2:], 2) if word.lower().startswith("0b") else int(word)


def scan_diffs(cmd, ours):
    """A scan with a mask, against NanoVNA-Saver's reading of it: a line a point, the mask's fields."""
    words = cmd.split()
    points, mask = int(words[3]), _mask(words[4])
    diffs, body = _split(cmd, ours)
    if diffs:
        return diffs
    if len(body) != points:
        return [f"{len(body)} lines for {points} points"]
    want = (1 if mask & 1 else 0) + (2 if mask & 2 else 0) + (2 if mask & 4 else 0)
    for i, line in enumerate(body):
        f = line.split()
        if len(f) != want or not all(NUMBER.match(x) for x in f):
            return [f"line {i + 1}: {len(f)} fields, {want} numbers wanted"]
        if mask & 1 and not f[0].isdigit():
            return [f"line {i + 1}: the frequency is not a whole number of Hz"]
    return []


def main(port):
    n = 0
    for cmd in COMMANDS:
        if cmd in SKIP:
            continue
        if cmd in PREP:
            capture(port, PREP[cmd], 20.0)
        ours = capture(port, cmd, 20.0)
        if cmd.startswith("scan") and len(cmd.split()) == 5:
            d, against = scan_diffs(cmd, ours), "NanoVNA-Saver"
        else:
            with open(os.path.join(STOCK_DIR, file_name(cmd) + ".txt"), "rb") as f:
                d, against = layout_diffs(cmd, f.read(), ours), "stock"
        n += 1 if d else 0
        print(f"{'ok  ' if not d else 'DIFF'} {cmd:34s} ({against}){': ' + d[0] if d else ''}")
    print(f"{n} differences")
    return n


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
