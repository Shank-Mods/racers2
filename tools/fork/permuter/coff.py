"""Minimal COFF object reader for VC6 objects (sections, symbols, relocations,
and the function lengths recorded in the CodeView .debug$S section)."""
import struct

IMAGE_REL_I386_DIR32 = 0x06
IMAGE_REL_I386_DIR32NB = 0x07
IMAGE_REL_I386_SECTION = 0x0A
IMAGE_REL_I386_SECREL = 0x0B
IMAGE_REL_I386_REL32 = 0x14

# CodeView symbol records (CV 5, 32-bit type indices) emitted by VC6 /Z7.
S_LPROC32_ST = 0x100A
S_GPROC32_ST = 0x100B
S_LPROC32_OLD = 0x0204
S_GPROC32_OLD = 0x0205


class Section:
    __slots__ = ("number", "name", "data", "relocs", "flags")

    def __init__(self, number, name, data, relocs, flags):
        self.number = number
        self.name = name
        self.data = data
        self.relocs = relocs  # list of (offset, symbol index, type)
        self.flags = flags


class Symbol:
    __slots__ = ("index", "name", "value", "section", "type", "storage")

    def __init__(self, index, name, value, section, type_, storage):
        self.index = index
        self.name = name
        self.value = value
        self.section = section
        self.type = type_
        self.storage = storage

    @property
    def is_function(self):
        return (self.type >> 4) == 2


class CoffObject:
    def __init__(self, data):
        self.raw = data
        _, count, _, sym_ptr, sym_count, opt_size, _ = struct.unpack_from("<HHIIIHH", data, 0)
        strings = sym_ptr + sym_count * 18

        def name_at(raw):
            if raw[:4] == b"\0\0\0\0":
                off = strings + struct.unpack_from("<I", raw, 4)[0]
                return data[off:data.index(b"\0", off)].decode("latin1")
            return raw.rstrip(b"\0").decode("latin1")

        self.symbols = {}
        i = 0
        while i < sym_count:
            raw = data[sym_ptr + i * 18:sym_ptr + i * 18 + 18]
            value, section, type_, storage, aux = struct.unpack_from("<IhHBB", raw, 8)
            self.symbols[i] = Symbol(i, name_at(raw[:8]), value, section, type_, storage)
            i += 1 + aux
        self.sections = {}
        for n in range(count):
            off = 20 + opt_size + n * 40
            name = name_at(data[off:off + 8])
            if name.startswith("/"):
                s = strings + int(name[1:])
                name = data[s:data.index(b"\0", s)].decode("latin1")
            _, _, raw_size, raw_ptr, reloc_ptr, _, reloc_count, _, flags = struct.unpack_from(
                "<IIIIIIHHI", data, off + 8)
            content = data[raw_ptr:raw_ptr + raw_size] if raw_ptr else bytes(raw_size)
            relocs = [struct.unpack_from("<IIH", data, reloc_ptr + r * 10) for r in range(reloc_count)]
            self.sections[n + 1] = Section(n + 1, name, content, relocs, flags)
        self.by_name = {}
        for sym in self.symbols.values():
            if sym.section > 0:
                self.by_name.setdefault(sym.name, sym)
        self._lengths = None

    @classmethod
    def load(cls, path):
        with open(path, "rb") as f:
            return cls(f.read())

    def function_lengths(self):
        """{symbol name: code length} from the CodeView procedure records."""
        if self._lengths is not None:
            return self._lengths
        lengths = {}
        for sec in self.sections.values():
            if sec.name != ".debug$S":
                continue
            relocs = {off: idx for off, idx, kind in sec.relocs if kind == IMAGE_REL_I386_SECREL}
            d = sec.data
            q = 4 if len(d) >= 4 and struct.unpack_from("<I", d, 0)[0] in (1, 2, 4) else 0
            while q + 4 <= len(d):
                ln, ty = struct.unpack_from("<HH", d, q)
                if ty in (S_GPROC32_ST, S_LPROC32_ST):
                    length = struct.unpack_from("<I", d, q + 16)[0]
                    off_field = q + 32
                    idx = relocs.get(off_field)
                    if idx is not None:
                        lengths[self.symbols[idx].name] = length
                elif ty in (S_GPROC32_OLD, S_LPROC32_OLD):
                    length = struct.unpack_from("<I", d, q + 16)[0]
                    idx = relocs.get(q + 28)
                    if idx is not None:
                        lengths[self.symbols[idx].name] = length
                q += ln + 2
        self._lengths = lengths
        return lengths

    def string_at(self, section, offset):
        d = self.sections[section].data
        end = d.find(b"\0", offset)
        return d[offset:end if end >= 0 else len(d)]
