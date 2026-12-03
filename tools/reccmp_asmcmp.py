#!/usr/bin/env python3
"""reccmp's asmcmp with two extra steps for this repository.

Before reccmp pairs the static initialisers of the two initialiser tables, the
per-file copies of shared header constants listed in reccmp/shared-constants.csv
are paired (see tools/shared_constants.py).

After all matching, every folded body of reccmp/folded-functions.csv that is
still unpaired takes the name of the rebuilt function at its symbol's address
(see name_folded_aliases), and every rebuilt copy of reccmp/rebuilt-twins.csv
takes the name of its identical twin (see name_rebuilt_twins). Everything
else is reccmp's own asmcmp, with the same arguments.
"""

import csv
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))

import reccmp.compare.core as core  # noqa: E402
from reccmp.tools import asmcmp  # noqa: E402
from reccmp.types import EntityType, ImageId  # noqa: E402

import shared_constants  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent

_match_crt_startup = core.match_crt_startup
_name_thunks = core.name_thunks


def match_crt_startup(db, orig_bin, recomp_bin):
    shared_constants.match(db, recomp_bin, Path.cwd())
    _match_crt_startup(db, orig_bin, recomp_bin)


def name_folded_aliases(db, build_dir):
    """Give each unpaired folded retail body the name of its rebuilt twin.

    Retail has several copies of some tiny bodies (an empty function, "return
    this"); our linker folds all of them into one, and reccmp can pair only one
    retail address with it. Which retail address that is depends on which
    copy the linker keeps, and that changes with unrelated edits. Calls to the
    other retail copies then show as an unknown address against a named
    function, so every caller drops a little. tools/folded_functions.py
    verifies that each listed retail address and its rebuilt symbol have the
    same complete body; this names the retail address after the function
    reccmp shows at the rebuilt address, so those calls compare equal
    whichever copy the linker kept. The entity is marked "skip": it is not a
    report row (folded_functions.py adds the verified rows).
    """
    link_map = build_dir / "legoracers2.map"
    table = ROOT / "reccmp" / "folded-functions.csv"
    if not link_map.exists() or not table.exists():
        return
    with table.open(newline="") as stream:
        aliases = list(csv.DictReader(stream))
    wanted = {alias["symbol"] for alias in aliases}
    symbols = {}
    for line in link_map.read_text(encoding="latin-1").splitlines():
        match = re.match(r"\s+[0-9a-fA-F]{4}:[0-9a-fA-F]+\s+(\S+)\s+([0-9a-fA-F]{8})\b", line)
        if match and match.group(1) in wanted:
            symbols[match.group(1)] = int(match.group(2), 16)
    with db.batch() as batch:
        for alias in aliases:
            orig = int(alias["address"], 16)
            recomp = symbols.get(alias["symbol"])
            if recomp is None:
                continue
            entity = db.get(ImageId.ORIG, orig, exact=True)
            if entity is not None and entity.recomp_addr is not None:
                continue
            twin = db.get(ImageId.RECOMP, recomp, exact=True)
            if twin is None or twin.best_name() is None:
                continue
            batch.set(ImageId.ORIG, orig, name=twin.best_name(), type=EntityType.FUNCTION, skip=True)


def _function_body(image_bytes, base, address, limit=64):
    """The bytes of a small function up to and including its first ret."""
    offset = address - base
    code = image_bytes[offset:offset + limit]
    for index, byte in enumerate(code):
        if byte == 0xC3:
            return code[:index + 1]
        if byte == 0xC2:
            return code[:index + 3]
    return None


def name_rebuilt_twins(db, build_dir):
    """Give each rebuilt copy listed in reccmp/rebuilt-twins.csv its twin's name.

    The reverse of name_folded_aliases: retail's linker folded an in-line
    function's out-of-line copy into a non-inline function with the same body
    (the Vector constructor into Vector3::SetValues at 0x00404100), but ours
    keeps both, because only in-line functions are foldable packages without
    /Gy. Calls to our copy then name a function retail does not have. Each row
    names our copy (symbol) and the function it equals (twin); when both bodies
    are present and identical, the copy is shown under the twin's name.
    """
    link_map = build_dir / "legoracers2.map"
    table = ROOT / "reccmp" / "rebuilt-twins.csv"
    exe = build_dir / "LEGO Racers 2.exe"
    if not link_map.exists() or not table.exists() or not exe.exists():
        return
    with table.open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    wanted = {row["symbol"] for row in rows} | {row["twin"] for row in rows}
    symbols = {}
    for line in link_map.read_text(encoding="latin-1").splitlines():
        match = re.match(r"\s+0001:[0-9a-fA-F]+\s+(\S+)\s+([0-9a-fA-F]{8})\b", line)
        if match and match.group(1) in wanted:
            symbols[match.group(1)] = int(match.group(2), 16)
    data = exe.read_bytes()
    # The first section's file offset and virtual address (PE headers).
    pe = int.from_bytes(data[0x3C:0x40], "little")
    optional = pe + 24
    image_base = int.from_bytes(data[optional + 28:optional + 32], "little")
    section = optional + int.from_bytes(data[pe + 20:pe + 22], "little")
    virtual_address = int.from_bytes(data[section + 12:section + 16], "little")
    raw_offset = int.from_bytes(data[section + 20:section + 24], "little")
    base = image_base + virtual_address - raw_offset
    with db.batch() as batch:
        for row in rows:
            copy = symbols.get(row["symbol"])
            twin = symbols.get(row["twin"])
            if copy is None or twin is None or copy == twin:
                continue
            body = _function_body(data, base, copy)
            if body is None or body != _function_body(data, base, twin):
                continue
            twin_entity = db.get(ImageId.RECOMP, twin, exact=True)
            if twin_entity is None or twin_entity.best_name() is None:
                continue
            batch.set(ImageId.RECOMP, copy, name=twin_entity.best_name())


def name_thunks(db):
    name_folded_aliases(db, Path.cwd())
    name_rebuilt_twins(db, Path.cwd())
    _name_thunks(db)


core.match_crt_startup = match_crt_startup
core.name_thunks = name_thunks

if __name__ == "__main__":
    sys.exit(asmcmp.main())
