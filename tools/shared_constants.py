#!/usr/bin/env python3
"""Pair the per-file copies of shared header constants between the two binaries.

Retail defined a few constants as `const` objects in headers that most source
files include (pi and two pi; a "noname" CharBuffer24 and two periods with
their rates; the start-light timing). Every file has its own copy, and its
start-up code computes the derived values: 553 of the original's static
initialisers. Our headers do the same (util/types.h, game/objects/gamemanager.h).

reccmp pairs static initialisers by the matched variables they write, but it
matches variables by name, and every copy has the same name. This module
supplies the missing piece: reccmp/shared-constants.csv says which object file
of ours holds the copy that corresponds to each original file's copy, and
`match()` (run by tools/reccmp_asmcmp.py before reccmp's initialiser pass)
pairs those variables. reccmp itself then pairs the initialisers and compares
them as usual.

    python tools/shared_constants.py [--build-dir DIR]

regenerates the CSV from the original's initialiser table, the last report
and our build (PDB and linker map). An original file is given the object
file that holds most of its matched functions (the next one if that object's
copy is already taken, or the object has no copy); copies whose original
address already has an annotation are left alone.
"""

import argparse
import bisect
import collections
import csv
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

from toolchain import DEFAULT_BUILD_DIR, ROOT

CSV_PATH = ROOT / "reccmp" / "shared-constants.csv"
PDB_NAME = "LEGO Racers 2.pdb"

# Original C++ initialiser table (between ___xc_a and ___xc_z).
TABLE_START, TABLE_END = 0x0053D004, 0x0053DEE8
CHARBUFFER24_CONSTRUCTOR = 0x004A2130
PI_BITS, ONE_BITS, THREE_BITS = 0x40490FDB, 0x3F800000, 0x40400000

# Role -> (source constant, result) symbols of our headers.
ROLES = {
    "two_pi": ("g_pi", "g_twoPi"),
    "name": (None, "g_defaultBodypartName"),
    "blend": ("g_animationBlendTime", "g_animationBlendRate"),
    "short_blend": ("g_animationShortBlendTime", "g_animationShortBlendRate"),
    "start_light": ("g_raceStartLightInterval", "g_raceStartLightBestTime"),
    "start_power": ("g_raceStartPowerWindow", "g_raceStartPowerScale"),
}
HEADER_GROUP = {"two_pi": "types.h", "name": "gamemanager.h", "blend": "gamemanager.h",
                "short_blend": "gamemanager.h", "start_light": "gamemanager.h", "start_power": "gamemanager.h"}


# --- our build -----------------------------------------------------------

def module_data_symbols(pdb):
    """{(object file name, symbol name): (section, offset)} for module-local data."""
    from reccmp.cvdump.runner import Cvdump

    command = Cvdump(str(pdb)).symbols().cmd_line()
    if sys.platform == "win32" and command[0] == "wine":
        command = command[1:]
    output = subprocess.run(command, capture_output=True, text=True, errors="replace", check=True).stdout
    symbols = {}
    module = None
    for line in output.splitlines():
        match = re.match(r'\*\* Module: "([^"]+)"', line)
        if match:
            module = re.split(r"[\\/]", match.group(1))[-1].lower()
            continue
        match = re.search(r"S_[LG]DATA32: \[(\w{4}):(\w{8})\], Type:\s+\S+, (\S+)$", line)
        if match and module:
            symbols.setdefault((module, match.group(3)), (int(match.group(1), 16), int(match.group(2), 16)))
    return symbols


def read_rows(path=CSV_PATH):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def match(db, recomp_bin, build_dir):
    """Pair the listed variables in reccmp's database (before its initialiser pass)."""
    from reccmp.types import EntityType, ImageId

    if not CSV_PATH.exists():
        return
    symbols = module_data_symbols(Path(build_dir) / PDB_NAME)
    by_initializer = collections.defaultdict(list)
    for row in read_rows():
        by_initializer[row["initializer"]].append(row)
    skipped = 0
    with db.batch() as batch:
        for rows in by_initializer.values():
            pairs = []
            for row in rows:
                orig = int(row["address"], 16)
                location = symbols.get((row["object"].lower(), row["symbol"]))
                # Leave copies alone that a source annotation (for example a
                # draft's array over the whole file's data) already covers.
                if location is None or db.intersects(ImageId.ORIG, orig):
                    break
                pairs.append((orig, recomp_bin.get_abs_addr(*location), row["symbol"]))
            else:
                for orig, recomp, name in pairs:
                    batch.set(ImageId.ORIG, orig, type=EntityType.DATA, name=name)
                    batch.match(orig, recomp)
                continue
            skipped += 1
    if skipped:
        print(f"[WARNING] {skipped} initialisers in {CSV_PATH.name} skipped: no copy in our build, "
              "or the original address is already annotated", flush=True)


# --- generation ------------------------------------------------------------

def original_copies(image):
    """Shared-constant initialisers of the original, grouped by source file, in table order."""
    import capstone

    engine = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    word = lambda address: struct.unpack("<I", image.read(address, 4))[0]
    files, current, previous_end = [], None, None
    for slot in range(TABLE_START, TABLE_END, 4):
        thunk = word(slot)
        head = image.read(thunk, 5) if thunk else b""
        if not head or head[0] != 0xE9:
            continue
        body = (thunk + 5 + struct.unpack_from("<i", head, 1)[0]) & 0xFFFFFFFF
        code = list(engine.disasm(image.read(body, 48), body))
        last = next((n for n, i in enumerate(code) if i.mnemonic in ("ret", "jmp")), None)
        if last is None:  # a longer initialiser: never a copy, ends any run
            previous_end = None
            continue
        code = code[:last + 1]
        text = " ; ".join("%s %s" % (i.mnemonic, i.op_str) for i in code)
        end = (code[-1].address + code[-1].size + 15) & ~15
        operands = [int(x, 16) for x in re.findall(r"0x[0-9a-f]{6,8}", text)]
        shape = re.sub(r"0x[0-9a-f]{6,8}", "X", text)
        copy = None
        if shape == "fld dword ptr [X] ; fadd st(0), st(0) ; fstp dword ptr [X] ; ret " and word(operands[0]) == PI_BITS:
            copy = ("two_pi", operands[0], operands[1])
        elif shape == "fld dword ptr [X] ; fdiv dword ptr [X] ; fstp dword ptr [X] ; ret " and word(operands[0]) == ONE_BITS:
            value = struct.unpack("<f", image.read(operands[1], 4))[0]
            if value in (0.5, 0.25):
                copy = ("rate %g" % value, operands[1], operands[2])
        elif shape == "fld dword ptr [X] ; fmul dword ptr [X] ; fsub dword ptr [X] ; fstp dword ptr [X] ; ret " \
                and operands[0] == operands[2] and word(operands[1]) == THREE_BITS \
                and abs(struct.unpack("<f", image.read(operands[0], 4))[0] - 0.8) < 1e-6:
            copy = ("start_light", operands[0], operands[3])
        elif shape == "push X ; mov ecx, X ; call X ; ret " and operands[2] == CHARBUFFER24_CONSTRUCTOR \
                and image.cstring(operands[0], 16) == "noname":
            copy = ("name", None, operands[1])
        # The copies of one file are consecutive (thunk, body, thunk, ...): a
        # gap, or a second two pi, starts the next file.
        adjacent = previous_end is not None and previous_end <= thunk <= previous_end + 16
        previous_end = end
        if copy is None:
            continue
        if current is None or not adjacent or (copy[0] == "two_pi" and any(c[1] == "two_pi" for c in current)):
            current = []
            files.append(current)
        current.append((thunk, copy[0], copy[1], copy[2], body))
    # Name the 0.25/0.5 rates by the constant that precedes them: the name is
    # followed by the 0.5 and 0.25 animation periods, the start light by its
    # 0.25 power window.
    named = []
    for copies in files:
        pending = []
        roles = []
        for thunk, kind, source, result, body in copies:
            if kind == "name":
                pending += [("blend", "rate 0.5"), ("short_blend", "rate 0.25")]
            elif kind == "start_light":
                pending += [("start_power", "rate 0.25")]
            if kind.startswith("rate"):
                role = next((p for p in pending if p[1] == kind), None)
                if role is None:
                    continue
                pending.remove(role)
                kind = role[0]
            roles.append((kind, source, result, body))
        named.append((copies[0][0], roles))
    return named


def generate(build_dir, verbose=False):
    sys.path.insert(0, str(ROOT / "tools" / "fork"))
    import _common
    import disasm

    image = disasm.Image(_common.original_exe())
    files = original_copies(image)
    symbols = module_data_symbols(build_dir / PDB_NAME)
    names_in = collections.defaultdict(set)
    for (module, name) in symbols:
        names_in[module].add(name)

    # Our functions by address -> object file (linker map, code section).
    functions = []
    for line in (build_dir / "legoracers2.map").read_text(encoding="latin-1").splitlines():
        found = re.match(r"\s+0001:[0-9a-f]+\s+\S+\s+([0-9a-f]{8}) f?\s+(\S+)$", line)
        if found:
            functions.append((int(found.group(1), 16), found.group(2).lower()))
    functions.sort()
    starts = [a for a, _ in functions]
    report = json.loads((build_dir / "reports" / "LEGORACERS2.json").read_text())["data"]
    # The copies' own initialisers say nothing about where the file went (and
    # unpaired thunks may be paired arbitrarily); a file's other start-up
    # routines, paired through their variables, do.
    copy_bodies = set()
    for _, roles in files:
        copy_bodies.update(role[3] for role in roles)
    matched = sorted((int(e["address"], 16), int(e["recomp"], 16)) for e in report
                     if e.get("recomp") and not e.get("folded") and not e["name"].startswith("$CRT")
                     and int(e["address"], 16) not in copy_bodies
                     and not (e["name"].startswith("Static initializer")
                              and image.read(int(e["address"], 16), 1) == b"\xe9"))
    original_starts = [a for a, _ in matched]

    annotated, claimed = set(), set()
    marker = re.compile(r"//\s*(?:GLOBAL|FUNCTION|STUB):\s*LEGORACERS2\s+0x([0-9a-fA-F]+)")
    for path in list((ROOT / "LEGO Racers 2").rglob("*.cpp")) + list((ROOT / "LEGO Racers 2").rglob("*.h")):
        if path.name == "staticinitializers.h":
            claimed.update(int(m, 16) for m in marker.findall(path.read_text(encoding="utf-8")))
            continue
        annotated.update(int(m, 16) for m in marker.findall(path.read_text(encoding="utf-8")))

    def object_of(recomp_address):
        position = bisect.bisect_right(starts, recomp_address) - 1
        return functions[position][1] if position >= 0 else None

    # Code that reads a file's copy (pi in a sine table, the blend period in
    # an animation update) settles which object it went to; the code around
    # the copy only suggests it.
    text = next((s for s in image.sections if s[0] == ".text"), None)
    code = image.data[text[3]:text[3] + text[4]]
    recomp_of = dict(matched)
    with (ROOT / "reccmp" / "function-inventory.csv").open(newline="") as stream:
        inventory = sorted(int(row["address"], 16) for row in csv.DictReader(stream))

    def readers(address):
        found, needle = [], struct.pack("<I", address)
        offset = code.find(needle)
        while offset >= 0:
            position = bisect.bisect_right(inventory, text[1] + offset) - 1
            if position >= 0 and inventory[position] in recomp_of:
                found.append(inventory[position])
            offset = code.find(needle, offset + 1)
        return found

    # Each file's copy goes to one object of ours, and each object's copy to
    # at most one file: a maximum matching (augmenting paths, best object
    # first), which pairs as many files as possible.
    choices, roles_of, wanted = {}, {}, []
    bounds = [start for start, _ in files] + [0x0050D8B0]
    for index, (start, roles) in enumerate(files):
        votes = collections.Counter()
        low = bisect.bisect_left(original_starts, start)
        high = bisect.bisect_left(original_starts, bounds[index + 1])
        for _, recomp_address in matched[low:high]:
            obj = object_of(recomp_address)
            if obj:
                votes[obj] += 1
        for _, source, result, _ in roles:
            for address in (source, result):
                for reader in readers(address) if address else ():
                    obj = object_of(recomp_of[reader])
                    if obj:
                        votes[obj] += 1000
        by_group = collections.defaultdict(list)
        for role in roles:
            by_group[HEADER_GROUP[role[0]]].append(role)
        for group, group_roles in by_group.items():
            group_roles = [r for r in group_roles if r[3] not in annotated and r[2] not in annotated
                           and (r[1] is None or r[1] not in annotated)]
            if not group_roles:
                continue
            key = (start, group)
            wanted.append((key, votes))
            roles_of[key] = group_roles
            ranked = [obj for obj, count in sorted(votes.items(), key=lambda v: (-v[1], v[0]))
                      if all(ROLES[r[0]][1] in names_in[obj] for r in group_roles)]
            choices[key] = ranked

    owner = {}  # (group, obj) -> file key

    def assign(key, seen):
        for obj in choices[key]:
            slot = (key[1], obj)
            if slot in seen:
                continue
            seen.add(slot)
            if slot not in owner or assign(owner[slot], seen):
                owner[slot] = key
                return True
        return False

    # Copies whose initialiser already has a marker go first (they must stay
    # paired), then those read by code, so these keep their pairing (and the
    # object holding that code, when the matching allows) over the rest.
    def priority(item):
        key, votes = item
        marked = any(role[3] in claimed for role in roles_of[key])
        return (not marked, -max(list(votes.values()) + [0]) // 1000)

    for key, _ in sorted(wanted, key=priority):
        assign(key, set())
    rows, done = [], set()
    for (group, obj), key in owner.items():
        done.add(key)
        for kind, source, result, body in roles_of[key]:
            source_symbol, result_symbol = ROLES[kind]
            if source is not None:
                rows.append((source, obj, source_symbol, body))
            rows.append((result, obj, result_symbol, body))
    if verbose:
        for key, votes in wanted:
            if key not in done:
                print("unpaired %08x %s: votes %s" % (key[0], key[1], dict(votes.most_common(4))))
    rows.sort()
    with CSV_PATH.open("w", newline="\n") as stream:
        stream.write("address,object,symbol,initializer\n")
        for address, obj, symbol, body in rows:
            stream.write("%08x,%s,%s,%08x\n" % (address, obj, symbol, body))
    print(f"{len(rows)} variables in {len(set(r[3] for r in rows))} initialisers written to {CSV_PATH}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD_DIR)
    parser.add_argument("--verbose", action="store_true", help="list the files left unpaired and their votes")
    arguments = parser.parse_args()
    generate(arguments.build_dir.resolve(), arguments.verbose)


if __name__ == "__main__":
    main()
