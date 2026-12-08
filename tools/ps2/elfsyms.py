# Part of the PS2 symbol name-map pipeline; see docs/ps2-symbols.md.
"""Minimal ELF32 little-endian reader: symbol table and section-backed reads.
Replaces `readelf -s`, which is not available on every host."""
import struct

STT = {0: 'NOTYPE', 1: 'OBJECT', 2: 'FUNC', 3: 'SECTION', 4: 'FILE'}


class Elf:
    def __init__(self, path):
        self.data = d = open(path, 'rb').read()
        assert d[:4] == b'\x7fELF' and d[4] == 1 and d[5] == 1, 'expected ELF32 LE'
        shoff = struct.unpack_from('<I', d, 0x20)[0]
        shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
        self.sections = []
        for i in range(shnum):
            name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack_from(
                '<IIIIIIIIII', d, shoff + i * shentsize)
            self.sections.append(dict(name=name, type=typ, flags=flags, addr=addr, off=off,
                                      size=size, link=link, entsize=entsize))
        shs = self.sections[shstrndx]
        for s in self.sections:
            s['name'] = self._str(shs['off'], s['name'])

    def _str(self, base, off):
        e = self.data.index(b'\0', base + off)
        return self.data[base + off:e].decode('latin1')

    def symbols(self):
        """Yield (value, size, type, bind, shndx, name) in symbol-table order."""
        for s in self.sections:
            if s['type'] != 2:  # SHT_SYMTAB
                continue
            strtab = self.sections[s['link']]
            for k in range(s['size'] // 16):
                name, value, size, info, other, shndx = struct.unpack_from(
                    '<IIIBBH', self.data, s['off'] + k * 16)
                yield (value, size, STT.get(info & 15, str(info & 15)), info >> 4, shndx,
                       self._str(strtab['off'], name))

    def read(self, addr, n):
        """Bytes at a virtual address from a PROGBITS section, or None."""
        for s in self.sections:
            if s['type'] == 1 and s['addr'] <= addr and addr + n <= s['addr'] + s['size']:
                o = s['off'] + addr - s['addr']
                return self.data[o:o + n]
        return None
