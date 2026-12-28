#!/usr/bin/env python3
# Test for tools/fv2_capture.py: a fake unit on a pseudo-terminal answers like the stock shell.
import os, pty, sys, threading, tempfile, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fv2_capture

def fake_unit(fd, replies, stop):
    buf = b""
    while not stop.is_set():
        try: c = os.read(fd, 1)
        except OSError: return
        buf += c
        if c == b"\r":
            cmd = buf[:-1].decode(); buf = b""
            out = cmd.encode() + b"\r\n" + replies.get(cmd, cmd.encode() + b"?\r\n") + b"ch> "
            os.write(fd, out)

def run():
    fails = 0
    def expect(what, ok):
        nonlocal fails
        print(("  ok   " if ok else "  FAIL ") + what); fails += 0 if ok else 1
    m, s = pty.openpty()
    stop = threading.Event()
    replies = {"info": b"Model:        NanoVNA-F_V2\r\n", "version": b"0.5.0\r\n"}
    threading.Thread(target=fake_unit, args=(m, replies, stop), daemon=True).start()
    name = os.ttyname(s)
    got = fv2_capture.capture(name, "info", 2.0)
    expect("capture returns the whole reply up to the prompt", got == b"info\r\nModel:        NanoVNA-F_V2\r\nch> ")
    t0 = time.time(); got = fv2_capture.capture(name, "version", 2.0)
    expect("capture stops at the prompt, not the timeout", got.endswith(b"ch> ") and time.time() - t0 < 1.5)
    d = tempfile.mkdtemp()
    fv2_capture.capture_all(name, d, ["info", "junkcommand"])
    expect("capture_all writes one file per command", open(os.path.join(d, "info.txt"), "rb").read().startswith(b"info\r\n")
           and open(os.path.join(d, "junkcommand.txt"), "rb").read().endswith(b"?\r\nch> "))
    expect("capture_all writes timing.csv with a row per command", len(open(os.path.join(d, "timing.csv")).read().strip().splitlines()) == 3)
    stop.set()
    print("ALL PASSED" if not fails else f"{fails} FAILED")
    return fails

if __name__ == "__main__":
    sys.exit(1 if run() else 0)
