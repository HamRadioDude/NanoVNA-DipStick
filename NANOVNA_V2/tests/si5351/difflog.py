# DipStick (GPL v3 or later), Si5351 comparison test (see README.md).
# Lists the writes that differ between two logs from harness.cpp.
import sys
a = open(sys.argv[1], 'rb').read(); b = open(sys.argv[2], 'rb').read()
ra = [a[i:i+3] for i in range(0, len(a), 3)]; rb = [b[i:i+3] for i in range(0, len(b), 3)]
init_end = next(i for i, r in enumerate(ra) if r[0] == ord('I'))
diff = [i for i in range(min(len(ra), len(rb))) if ra[i] != rb[i]]
show = lambda r: f"{chr(r[0])} r{r[1]}={r[2]:02x}"
print(f"records {len(ra)} vs {len(rb)}; Init ends at record {init_end}; differing records: {len(diff)}"
      f" ({sum(1 for i in diff if i < init_end)} in Init)")
regs = {}
for i in diff: regs.setdefault(ra[i][1], 0); regs[ra[i][1]] += 1
print("  registers involved:", {k: v for k, v in sorted(regs.items())})
for i in diff[:4]: print(f"  record {i}: old {show(ra[i])}  new {show(rb[i])}")
