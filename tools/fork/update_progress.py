"""Rewrite the score column of docs/progress.md from the last compare.py report."""
import re

from _common import PROGRESS, report

got = report()
lines = open(PROGRESS).read().split("\n")
changed = 0
for i, line in enumerate(lines):
    m = re.match(r"\| `0x([0-9a-f]+)` \| (`[^`]+`) \| ([\d.]+)% \| ([^|]+)\|", line)
    if not m:
        continue
    f = got.get(int(m.group(1), 16))
    if not f:
        continue
    now = "%.2f" % (f.get("matching", 0) * 100)
    if now != m.group(3):
        lines[i] = line.replace("| %s%% |" % m.group(3), "| %s%% |" % now, 1)
        changed += 1
open(PROGRESS, "w", newline="\n").write("\n".join(lines))
print("rows changed", changed)
