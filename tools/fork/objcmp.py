"""Compare the generated code of two builds, object by object.

    python tools/fork/objcmp.py <obj dir A> <obj dir B> [-v]

Use it to show that a source change (comments, headers, #if branches that
VC6 does not take) leaves VC6's output alone: save build/msvc/obj before the
change, build again, and compare. The linked executable cannot be compared
directly because two builds of the same source are not byte-identical (the
linker's data layout varies a little).

Compares every non-debug section of each COFF object: its bytes, and its
relocations by target symbol name. Ignored, because they change between any
two compiles of the same source: debug sections (line numbers), VC6's
numbered labels ($L1234, switch-table names) and the per-compile number in
anonymous-namespace names. Uninitialised data (.bss) sizes also vary between
builds of identical source (seen in cardisplay.obj and joystickperiodic.obj),
so .bss is compared by name only and reported separately.
Exit code 1 when any object's code or initialised data differs.
"""
import pathlib
import re
import struct
import sys


def normalize(name):
    name = re.sub(r"\$(\w*?)\$?\d+$", r"$\g<1>#", name)
    name = re.sub(r"\$L\d+", "$L", name)
    return re.sub(r"\?%[^@]*?\d+@", "?%#@", name)


def load(path):
    data = path.read_bytes()
    _, section_count, _, symbol_pointer, symbol_count, optional_size, _ = struct.unpack_from("<HHIIIHH", data, 0)
    strings = symbol_pointer + symbol_count * 18

    def name_at(raw):
        if raw[:4] == b"\0\0\0\0":
            offset = strings + struct.unpack_from("<I", raw, 4)[0]
            return data[offset:data.index(b"\0", offset)].decode("latin1")
        return raw.rstrip(b"\0").decode("latin1")

    symbols = {}
    index = 0
    while index < symbol_count:
        raw = data[symbol_pointer + index * 18:symbol_pointer + index * 18 + 18]
        symbols[index] = name_at(raw[:8])
        index += 1 + raw[17]
    sections, bss = [], []
    for number in range(section_count):
        offset = 20 + optional_size + number * 40
        name = name_at(data[offset:offset + 8])
        if name.startswith("/"):
            start = strings + int(name[1:])
            name = data[start:data.index(b"\0", start)].decode("latin1")
        _, _, raw_size, raw_pointer, reloc_pointer, _, reloc_count, _, flags = struct.unpack_from(
            "<IIIIIIHHI", data, offset + 8)
        if name.startswith(".debug"):
            continue
        if not raw_pointer and name.startswith(".bss"):
            bss.append((name, raw_size))
            continue
        content = data[raw_pointer:raw_pointer + raw_size] if raw_pointer else b""
        relocations = []
        for r in range(reloc_count):
            address, symbol, kind = struct.unpack_from("<IIH", data, reloc_pointer + r * 10)
            relocations.append((address, normalize(symbols[symbol]), kind))
        sections.append((name, flags, content, tuple(relocations)))
    return sections, bss


def main():
    first, second = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    verbose = "-v" in sys.argv[3:]
    different = bss_only = count = 0
    for path in sorted(first.rglob("*.obj")):
        other = second / path.relative_to(first)
        count += 1
        if not other.exists():
            print("missing", other)
            different += 1
            continue
        (sections_a, bss_a), (sections_b, bss_b) = load(path), load(other)
        if sections_a != sections_b:
            different += 1
            print("DIFFERENT", path.relative_to(first))
            if verbose:
                for a, b in zip(sections_a, sections_b):
                    if a != b:
                        print("  ", a[0], "bytes", len(a[2]), len(b[2]), "same" if a[2] == b[2] else "differ")
        elif bss_a != bss_b:
            bss_only += 1
            print("bss size only", path.relative_to(first), bss_a, bss_b)
    print(f"{count} objects: {different} with different code or data, {bss_only} with different .bss sizes only")
    return 1 if different else 0


if __name__ == "__main__":
    sys.exit(main())
