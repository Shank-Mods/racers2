"""Compare the last compare.py report with the scores in docs/progress.md.

Shows which documented functions dropped or rose, and whether every
"Verified exact" row is still 100%. Run after tools/compare.py.
"""
import re

from _common import PROGRESS, report

got = report()
prog = {}
for line in open(PROGRESS):
    m = re.match(r"\| `0x([0-9a-f]+)` \| `?([^|`]+)`? \| ([\d.]+)% \| ([^|]+)\|", line)
    if m:
        prog[int(m.group(1), 16)] = (m.group(2).strip(), float(m.group(3)), m.group(4).strip())

same = lower = higher = missing = 0
drops, rises = [], []
for a, (name, acc, status) in prog.items():
    f = got.get(a)
    if not f:
        missing += 1
        continue
    now = round(f.get("matching", 0) * 100, 2)
    if abs(now - acc) < 0.01:
        same += 1
    elif now < acc:
        lower += 1
        drops.append((hex(a), name, status, acc, now))
    else:
        higher += 1
        rises.append((hex(a), name, status, acc, now))

print("documented", len(prog), "reported", len(got), "same", same,
      "lower", lower, "higher", higher, "missing", missing)
exact = [a for a, (_, _, s) in prog.items() if s == "Verified exact"]
still = sum(1 for a in exact if a in got and got[a].get("matching", 0) >= 0.99999)
print("verified exact still 100%:", still, "of", len(exact))
for x in drops[:40]:
    print("DROP", *x)
for x in rises[:10]:
    print("RISE", *x)
