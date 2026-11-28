"""Name the code addresses the unfinished-function guard logged.

    python tools/fork/resolve_stack.py [log file]

Reads the "stack:" line of %TEMP%/lr2-unfinished.log (or the given file) and
looks each address up in the rebuilt executable's linker map, printing the
function that contains it. Addresses are in the REBUILT executable, not the
original. The list is every stack word that points into code, so it holds the
callers' return addresses in order, possibly mixed with stale values.
"""
import os
import re
import sys

import _common


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.environ.get("TEMP", "."), "lr2-unfinished.log")
    symbols = []
    with open(os.path.join(_common.ROOT, "build", "msvc", "legoracers2.map"), errors="replace") as f:
        for line in f:
            match = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)", line)
            if match:
                symbols.append((int(match.group(2), 16), match.group(1), match.group(3)))
    symbols.sort()
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line.startswith("stack:"):
                print(line)
                continue
            for text in line.split()[1:]:
                address = int(text, 16)
                best = None
                for start, name, module in symbols:
                    if start > address:
                        break
                    best = (start, name, module)
                if best:
                    print("  %08x  %s+0x%x  (%s)" % (address, best[1], address - best[0], best[2]))
                else:
                    print("  %08x  ?" % address)


if __name__ == "__main__":
    main()
