#!/usr/bin/env python3
"""Record what a NanoVNA-F V2 answers on its USB console, byte for byte.

    python3 tools/fv2_capture.py /dev/ttyACM0 [out_dir]

Each command's reply (echo, output and the "ch> " prompt) goes to <out_dir>/<name>.txt,
the time it took to timing.csv, and the 800 x 480 RGB565 screen of "capture" to capture.bin.
Used to keep the stock firmware's answers as a reference (docs/fv2-stock-shell).
"""
import csv, os, sys, time
import serial

PROMPT = b"ch> "
COMMANDS = [
    "help", "info", "version", "SN", "frequencies", "data 0", "data 1",
    "scan 1000000 30000000 101 0b001", "scan 1000000 30000000 101 0b110", "scan 1000000 30000000 101 0b111",
    "sweep", "pause", "resume", "cal", "junkcommand",
]
CAPTURE_BYTES = 800 * 480 * 2


def file_name(cmd: str) -> str:
    return cmd.replace(" ", "_")


def capture(port: str, cmd: str, timeout_s: float) -> bytes:
    """Send cmd + CR and return everything up to and including the next prompt (or what came before the timeout)."""
    with serial.Serial(port, 115200, timeout=0.05) as s:
        s.reset_input_buffer()
        s.write(cmd.encode() + b"\r")
        out, end = b"", time.time() + timeout_s
        while time.time() < end:
            out += s.read(4096)
            if out.endswith(PROMPT):
                break
        return out


def capture_screen(port: str, timeout_s: float = 30.0) -> bytes:
    """The raw bytes of "capture", after its echo line."""
    with serial.Serial(port, 115200, timeout=0.2) as s:
        s.reset_input_buffer()
        s.write(b"capture\r")
        out, end = b"", time.time() + timeout_s
        while time.time() < end and len(out) < len(b"capture\r\n") + CAPTURE_BYTES:
            out += s.read(65536)
        return out[len(b"capture\r\n"):len(b"capture\r\n") + CAPTURE_BYTES]


def capture_all(port: str, out_dir: str, commands=COMMANDS, timeout_s: float = 15.0) -> None:
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "timing.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["command", "ms", "bytes"])
        for cmd in commands:
            t0 = time.time()
            reply = capture(port, cmd, timeout_s)
            w.writerow([cmd, int((time.time() - t0) * 1000), len(reply)])
            with open(os.path.join(out_dir, file_name(cmd) + ".txt"), "wb") as o:
                o.write(reply)


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    port = sys.argv[1]
    out_dir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "docs", "fv2-stock-shell")
    capture_all(port, out_dir)
    if "--no-screen" not in sys.argv:
        with open(os.path.join(out_dir, "capture.bin"), "wb") as o:
            o.write(capture_screen(port))
    print("saved in", os.path.abspath(out_dir))
    return 0


if __name__ == "__main__":
    sys.exit(main())
