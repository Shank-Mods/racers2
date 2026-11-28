"""Disassemble one function of the original executable with names attached.

    python tools/fork/disasm.py 0x00411670 [more addresses...] [--bytes]

The function ends at the next entry in reccmp/function-inventory.csv (or at the
size in function-sizes.csv when one is recorded). Call and jump targets are
labelled with the repository's current name (from the last compare.py report),
the PS2 symbol suggestion, and import names. Immediates and displacements that
point at printable strings or floats in the image are shown too.

Reads the configured original; nothing is executed.
"""
import bisect
import csv
import os
import struct
import sys

import capstone
from capstone import x86_const as x86

import _common


class Image:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()
        pe = struct.unpack_from("<I", self.data, 0x3C)[0]
        count = struct.unpack_from("<H", self.data, pe + 6)[0]
        optional_size = struct.unpack_from("<H", self.data, pe + 20)[0]
        optional = pe + 24
        self.base = struct.unpack_from("<I", self.data, optional + 28)[0]
        self.import_rva = struct.unpack_from("<I", self.data, optional + 96 + 8)[0]
        self.sections = []
        table = optional + optional_size
        for index in range(count):
            entry = table + index * 40
            name = self.data[entry : entry + 8].rstrip(b"\0").decode("ascii", "replace")
            vsize, rva, rsize, raw = struct.unpack_from("<IIII", self.data, entry + 8)
            self.sections.append((name, self.base + rva, max(vsize, rsize), raw, rsize))

    def section(self, va):
        for name, start, size, raw, rsize in self.sections:
            if start <= va < start + size:
                return name, start, raw, rsize
        return None

    def read(self, va, length):
        found = self.section(va)
        if found is None:
            return None
        _, start, raw, rsize = found
        offset = va - start
        if offset >= rsize:
            return b"\0" * length
        return self.data[raw + offset : raw + min(offset + length, rsize)]

    def cstring(self, va, limit=96):
        blob = self.read(va, limit)
        if not blob:
            return None
        end = blob.find(b"\0")
        text = blob if end < 0 else blob[:end]
        if len(text) < 3 or any(c < 0x20 or c > 0x7E for c in text):
            return None
        return text.decode("ascii")

    def imports(self):
        names = {}
        if not self.import_rva:
            return names
        descriptor = self.base + self.import_rva
        while True:
            blob = self.read(descriptor, 20)
            if not blob or len(blob) < 20:
                break
            lookup, _, _, name_rva, iat = struct.unpack("<IIIII", blob)
            if not name_rva:
                break
            dll = self.cstring(self.base + name_rva) or "?"
            thunks = self.base + (lookup or iat)
            slot = self.base + iat
            while True:
                value = struct.unpack("<I", self.read(thunks, 4))[0]
                if not value:
                    break
                if value & 0x80000000:
                    label = "%s!#%d" % (dll, value & 0xFFFF)
                else:
                    label = "%s!%s" % (dll, self.cstring(self.base + value + 2) or "?")
                names[slot] = label
                thunks += 4
                slot += 4
            descriptor += 20
        return names


def load_names():
    names = {}
    with open(os.path.join(_common.RECCMP, "function-inventory.csv"), newline="") as f:
        inventory = [(int(row["address"], 16), row["name"]) for row in csv.DictReader(f)]
    for address, name in inventory:
        names[address] = name
    try:
        for address, entry in _common.report().items():
            if entry.get("name"):
                names[address] = entry["name"]
    except OSError:
        pass
    ps2 = {}
    with open(_common.NAME_MAP, newline="") as f:
        for row in csv.DictReader(f):
            ps2[int(row["pc_address"], 16)] = "%s [%s]" % (row["ps2_name"], row["confidence"])
    sizes = {}
    with open(os.path.join(_common.RECCMP, "function-sizes.csv"), newline="") as f:
        for row in csv.DictReader(f):
            if row["type"] == "function":
                sizes[int(row["address"], 16)] = int(row["size"])
    return [address for address, _ in inventory], names, ps2, sizes


def describe(image, names, ps2, imports, value):
    if value in imports:
        return imports[value]
    parts = []
    if value in names:
        parts.append(names[value])
    if value in ps2:
        parts.append("PS2 " + ps2[value])
    if parts:
        return " | ".join(parts)
    found = image.section(value)
    if found is None:
        return None
    text = image.cstring(value)
    if text is not None:
        return '"%s"' % text
    if found[0] in (".rdata", ".data"):
        blob = image.read(value, 4)
        if blob and len(blob) == 4:
            number = struct.unpack("<f", blob)[0]
            word = struct.unpack("<I", blob)[0]
            if word and 1e-6 < abs(number) < 1e9:
                return "%s:%08x (float %g)" % (found[0], word, number)
        return found[0]
    return None


def disassemble(image, starts, names, ps2, sizes, imports, address, show_bytes):
    index = bisect.bisect_right(starts, address)
    end = address + sizes[address] if address in sizes else (starts[index] if index < len(starts) else address + 0x400)
    code = image.read(address, end - address)
    engine = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    engine.detail = True
    title = names.get(address, "?")
    if address in ps2:
        title += " | PS2 " + ps2[address]
    print("; %08x %s (%d bytes%s)" % (address, title, end - address, "" if address in sizes else ", to next entry"))
    for ins in engine.disasm(code, address):
        notes = []
        for operand in ins.operands:
            values = []
            if operand.type == x86.X86_OP_IMM:
                values.append(operand.imm & 0xFFFFFFFF)
            elif operand.type == x86.X86_OP_MEM and operand.mem.disp:
                values.append(operand.mem.disp & 0xFFFFFFFF)
            for value in values:
                if address <= value < end:
                    continue
                note = describe(image, names, ps2, imports, value)
                if note and note not in notes:
                    notes.append(note)
        raw = (ins.bytes.hex() + " " * 24)[:24] + " " if show_bytes else ""
        line = "%08x  %s%-7s %s" % (ins.address, raw, ins.mnemonic, ins.op_str)
        print(line + ("    ; " + " ; ".join(notes) if notes else ""))
    print()


def main():
    arguments = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not arguments:
        sys.exit(__doc__)
    image = Image(_common.original_exe())
    starts, names, ps2, sizes = load_names()
    imports = image.imports()
    for argument in arguments:
        disassemble(image, starts, names, ps2, sizes, imports, int(argument, 16), "--bytes" in sys.argv)


if __name__ == "__main__":
    main()
