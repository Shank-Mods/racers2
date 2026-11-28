"""Turn `// STUB:` into `// FUNCTION:` for the given addresses.

Usage: promote.py 0x00412340 [0x... ...]
Only promote after compare.py shows 100% (or a reviewed >=95% near match).
"""
import os
import sys

from _common import SRC

for arg in sys.argv[1:]:
    tag = "// STUB: LEGORACERS2 0x%08x" % int(arg, 16)
    hits = []
    for dp, _, files in os.walk(SRC):
        for fn in files:
            p = os.path.join(dp, fn)
            if tag in open(p, errors="ignore").read():
                hits.append(p)
    if len(hits) != 1:
        sys.exit("%s: found in %d files" % (arg, len(hits)))
    s = open(hits[0]).read()
    assert s.count(tag) == 1, arg
    open(hits[0], "w", newline="\n").write(s.replace(tag, tag.replace("STUB", "FUNCTION")))
    print("promoted", arg, os.path.basename(hits[0]))
