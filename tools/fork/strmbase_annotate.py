"""Regenerate the DirectShow base-class annotations from a built STRMBASE.lib.

    python tools/fork/strmbase_annotate.py [--build-dir build/msvc]

Needs a finished build (tools/build.py builds <build>/strmbase/STRMBASE.lib
from the DirectX 8.0 SDK sample, tools/strmbase.py). Writes
`LEGO Racers 2/library_strmbase.h` (LIBRARY markers) and
`reccmp/strmbase-data.csv` (the GUIDs, vtables, strings and globals those
functions use), then run compare.py. See docs/library-identification.md.

1. Walk retail 0x0049b940-0x004a2120: at each 16-byte aligned position find the
   library functions whose bytes equal retail's at every non-relocation byte
   (the longest wins), step over it and its padding. Unmatched stretches are
   reported; the three known ones are amfilter.cpp bodies that differ from the
   DX8.0 sample source (UNMATCHED).
2. Identical bodies of several classes are told apart by their relocation
   targets: a call/jump/address must hit the address assigned to that symbol
   (iterated), and a GUID reference must hold that GUID's value. What remains
   identical takes the class of the nearest unique neighbour (retail keeps the
   object's function order).
3. For every exact LIBRARY function, each DIR32 relocation gives a retail data
   address and the rebuilt address of the same symbol (linker map): those
   become the CSV rows reccmp pairs by symbol.
"""
import argparse
import csv
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.dirname(__file__))
import identify_libraries as il  # noqa: E402
from _common import ROOT, original_exe  # noqa: E402
from toolchain import DEFAULT_DIRECTX8_CONFIG  # noqa: E402
from pathlib import Path  # noqa: E402

LO, HI = 0x0049B940, 0x004A2120
UNMATCHED = {  # amfilter.cpp bodies that differ from the DX8.0 sample source
    0x0049DF80: "?NonDelegatingQueryInterface@CBaseFilter@@UAGJABU_GUID@@PAPAX@Z",
    0x0049E0D0: "??1CBaseFilter@@UAE@XZ",
    0x0049F220: "??1CBasePin@@UAE@XZ",
}
FIXED = {  # same body, different jump target: vtable order / GUID checked by hand
    0x0049DF40: "?AddRef@CBaseInputPin@@WIM@AGKXZ",
    0x0049DF50: "?Release@CBaseInputPin@@WIM@AGKXZ",
    0x004A10B0: "?GetPeer@CPosPassThru@@AAEJPAPAUIMediaPosition@@@Z",
    0x004A1120: "?GetPeerSeeking@CPosPassThru@@AAEJPAPAUIMediaSeeking@@@Z",
}
# 0x0049c460 (CBaseRenderer::SignalTimerFired) is also a game FUNCTION claim
# (application.cpp); 0x004a2110 is a static-initialiser jump, not library code.
SKIP = {0x0049C460, 0x004A2110}
# DECLARE_IUNKNOWN's in-line AddRef/Release: retail kept the copy emitted with
# the game's movie renderer and folded the library's into it.
EXTRA = [(0x004999C0, "?AddRef@CBaseVideoRenderer@@UAGKXZ"),
         (0x004999D0, "?Release@CBaseVideoRenderer@@UAGKXZ")]
# Referenced only by a differing body; values checked in the retail image.
EXTRA_DATA = [(0x00538278, "_IID_IPersist"), (0x00534BB8, "_IID_IAMovieSetup")]
GUID_PREFIXES = ("_IID_", "_CLSID_", "_LIBID_", "_GUID_", "_MEDIA", "_FORMAT_", "_TIME_FORMAT_")


class Image:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        pe = struct.unpack_from("<I", self.data, 0x3C)[0]
        count = struct.unpack_from("<H", self.data, pe + 6)[0]
        optional = struct.unpack_from("<H", self.data, pe + 20)[0]
        self.base = struct.unpack_from("<I", self.data, pe + 24 + 28)[0]
        self.sections = [struct.unpack_from("<8sIIII", self.data, pe + 24 + optional + i * 40)
                         for i in range(count)]

    def read(self, va, size):
        rva = va - self.base
        for _, _, start, raw_size, raw in self.sections:
            if start <= rva and rva + size <= start + raw_size:
                return self.data[raw + rva - start: raw + rva - start + size]
        return None


def coff_symbols(data):
    _, count, _, symptr, nsym, optional, _ = struct.unpack_from("<HHIIIHH", data, 0)
    sections = []
    for i in range(count):
        header = data[20 + optional + i * 40: 20 + optional + i * 40 + 40]
        raw_size, raw, relocs = struct.unpack_from("<III", header, 16)
        sections.append((raw_size, raw, relocs, struct.unpack_from("<H", header, 32)[0]))
    strings = symptr + nsym * 18
    symbols = {}
    i = 0
    while i < nsym:
        record = data[symptr + i * 18: symptr + i * 18 + 18]
        if record[:4] == bytes(4):
            offset = strings + struct.unpack_from("<I", record, 4)[0]
            name = data[offset: data.index(bytes(1), offset)].decode("latin-1")
        else:
            name = record[:8].split(bytes(1))[0].decode("latin-1")
        symbols[i] = (name, struct.unpack_from("<I", record, 8)[0], struct.unpack_from("<h", record, 12)[0],
                      struct.unpack_from("<H", record, 14)[0], record[16])
        i += 1 + record[17]
    return sections, symbols


def is_coff(data):
    return len(data) >= 20 and struct.unpack_from("<H", data, 0)[0] == 0x14C


def functions(archive):
    """(member, symbol, body, [(offset, type, target symbol)]) for every function."""
    result = []
    for member, data in il.archive_members(Path(archive)):
        if not is_coff(data):
            continue
        sections, symbols = coff_symbols(data)
        defined = [s for s in symbols.values() if 0 < s[2] <= len(sections) and s[3] & 0x20 and s[4] in (2, 3)]
        for name, value, section, _, _ in defined:
            raw_size, raw, relocs, nreloc = sections[section - 1]
            later = [s[1] for s in defined if s[2] == section and s[1] > value]
            end = min(later) if later else raw_size
            rel = []
            for r in range(nreloc):
                va, index, kind = struct.unpack_from("<IIH", data, relocs + r * 10)
                if value <= va < end:
                    rel.append((va - value, kind, symbols[index][0] if index in symbols else "?"))
            result.append((member, name, data[raw + value: raw + end], rel))
    return result


def guid_values(strmbase_lib, config_path):
    """GUID values from the built STRMBASE.lib (strmiids.lib is archived into it)
    and the dxguid/uuid archives of the DirectX configuration's library dirs."""
    libs = [Path(strmbase_lib)]
    config = json.loads(Path(config_path).read_text(encoding="utf-8"))
    for directory in config["library_dirs"]:
        for candidate in Path(directory).iterdir():
            if candidate.name.lower() in ("dxguid.lib", "uuid.lib"):
                libs.append(candidate)
    values = {}
    for lib in libs:
        for _, data in il.archive_members(lib):
            if not is_coff(data):
                continue
            sections, symbols = coff_symbols(data)
            for name, value, section, kind, storage in symbols.values():
                if 0 < section <= len(sections) and storage == 2 and not kind & 0x20 and name.startswith(GUID_PREFIXES):
                    raw = sections[section - 1][1]
                    if raw:
                        values.setdefault(name, data[raw + value: raw + value + 16])
    return values


def walk(funcs, retail):
    blob = retail.read(LO, HI - LO)
    masks = {}
    for f in funcs:
        mask = [False] * len(f[2])
        for offset, kind, _ in f[3]:
            for k in range(offset, min(offset + il.RELOC_WIDTH.get(kind, 4), len(mask))):
                mask[k] = True
        masks[id(f)] = mask

    def match_at(off):
        return [f for f in funcs if off + len(f[2]) <= len(blob)
                and all(masks[id(f)][k] or blob[off + k] == f[2][k] for k in range(len(f[2])))]

    slots, p = [], 0
    while p < len(blob):
        if blob[p] in (0x90, 0xCC) and p % 16:
            p += 1
            continue
        found = match_at(p)
        if found:
            size = max(len(f[2]) for f in found)
            slots.append([LO + p, size, [f for f in found if len(f[2]) == size]])
            p += size
        else:
            q = p + 1
            while q < len(blob) and not (q % 16 == 0 and match_at(q)):
                q += 1
            slots.append([LO + p, q - p, []])
            p = q
    return blob, slots


def disambiguate(blob, slots, retail, guids):
    def target(a, offset, kind):
        if kind == 0x14:
            return (a + offset + 4 + struct.unpack_from("<i", blob, a - LO + offset)[0]) & 0xFFFFFFFF
        return struct.unpack_from("<I", blob, a - LO + offset)[0]

    changed = True
    while changed:
        changed = False
        known = {s[2][0][1]: s[0] for s in slots if len(s[2]) == 1}
        by_address = {s[0]: s for s in slots}
        for s in slots:
            a, _, candidates = s
            if len(candidates) <= 1:
                continue
            keep = []
            for f in candidates:
                ok = not (f[1] in known and known[f[1]] != a)
                for offset, kind, symbol in f[3]:
                    if kind not in (0x06, 0x14):
                        continue
                    t = target(a, offset, kind)
                    if symbol in known and t != known[symbol]:
                        ok = False
                    if t in by_address and by_address[t][2] and symbol not in {g[1] for g in by_address[t][2]}:
                        ok = False
                    if symbol in guids and kind == 0x06 and retail.read(t, 16) not in (None, guids[symbol]):
                        ok = False
                if ok:
                    keep.append(f)
            if keep and len(keep) < len(candidates):
                s[2] = keep
                changed = True

    def class_of(name):
        m = re.match(r"\?\?(?:[0-9]|_[A-Z0-9])([^@]+)@@", name) or re.match(r"\?[^@?]+@([^@]+)@@", name)
        return m.group(1) if m else ""

    unique = [(s[0], s[2][0]) for s in slots if len(s[2]) == 1]
    names = {}
    for a, _, candidates in slots:
        if not candidates:
            continue
        context = [u for u in unique if u[0] < a][-1:] + [u for u in unique if u[0] > a][:1]

        def score(f):
            value = 0
            for _, g in context:
                value += 2 if class_of(f[1]) and class_of(f[1]) == class_of(g[1]) else 0
                value += 1 if f[0] == g[0] else 0
            return (-value, f[1])
        names[a] = sorted(candidates, key=score)[0][1]
    return names


def write_header(rows, path):
    out = ["#if 0",
           "// DirectShow base classes (STRMBASE.lib) as linked by retail: the DirectX 8.0",
           "// SDK sample samples/multimedia/directshow/baseclasses built with VC6 SP5 and the",
           "// sample's Release flags. tools/build.py builds and links the same library",
           "// (tools/strmbase.py); see docs/library-identification.md. compare.py",
           "// measures LIBRARY rows separately from the game totals.",
           "// Generated by tools/fork/strmbase_annotate.py (a relocation-masked walk of",
           "// retail 0x0049b940-0x004a2110 against the built library). Bodies that are",
           "// identical in several classes take the name of a neighbouring class;",
           "// tools/reccmp_asmcmp.py pairs them with the rebuild's folded copy.",
           ""]
    for a, name in rows:
        if a in UNMATCHED:
            out.append("// Differs from the DX8.0 sample source (see library-identification.md).")
        out += ["// LIBRARY: LEGORACERS2 0x%08x" % a, "// " + name, ""]
    out += ["// DECLARE_IUNKNOWN's in-line AddRef/Release (combase.h): retail kept the copy",
            "// emitted with the game's movie renderer and folded the library's into it."]
    for a, name in EXTRA:
        out += ["// LIBRARY: LEGORACERS2 0x%08x" % a, "// " + name, ""]
    out.append("#endif")
    Path(path).write_bytes(("\n".join(out) + "\n").encode())


def data_rows(rows, funcs, retail, build_dir):
    rebuilt = Image(build_dir / "LEGO Racers 2.exe")
    symbol_address, address_symbols = {}, {}
    for line in (build_dir / "legoracers2.map").read_text(encoding="latin-1").splitlines():
        m = re.match(r"\s+[0-9a-fA-F]{4}:[0-9a-fA-F]+\s+(\S+)\s+([0-9a-fA-F]{8})\b", line)
        if m:
            symbol_address.setdefault(m.group(1), int(m.group(2), 16))
            address_symbols.setdefault(int(m.group(2), 16), []).append(m.group(1))
    by_name = {}
    for f in funcs:
        by_name.setdefault(f[1], f)
    mapping = {}
    for a, name in rows:
        f, recomp = by_name.get(name), symbol_address.get(name)
        if a in UNMATCHED or f is None or recomp is None:
            continue
        for offset, kind, symbol in f[3]:
            if kind != 0x06:
                continue
            original, ours = retail.read(a + offset, 4), rebuilt.read(recomp + offset, 4)
            if original is None or ours is None:
                continue
            original = struct.unpack("<I", original)[0]
            if address_symbols.get(struct.unpack("<I", ours)[0]) and 0x00520000 <= original < 0x00700000:
                if mapping.setdefault(original, symbol) != symbol:
                    raise ValueError("0x%08x is both %s and %s" % (original, mapping[original], symbol))
    for a, symbol in EXTRA_DATA:
        mapping.setdefault(a, symbol)
    result = []
    for a, symbol in sorted(mapping.items()):
        if symbol.startswith("__imp_"):
            continue  # reccmp pairs imports itself
        if symbol.startswith("??_7"):
            result.append((a, "vtable", "", symbol))
        elif symbol.startswith("??_C@"):
            result.append((a, "string", "", symbol))
        elif symbol.startswith(GUID_PREFIXES):
            result.append((a, "global", "16", symbol))
        elif symbol.startswith("__real@8@"):
            result.append((a, "global", "8", symbol))
        elif not symbol.startswith("?") or "@@3" in symbol or "@@0" in symbol or "@@2" in symbol:
            result.append((a, "global", "4", symbol))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=Path(ROOT) / "build" / "msvc")
    parser.add_argument("--directx8-config", type=Path,
                        default=os.environ.get("LR2_DIRECTX8_CONFIG") or DEFAULT_DIRECTX8_CONFIG)
    args = parser.parse_args()
    build_dir = args.build_dir.resolve()
    funcs = functions(build_dir / "strmbase" / "STRMBASE.lib")
    retail = Image(original_exe())
    blob, slots = walk(funcs, retail)
    gaps = [s for s in slots if not s[2]]
    names = disambiguate(blob, slots, retail,
                         guid_values(build_dir / "strmbase" / "STRMBASE.lib", args.directx8_config))
    rows = []
    for a, _, _ in slots:
        if a in SKIP:
            continue
        name = FIXED.get(a) or UNMATCHED.get(a) or names.get(a)
        if name is None:
            raise ValueError("unexpected unmatched stretch at 0x%08x" % a)
        rows.append((a, name))
    if sorted(s[0] for s in gaps) != sorted(UNMATCHED):
        raise ValueError("unmatched stretches changed: %s" % ", ".join("0x%08x" % s[0] for s in gaps))
    all_names = [n for _, n in rows + EXTRA]
    duplicates = {n for n in all_names if all_names.count(n) > 1}
    if duplicates:
        raise ValueError("names assigned twice: %s" % ", ".join(sorted(duplicates)))
    write_header(rows, Path(ROOT) / "LEGO Racers 2" / "library_strmbase.h")
    data = data_rows(rows, funcs, retail, build_dir)
    with open(Path(ROOT) / "reccmp" / "strmbase-data.csv", "w", newline="\n") as out:
        out.write("# Data of the DirectShow base classes (DirectX 8.0 SDK sample, tools/strmbase.py)\n"
                  "# referenced by the LIBRARY functions of library_strmbase.h: retail address and\n"
                  "# the rebuild's symbol at the same relocation. Generated by\n"
                  "# tools/fork/strmbase_annotate.py; see docs/library-identification.md.\n")
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(["address", "type", "size", "symbol"])
        for a, kind, size, symbol in data:
            writer.writerow(["%08x" % a, kind, size, symbol])
    print("%d LIBRARY markers (%d differing), %d data rows" % (len(rows) + len(EXTRA), len(UNMATCHED), len(data)))


if __name__ == "__main__":
    main()
