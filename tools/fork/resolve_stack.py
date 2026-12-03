"""Name the code addresses the unfinished-function guard logged.

    python tools/fork/resolve_stack.py [log file] [--map legoracers2.map]

Reads the "stack:" line of %TEMP%/lr2-unfinished.log (or the given file) and
looks each address up in the rebuilt executable's linker map, printing the
function that contains it. Addresses are in the REBUILT executable, not the
original. --map names another linker map (default build/msvc/legoracers2.map,
e.g. the map beside an executable built in another checkout). The list is every stack word that points into code, so it holds the
callers' return addresses in order, possibly mixed with stale values.
"""
import os
import re
import sys

import _common


def main():
    arguments = sys.argv[1:]
    map_file = os.path.join(_common.ROOT, "build", "msvc", "legoracers2.map")
    if "--map" in arguments:
        index = arguments.index("--map")
        map_file = arguments[index + 1]
        del arguments[index:index + 2]
    path = arguments[0] if arguments else os.path.join(os.environ.get("TEMP", "."), "lr2-unfinished.log")
    symbols = []
    with open(map_file, errors="replace") as f:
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
