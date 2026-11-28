"""List the slots of a dispatch table in the original executable.

    python tools/fork/vtable.py 0x00532c88 [more tables...] [--slots N]

Prints each slot's offset, target address, the repository's current name, the
match score from the last compare.py report, and the PS2 symbol suggestion. The
listing stops at the first word that does not point into .text, or after N
slots (default 24).

Reads the configured original; nothing is executed.
"""
import struct
import sys

import _common
import disasm


def main():
    arguments = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not arguments:
        sys.exit(__doc__)
    limit = 24
    if "--slots" in sys.argv:
        limit = int(sys.argv[sys.argv.index("--slots") + 1], 0)
        arguments = [a for a in arguments if a != sys.argv[sys.argv.index("--slots") + 1]]
    image = disasm.Image(_common.original_exe())
    starts, names, ps2, sizes = disasm.load_names()
    known = set(starts)
    try:
        report = _common.report()
    except OSError:
        report = {}
    for argument in arguments:
        table = int(argument, 16)
        print("; table %08x" % table)
        for slot in range(limit):
            blob = image.read(table + slot * 4, 4)
            if not blob or len(blob) < 4:
                break
            target = struct.unpack("<I", blob)[0]
            found = image.section(target)
            if found is None or found[0] != ".text":
                break
            entry = report.get(target, {})
            score = entry.get("matching")
            status = "unrecovered" if target in known else "not an inventory entry"
            if score is not None:
                status = "%.0f%%%s" % (score * 100.0, " stub" if entry.get("stub") else "")
            line = "+0x%02x  %08x  %-44s %s" % (slot * 4, target, names.get(target, "?"), status)
            if target in ps2:
                line += "  | PS2 " + ps2[target]
            print(line)
        print()


if __name__ == "__main__":
    main()
