"""Score one function's code from a freshly compiled .obj against the original.

The baseline is this checkout's last full build (build/msvc: exe, pdb, map and
the compare.py report). reccmp's own comparison database is loaded once from
it, exactly as tools/compare.py does (with the repository's patches from
tools/reccmp_asmcmp.py). A candidate function is taken from the new object,
its relocations are resolved to the addresses the same symbols have in the
baseline executable, and the bytes are placed at the function's baseline
address. reccmp's sanitizer and diff then score them like the full build's
function would be scored: calls and data references compare by name.
"""
import bisect
import os
import re
import struct
import sys
from pathlib import Path

import coff
import config

_MAP_LINE = re.compile(r"^\s*([0-9a-fA-F]{4}):([0-9a-fA-F]{8})\s+(\S+)\s+([0-9a-fA-F]{8})\s+(f\s+)?(i\s+)?(\S+)\s*$")


class LinkMap:
    def __init__(self, path):
        self.publics = {}
        self.statics = {}
        self.static_names = {}
        self.by_addr = {}
        in_statics = False
        with open(path, encoding="latin-1") as f:
            for line in f:
                if line.strip() == "Static symbols":
                    in_statics = True
                    continue
                m = _MAP_LINE.match(line)
                if not m:
                    continue
                name, addr, obj = m.group(3), int(m.group(4), 16), m.group(7)
                if addr == 0:
                    continue
                obj = obj.split(":")[-1].lower()
                if in_statics:
                    self.statics[(name, obj)] = addr
                    self.static_names.setdefault(name, set()).add(addr)
                    self.publics.setdefault(name, addr)
                else:
                    self.publics[name] = addr
                self.by_addr.setdefault(addr, []).append((name, obj, bool(m.group(5))))

    def lookup(self, name, obj):
        addr = self.statics.get((name, obj))
        if addr is None:
            addr = self.publics.get(name)
        return addr


class Baseline:
    """Everything that does not change between attempts."""

    def __init__(self, build_dir=config.BUILD_DIR, load_reccmp=True):
        import json

        self.build_dir = build_dir
        self.map = LinkMap(os.path.join(build_dir, "legoracers2.map"))
        with open(os.path.join(build_dir, "reports", "LEGORACERS2.json")) as f:
            self.report = {int(e["address"], 16): e for e in json.load(f)["data"]}
        exe = Path(build_dir, "LEGO Racers 2.exe").read_bytes()
        self.exe = exe
        self._exe_sections = self._pe_sections(exe)
        self.compare = self._load_compare() if load_reccmp else None
        self._index_statics()
        self._orig_cache = {}
        self._sec_cache = {}
        self._fake = 0x7F000000

    @staticmethod
    def _pe_sections(data):
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        count = struct.unpack_from("<H", data, pe + 6)[0]
        opt_size = struct.unpack_from("<H", data, pe + 20)[0]
        base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
        out = []
        for i in range(count):
            o = pe + 24 + opt_size + i * 40
            name = data[o:o + 8].rstrip(b"\0").decode("latin1")
            vsize, va, raw_size, raw_ptr = struct.unpack_from("<IIII", data, o + 8)
            out.append((name, base + va, data[raw_ptr:raw_ptr + min(raw_size, vsize)]))
        return out

    def _load_compare(self):
        tools = os.path.join(config.ROOT, "tools")
        if tools not in sys.path:
            sys.path.insert(0, tools)
        import logging

        logging.disable(logging.CRITICAL)
        old = os.getcwd()
        os.chdir(self.build_dir)
        try:
            import reccmp_asmcmp  # noqa: F401  (patches reccmp.compare.core like compare.py)
            from reccmp.compare import Compare
            from reccmp.project.detect import RecCmpProject

            project = RecCmpProject.from_directory(Path(self.build_dir))
            target = project.get("LEGORACERS2")
            return Compare.from_target(target)
        finally:
            os.chdir(old)

    def _index_statics(self):
        """Static variables by name (PDB S_LDATA32) and module ranges (section contributions)."""
        self.static_vars = {}
        self.contribs = []
        if self.compare is None:
            return
        parser = self.compare.cvdump_analysis.parser
        image = self.compare.recomp_bin
        for g in parser.globals:
            try:
                addr = image.get_abs_addr(g.section, g.offset)
            except Exception:
                continue
            self.static_vars.setdefault(g.name, []).append(addr)
        for c in parser.sizerefs:
            try:
                start = image.get_abs_addr(c.section, c.offset)
            except Exception:
                continue
            self.contribs.append((start, start + c.size, c.module))
        self.contribs.sort()
        self._contrib_starts = [c[0] for c in self.contribs]

    def module_of(self, addr):
        i = bisect.bisect_right(self._contrib_starts, addr) - 1
        if i >= 0 and self.contribs[i][0] <= addr < self.contribs[i][1]:
            return self.contribs[i][2]
        return None

    def static_var(self, name, recomp_addr):
        """Address of a file-static variable `name` of the module holding recomp_addr."""
        plain = name[1:] if name.startswith("_") else name
        cands = self.static_vars.get(plain) or self.static_vars.get(name) or []
        if len(cands) == 1:
            return cands[0]
        module = self.module_of(recomp_addr)
        mine = [a for a in cands if self.module_of(a) == module]
        return mine[0] if len(mine) == 1 else None

    # ---- function lookup -------------------------------------------------

    def function_symbol(self, orig_addr):
        """(mangled symbol, object name, recomp address) of a reported function."""
        entry = self.report.get(orig_addr)
        if entry is None or "recomp" not in entry:
            return None
        recomp = int(entry["recomp"], 16)
        cands = [c for c in self.map.by_addr.get(recomp, []) if c[2]]
        if not cands:
            return None
        name, obj, _ = cands[0]
        return name, obj, recomp

    # ---- relocation resolution ------------------------------------------

    def _fake_addr(self):
        self._fake += 0x100
        return self._fake

    def find_data(self, blob):
        """Address of the first 4-aligned copy of `blob` in the rebuilt data sections."""
        for name, va, data in self._exe_sections:
            if name in (".text",):
                continue
            pos = data.find(blob)
            while pos >= 0:
                if pos % 4 == 0:
                    return va + pos
                pos = data.find(blob, pos + 1)
        return None

    def baseline_sections(self, objname, recomp_addr):
        """(baseline CoffObject, {section number: exe address}) for one object.

        The object's sections are paired with its module's section
        contributions in the PDB, in order, by kind (code/data) and size.
        """
        key = objname
        if key in self._sec_cache:
            return self._sec_cache[key]
        result = (None, {})
        path = baseline_obj_path(objname, self.build_dir)
        module = self.module_of(recomp_addr)
        if path and module is not None:
            bobj = coff.CoffObject.load(path)
            contribs = [c for c in self.contribs if c[2] == module]
            used = set()
            addrs = {}
            for num in sorted(bobj.sections):
                sec = bobj.sections[num]
                if sec.name.startswith((".debug", ".drectve")) or not sec.data:
                    continue
                code = sec.name.startswith(".text")
                for i, (start, end, _) in enumerate(contribs):
                    if i in used or end - start != len(sec.data):
                        continue
                    if self._is_code(start) != code:
                        continue
                    used.add(i)
                    addrs[num] = start
                    break
            result = (bobj, addrs)
        self._sec_cache[key] = result
        return result

    def _is_code(self, addr):
        for name, va, data in self._exe_sections:
            if va <= addr < va + max(len(data), 1):
                return name == ".text"
        return False

    def resolve(self, obj, objname, sym, addend, func_section, func_start, recomp_addr):
        """Absolute address that `sym + addend` would have in the baseline executable."""
        if sym.section == func_section:
            return recomp_addr + sym.value + addend - func_start
        section_symbol = (sym.storage == 3 and sym.value == 0 and sym.section > 0 and
                          obj.sections[sym.section].name == sym.name)
        if not section_symbol and not sym.name.startswith("$SG"):
            if sym.storage == 3:  # file-static: never another object's symbol
                addr = self.map.statics.get((sym.name, objname))
                if addr is None and len(self.map.static_names.get(sym.name, ())) == 1:
                    addr = next(iter(self.map.static_names[sym.name]))  # folded by /OPT:ICF
                if addr is None:
                    bobj, addrs = self.baseline_sections(objname, recomp_addr)
                    bsym = bobj.by_name.get(sym.name) if bobj else None
                    if bsym is not None and bsym.section in addrs:
                        addr = addrs[bsym.section] + bsym.value
            else:
                addr = self.map.lookup(sym.name, objname)
            if addr is not None:
                return addr + addend
        if sym.section > 0:
            sec = obj.sections[sym.section]
            offset = sym.value + addend
            if sec.name.startswith((".data", ".rdata")) and offset < len(sec.data):
                blob = obj.string_at(sym.section, offset) + bytes(1)
                bobj, addrs = self.baseline_sections(objname, recomp_addr)
                if bobj:
                    for num, base in addrs.items():
                        bsec = bobj.sections[num]
                        if bsec.name != sec.name:
                            continue
                        pos = bsec.data.find(blob)
                        while pos >= 0 and pos % 4:
                            pos = bsec.data.find(blob, pos + 1)
                        if pos >= 0:
                            return base + pos
                if len(blob) > 1:
                    addr = self.find_data(blob)
                    if addr is not None:
                        return addr
        return self._fake_addr() + addend

    def extract(self, obj_path, symbol, objname, recomp_addr):
        """The function's linked bytes at recomp_addr, or None if the symbol is missing."""
        obj = coff.CoffObject.load(obj_path)
        fsym = obj.by_name.get(symbol)
        if fsym is None or fsym.section <= 0:
            return None
        sec = obj.sections[fsym.section]
        start = fsym.value
        length = obj.function_lengths().get(symbol, len(sec.data) - start)
        code = bytearray(sec.data[start:start + length])
        for off, idx, kind in sec.relocs:
            if not start <= off < start + length or off + 4 > start + length:
                continue
            rel = off - start
            addend = struct.unpack_from("<i", code, rel)[0]
            target = obj.symbols[idx]
            if kind == coff.IMAGE_REL_I386_DIR32:
                value = self.resolve(obj, objname, target, addend, fsym.section, start, recomp_addr)
            elif kind == coff.IMAGE_REL_I386_REL32:
                value = self.resolve(obj, objname, target, addend, fsym.section, start, recomp_addr)
                value -= recomp_addr + rel + 4
            else:
                continue
            struct.pack_into("<I", code, rel, value & 0xFFFFFFFF)
        return bytes(code)

    # ---- scoring ---------------------------------------------------------

    def score(self, orig_addr, recomp_addr, code, want_diff=False):
        """reccmp's match ratio (0..1) for `code` placed at recomp_addr."""
        from reccmp.types import ImageId

        db = self.compare._db
        fc = self.compare.function_comparator
        match = db.get_one_match(orig_addr)
        if match is None:
            raise KeyError("no reccmp match for 0x%08x" % orig_addr)
        orig_size = match.size(ImageId.ORIG)
        if orig_size is None:
            orig_max = match.max_size(ImageId.ORIG)
            orig_size = min(orig_max, len(code)) if orig_max is not None else len(code)
        key = (orig_addr, orig_size)
        orig = self._orig_cache.get(key)
        if orig is None:
            raw = fc.orig_bin.read(orig_addr, orig_size)
            orig = self._orig_cache[key] = fc.orig_sanitize.parse_asm(raw, orig_addr)
        recomp = fc.recomp_sanitize.parse_asm(code, recomp_addr)
        result = fc._compare_function_assembly(orig, recomp, [])
        if want_diff:
            return result.match_ratio, result
        return result.match_ratio

    def score_obj(self, obj_path, orig_addr, want_diff=False):
        info = self.function_symbol(orig_addr)
        if info is None:
            raise KeyError("0x%08x has no rebuilt symbol" % orig_addr)
        symbol, objname, recomp = info
        code = self.extract(obj_path, symbol, objname, recomp)
        if code is None:
            return None
        return self.score(orig_addr, recomp, code, want_diff)


def baseline_obj_path(objname, build_dir=config.BUILD_DIR):
    """build/msvc/obj/<source path>.obj for a link-map object name."""
    for dp, _, files in os.walk(os.path.join(build_dir, "obj")):
        for fn in files:
            if fn.lower() == objname:
                return os.path.join(dp, fn)
    return None
