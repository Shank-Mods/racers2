# Part of the PS2 symbol name-map pipeline; see docs/ps2-symbols.md.
"""Extend the constant/call-graph pairs from namematch.py with structural evidence.

Usage: structmatch.py <ps2_elf> <pc_exe> <function-inventory.csv> <matches.json> <out.json>

Stages, iterated until nothing changes:
  vtable     PS2 `__vt__` tables give each class's virtual slots in declaration
             order. PC tables are the .rdata runs of function pointers that code
             stores into objects. A PS2/PC table pair is anchored by slots whose
             functions are already paired; every slot of an anchored table then
             votes, and a slot pair is kept only when all votes agree both ways
             (so functions folded or shared on one side are skipped).
  objsize    GetObjectSize returns the same constant on both platforms for many
             classes; a matching size counts as one more agreeing slot.
  gap        Functions of one source file are contiguous and in the same order on
             both platforms. Between two pairs that are consecutive on both sides,
             equal-length runs of unpaired functions are paired in order.
  callgraph  namematch.py's propagation rule, re-run with the new anchors, plus
             ordered alignment of call sequences when both sides call the same
             number of distinct functions.
  globals    Global objects referenced by paired functions are mapped
             (PS2 symbol -> PC address); unpaired functions sharing a rare mapped
             global and agreeing on class neighbourhood are paired.

Pairs that contradict a vtable slot vote are reported and dropped if they were
weak (call-graph, single vote).
"""
import bisect
import collections
import csv
import json
import os
import struct
import sys

import capstone
from capstone import x86 as cx

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from elfsyms import Elf  # noqa: E402
from mwdemangle import parse_class, split  # noqa: E402

LIB = lambda n: not n.startswith(('__ct__', '__dt__')) and (n.startswith(('sce', '_', 'Sce')) or (n.islower() and '__' not in n))


# ---------------------------------------------------------------- PS2 side
class Ps2:
    def __init__(self, path):
        self.elf = e = Elf(path)
        syms = list(e.symbols())
        self.func = {}
        for a, n, t, b, sh, nm in syms:
            if t == 'FUNC' and nm and n > 0:
                self.func[a] = (nm, n)
        self.order = sorted(self.func)
        self.objects = sorted((a, n, nm) for a, n, t, b, sh, nm in syms if t == 'OBJECT' and nm and n > 0)
        self.obj_starts = [a for a, n, nm in self.objects]
        self.gp = next(a for a, n, t, b, sh, nm in syms if nm == '_gp')
        self.vtables = {}
        for a, n, nm in self.objects:
            if nm.startswith('__vt__'):
                words = struct.unpack('<%dI' % (n // 4), e.read(a, n))[2:]
                self.vtables[nm[6:]] = [w if w in self.func else None for w in words]
        self.vt_addr = {a: nm[6:] for a, n, nm in self.objects if nm.startswith('__vt__')}
        self._decode()
        # classes whose vtable each function stores (constructors, destructors), in order
        self.vtrefs = {a: [self.vt_addr[o] for o in d if o in self.vt_addr] for a, d in self.data.items()}

    def obj_at(self, addr):
        i = bisect.bisect_right(self.obj_starts, addr) - 1
        if i >= 0:
            a, n, nm = self.objects[i]
            if a <= addr < a + n:
                return a
        return None

    def _decode(self):
        """Ordered calls and data references (absolute or $gp-relative)."""
        LOADSTORE = {0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x37, 0x1e, 0x28, 0x29, 0x2b, 0x3f, 0x1f, 0x31, 0x39}
        self.calls = {}
        self.data = {}
        self.retconst = {}
        for a, (nm, n) in self.func.items():
            code = self.elf.read(a, n)
            if code is None:
                continue
            hi = {}
            calls = []
            data = []
            for k in range(0, len(code) - 3, 4):
                w = struct.unpack_from('<I', code, k)[0]
                op = w >> 26
                rs = (w >> 21) & 31
                rt = (w >> 16) & 31
                imm = w & 0xffff
                simm = imm - 0x10000 if imm & 0x8000 else imm
                if op == 0x0f:
                    hi[rt] = imm << 16
                    continue
                if op == 0x03:
                    calls.append(((a + k) & 0xf0000000) | ((w & 0x3ffffff) << 2))
                    continue
                tgt = None
                if rs == 28 and (op in LOADSTORE or op in (0x09, 0x19)):
                    tgt = (self.gp + simm) & 0xffffffff
                    if op in (0x09, 0x19):
                        hi[rt] = tgt
                    elif op in (0x23, 0x37, 0x20, 0x21, 0x24, 0x25, 0x27, 0x1e):
                        hi.pop(rt, None)
                elif op in (0x09, 0x19) and rs in hi:
                    tgt = (hi[rs] + simm) & 0xffffffff
                    hi[rt] = tgt
                elif op == 0x0d and rs in hi:
                    tgt = hi[rs] | imm
                    hi[rt] = tgt
                elif op in LOADSTORE and rs in hi:
                    tgt = (hi[rs] + simm) & 0xffffffff
                    if op in (0x23, 0x37, 0x20, 0x21, 0x24, 0x25, 0x27, 0x1e):
                        hi.pop(rt, None)
                else:
                    if op == 0:
                        hi.pop((w >> 11) & 31, None)
                    elif op not in (0x04, 0x05, 0x01, 0x02, 0x2b, 0x28, 0x29, 0x3f, 0x1f, 0x39, 0x14, 0x15,
                                    0x06, 0x07, 0x16, 0x17, 0x11):
                        hi.pop(rt, None)
                if tgt is not None:
                    o = self.obj_at(tgt)
                    if o is not None:
                        data.append(o)
            self.calls[a] = calls
            self.data[a] = data
            # GetObjectSize-style leaf: "jr ra; addiu v0, zero, imm" (or ori)
            if n <= 16:
                for k in range(0, len(code) - 3, 4):
                    w = struct.unpack_from('<I', code, k)[0]
                    if (w >> 26) in (0x09, 0x0d) and ((w >> 21) & 31) == 0 and ((w >> 16) & 31) == 2:
                        self.retconst[a] = w & 0xffff


def cstr(get, a, maxlen=512):
    s = bytearray()
    for k in range(maxlen):
        c = get(a + k, 1)
        if not c:
            return None
        if c == b'\0':
            break
        s += c
    else:
        return None
    if len(s) < 4 or not all(32 <= b < 127 or b in (9, 10, 13) for b in s) or sum(chr(b).isalpha() for b in s) < 3:
        return None
    return s.decode('latin1')


# ---------------------------------------------------------------- PC side
class Pc:
    TEXT_END = 0x52ea08
    GAME_END = 0x519e00

    def __init__(self, path, invcsv):
        P = self.P = open(path, 'rb').read()
        pe = struct.unpack_from('<I', P, 0x3c)[0]
        opt = pe + 24
        self.base = struct.unpack_from('<I', P, opt + 28)[0]
        ns = struct.unpack_from('<H', P, pe + 6)[0]
        so = opt + struct.unpack_from('<H', P, pe + 20)[0]
        self.secs = [struct.unpack_from('<8sIIII', P, so + 40 * i) for i in range(ns)]
        rows = list(csv.DictReader(open(invcsv)))
        inv = sorted((int(r['address'], 16), r['thunk'] == 'true', r['name']) for r in rows)
        self.thunk = {}
        for a, th, nm in inv:
            if th and nm.startswith('thunk_FUN_'):
                self.thunk[a] = int(nm[10:], 16)
        self.isthunk = {a for a, th, nm in inv if th}
        self.inventory = [a for a, th, nm in inv]
        self.inventory_set = set(self.inventory)
        # Pass 1 on the inventory; pass 2 adds the function starts it misses
        # (direct call targets and vtable slots), which otherwise merge into
        # the preceding entry and lend it their strings.
        self._layout(self.inventory)
        self._decode()
        self._vtables()
        found = set(self.extra)
        for b, cs in self.calls.items():
            found.update(c for c in cs if 0x401000 <= c < self.GAME_END and c not in self.size)
        found |= self._tails()
        self.added_starts = found
        self._layout(sorted(set(self.inventory) | found))
        self._decode()
        self._vtables()

    def _tails(self):
        """Code after a final ret/jmp and alignment padding, never reached by a
        branch from before it: the start of a function the inventory lacks."""
        xd = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        xd.detail = True
        out = set()
        for a in self.game:
            code = self.read(a, self.size[a])
            if not code:
                continue
            targets = set()
            end = a + len(code)
            switch = False
            for ins in xd.disasm(code, a):
                m = ins.mnemonic
                if m.startswith('j') and ins.operands and ins.operands[0].type == cx.X86_OP_IMM:
                    targets.add(ins.operands[0].imm & 0xffffffff)
                elif m == 'jmp' and ins.operands and ins.operands[0].type == cx.X86_OP_MEM:
                    switch = True
                if switch:
                    break
                nxt = ins.address + ins.size
                if (m.startswith('ret') or m == 'jmp') and nxt < end:
                    p = nxt
                    while p < end and code[p - a] in (0xcc, 0x90):
                        p += 1
                    if p < end and p % 16 == 0 and p > nxt and not any(t >= p for t in targets):
                        out.add(p)
                        break
        return out

    def _layout(self, starts):
        self.starts = starts
        self.size = {}
        for i, a in enumerate(starts):
            end = starts[i + 1] if i + 1 < len(starts) else self.TEXT_END
            self.size[a] = end - a
        self.game = [a for a in self.starts if a not in self.isthunk and a < self.GAME_END]
        self.gameset = set(self.game)

    def read(self, a, n):
        for nm, vs, va, rs, ro in self.secs:
            if self.base + va <= a < self.base + va + rs:
                o = ro + a - self.base - va
                return self.P[o:o + n] if a - self.base - va + n <= rs else None
        return None

    def word(self, a):
        b = self.read(a, 4)
        return struct.unpack('<I', b)[0] if b and len(b) == 4 else None

    def resolve(self, a):
        return self.thunk.get(a, a)

    def _decode(self):
        xd = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        xd.detail = True
        self.calls = {}
        self.data = {}
        self.vstores = collections.Counter()
        self.vstore_list = {}
        self.retconst = {}
        self.feats = {}
        allf = set(self.starts)
        for a in self.game:
            code = self.read(a, self.size[a])
            if not code:
                continue
            calls = []
            data = []
            vs = []
            feats = set()
            insns = list(xd.disasm(code, a))
            for ins in insns:
                for op in ins.operands:
                    v = None
                    if op.type == cx.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                        v = op.mem.disp & 0xffffffff
                        if ins.mnemonic.startswith('f') and op.size == 4:
                            b = self.read(v, 4)
                            if b:
                                feats.add(b.hex())
                    elif op.type == cx.X86_OP_IMM:
                        v = op.imm & 0xffffffff
                        if ins.mnemonic == 'call':
                            calls.append(self.resolve(v))
                            continue
                        if ins.mnemonic == 'mov' and ins.operands[0].type == cx.X86_OP_MEM \
                                and 0x52f000 <= v < 0x53d000 and self.word(v) in allf:
                            self.vstores[v] += 1
                            vs.append(v)
                            continue
                        if ins.mnemonic in ('mov', 'push') and (0x3a000000 <= v < 0x4f000000 or 0xba000000 <= v < 0xcf000000) \
                                and (v & 0xfff) == 0:
                            feats.add(struct.pack('<I', v).hex())
                    if v is not None and 0x52f000 <= v < 0x704000:
                        data.append(v)
                        st = cstr(self.read, v)
                        if st:
                            feats.add(st)
            self.feats[a] = feats
            self.calls[a] = calls
            self.data[a] = data
            self.vstore_list[a] = vs
            if self.size[a] <= 16:
                self.retconst_at(a)

    def _vtables(self):
        # Slots may point at small functions missing from the inventory (and the
        # retail linker folds identical bodies), so any .text address counts.
        starts = sorted(self.vstores)
        self.vtables = {}
        self.extra = set()
        for i, s in enumerate(starts):
            nxt = starts[i + 1] if i + 1 < len(starts) else 0x53d000
            slots = []
            a = s
            while a < nxt:
                w = self.word(a)
                if w is None or not (0x401000 <= w < self.TEXT_END):
                    break
                w = self.resolve(w)
                slots.append(w)
                if w not in self.size:
                    self.extra.add(w)
                a += 4
            self.vtables[s] = slots
        for w in self.extra:
            self.retconst_at(w)

    def retconst_at(self, a):
        xd = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        insns = []
        for ins in xd.disasm(self.read(a, 16) or b'', a):
            insns.append(ins)
            if ins.mnemonic.startswith('ret'):
                break
        if len(insns) == 2 and insns[0].mnemonic == 'mov' and insns[0].op_str.startswith('eax, 0x') \
                and insns[1].mnemonic.startswith('ret'):
            self.retconst[a] = int(insns[0].op_str[5:], 16)


# ---------------------------------------------------------------- matching
class Matcher:
    def __init__(self, ps2, pc, matches):
        self.ps2 = ps2
        self.pc = pc
        self.pairs = {}      # ps2 addr -> pc addr
        self.ev = {}         # ps2 addr -> evidence dict
        for k, v in matches.items():
            a = int(k, 16)
            self.pairs[a] = int(v['pc'], 16)
            self.ev[a] = dict(v)
        self.rev = {b: a for a, b in self.pairs.items()}
        self.dropped = []
        self.vt_pairs = {}   # ps2 class -> pc table
        self.conflicts = []
        self.banned = set()

    def add(self, a, b, ev):
        if a in self.pairs or b in self.rev or (a, b) in self.banned:
            return False
        if a not in self.ps2.func or not (b in self.pc.gameset or b in self.pc.extra):
            return False
        if LIB(self.ps2.func[a][0]):
            return False
        self.pairs[a] = b
        self.rev[b] = a
        ev['ps2_name'] = self.ps2.func[a][0]
        ev['pc'] = '%08x' % b
        self.ev[a] = ev
        return True

    def drop(self, a, why):
        b = self.pairs.pop(a)
        del self.rev[b]
        self.banned.add((a, b))
        self.dropped.append((a, b, self.ev.pop(a), why))

    def weak(self, a):
        v = self.ev[a]
        return v['method'] != 'shared-constants' and v.get('votes', 1) < 2 and v['method'] in ('call-graph', 'gap', 'globals')

    # ---- vtables
    def vtables(self):
        ps2, pc = self.ps2, self.pc
        nv = self._nv = collections.Counter(f for t in ps2.vtables.values() for f in set(t) if f)
        npc = collections.Counter(f for t in pc.vtables.values() for f in set(t))
        cand = {}
        for cls, V in ps2.vtables.items():
            if cls in self.vt_pairs or not any(V):
                continue
            scores = []
            # candidate PC tables: those containing a paired slot function at the same index
            seen = set()
            for i, f in enumerate(V):
                if f in self.pairs:
                    for s, W in pc.vtables.items():
                        if i < len(W) and W[i] == self.pairs[f]:
                            seen.add(s)
            for s in seen:
                W = pc.vtables[s]
                if s in self.vt_pairs.values():
                    continue
                agree = dis = 0.0
                nagree = 0
                for i, f in enumerate(V):
                    if f is None or i >= len(W):
                        continue
                    wt = 1.0 / nv[f]
                    if f in self.pairs:
                        if self.pairs[f] == W[i]:
                            agree += wt
                            nagree += 1
                        else:
                            dis += wt
                # GetObjectSize constant
                size_ok = False
                for i, f in enumerate(V):
                    if f and i < len(W) and ps2.func[f][0].startswith('GetObjectSize__') and f in ps2.retconst \
                            and pc.retconst.get(W[i]) == ps2.retconst[f]:
                        agree += 1.0
                        size_ok = True
                n_real = sum(1 for f in V if f)
                lenpen = abs(len(W) - len(V))
                scores.append((agree - 2 * dis, agree, dis, nagree, size_ok, lenpen, s))
            if not scores:
                continue
            scores.sort(reverse=True)
            best = scores[0]
            second = scores[1][0] if len(scores) > 1 else 0.0
            sc, agree, dis, nagree, size_ok, lenpen, s = best
            if agree >= 0.99 and agree >= 3 * dis and sc > 2 * max(second, 0) + 1e-9 and lenpen <= 4:
                cand.setdefault(s, []).append((sc, cls, agree, dis, nagree, size_ok, lenpen))
        new = 0
        for s, l in cand.items():
            l.sort(reverse=True)
            if len(l) > 1 and l[1][0] * 2 > l[0][0]:
                continue
            sc, cls, agree, dis, nagree, size_ok, lenpen = l[0]
            self.vt_pairs[cls] = s
            self.vt_info[cls] = dict(agree=round(agree, 2), dis=round(dis, 2), size=size_ok, lenpen=lenpen)
            new += 1
        new += self.shapes()
        # slot votes over all anchored tables
        votes = collections.defaultdict(collections.Counter)
        rvotes = collections.defaultdict(collections.Counter)
        for cls, s in self.vt_pairs.items():
            V, W = ps2.vtables[cls], pc.vtables[s]
            for i, f in enumerate(V):
                if f is None or i >= len(W) or ps2.func[f][0].startswith('__dt__'):
                    continue   # destructors: see ctors() (PC slot 0 is the deleting wrapper)
                votes[f][W[i]] += 1
                rvotes[W[i]][f] += 1
        added = 0
        self.conflicts = []
        for f, c in votes.items():
            if len(c) != 1:
                continue
            g, n = c.most_common(1)[0]
            if len(rvotes[g]) != 1:
                continue   # PC function shared by different PS2 functions (folded or overridden-identically)
            if f in self.pairs:
                if self.pairs[f] != g:
                    self.conflicts.append((f, self.pairs[f], g, n))
                continue
            if g in self.rev:
                self.conflicts.append((f, None, g, n))
                continue
            classes = sorted(cls for cls, s in self.vt_pairs.items() if f in ps2.vtables[cls])
            if self.add(f, g, {'method': 'vtable', 'votes': n, 'tables': classes[:3]}):
                added += 1
        return new, added

    # ---- constructors and destructors: they store the class's vtable on both sides
    def ctors(self):
        ps2, pc = self.ps2, self.pc
        plain = {key: parse_class(key, 0)[0] for key in ps2.vtables}
        taken = set(self.vt_pairs.values())
        new_tables = 0
        for a, b in list(self.pairs.items()):
            cls, meth, _ = split(ps2.func[a][0])
            if meth not in ('__ct', '__dt') or self.weak(a):
                continue
            own = [k for k in ps2.vtrefs.get(a, ()) if plain[k] == cls]
            vs = pc.vstore_list.get(b, [])
            if len(set(own)) != 1 or not vs:
                continue
            key = own[0]
            t = vs[-1] if meth == '__ct' else vs[0]
            if key in self.vt_pairs or t in taken:
                continue
            V, W = ps2.vtables[key], pc.vtables[t]
            if abs(len(V) - len(W)) > 4:
                continue
            self.vt_pairs[key] = t
            self.vt_info[key] = dict(anchor=meth + ' ' + ps2.func[a][0])
            taken.add(t)
            new_tables += 1
        storers = collections.defaultdict(set)
        for b, vs in pc.vstore_list.items():
            for t in vs:
                storers[t].add(b)
        slotfuncs = {g for W in pc.vtables.values() for g in W}
        added = 0
        for key, t in self.vt_pairs.items():
            cls = plain[key]
            P = [a for a, r in ps2.vtrefs.items() if key in r and split(ps2.func[a][0])[0] == cls]
            pct = [a for a in P if split(ps2.func[a][0])[1] == '__ct']
            pdt = [a for a in P if split(ps2.func[a][0])[1] == '__dt']
            S_ = storers.get(t, set())
            W = pc.vtables[t]
            d0 = W[0] if W else None
            dt = None
            if d0 in S_:
                dt = d0
            elif d0 is not None:
                c = [x for x in set(pc.calls.get(d0, ())) if x in S_]
                if len(c) == 1:
                    dt = c[0]
            # a constructor stores its own table last (base constructors store theirs first)
            cts = [b for b in S_ if b != dt and b != d0 and b not in slotfuncs and pc.vstore_list[b][-1] == t]
            if len(pct) == 1 and len(cts) == 1:
                if self.add(pct[0], cts[0], {'method': 'ctor', 'class_table': '%08x' % t}):
                    added += 1
            if len(pdt) == 1 and dt is not None:
                if self.add(pdt[0], dt, {'method': 'dtor', 'class_table': '%08x' % t,
                                         'inlined_in_deleting_dtor': dt == d0}):
                    added += 1
        return new_tables, added

    def shapes(self):
        """Anchor tables by their override pattern. Slot functions seen in anchored
        tables map to one PC function even when that function is shared (an
        inherited or folded body); a table is anchored when exactly one PC table of
        the same length agrees with every known slot, pure virtuals included, and
        no other PS2 table fits that PC table."""
        ps2, pc = self.ps2, self.pc
        seen = collections.defaultdict(set)
        pure = collections.Counter()
        for cls, s in self.vt_pairs.items():
            V, W = ps2.vtables[cls], pc.vtables[s]
            for i, f in enumerate(V):
                if i < len(W):
                    if f is None:
                        pure[W[i]] += 1
                    else:
                        seen[f].add(W[i])
        if not pure:
            return 0
        purecall = pure.most_common(1)[0][0]
        slotmap = {f: next(iter(g)) for f, g in seen.items() if len(g) == 1}
        slotmap.update(self.pairs)
        known_pc = set(slotmap.values())
        taken = set(self.vt_pairs.values())
        free_pc = [s for s, W in pc.vtables.items() if s not in taken and len(W) >= 3]
        bylen = collections.defaultdict(list)
        for s in free_pc:
            bylen[len(pc.vtables[s])].append(s)

        def fits(V, W):
            """(known slots agreeing, conflicting slots, own PC functions)"""
            known = bad = 0
            own = []
            for f, g in zip(V, W):
                if f is None:
                    if g != purecall:
                        bad += 1
                    continue
                if ps2.func[f][0].startswith('__dt__'):
                    continue
                if f in slotmap:
                    if slotmap[f] != g:
                        bad += 1
                    else:
                        known += 1
                elif g in known_pc or g == purecall:
                    bad += 1
                else:
                    own.append(g)
            return known, bad, own

        # where each PS2 class's already-paired methods sit on PC
        home = collections.defaultdict(list)
        slotf = {f for V in ps2.vtables.values() for f in V if f}
        for a, b in self.pairs.items():
            if a not in slotf and b in pc.size:
                home[split(ps2.func[a][0])[0]].append(b)
        plain = {key: parse_class(key, 0)[0] for key in ps2.vtables}

        def homes(cls):
            c = plain[cls]
            h = list(home.get(c, ()))
            if c.startswith('cRegister'):
                h += home.get('c' + c[9:], [])
            return sorted(h)

        def distance(h, own):
            own = [g for g in own if g in pc.size]
            if not h or not own:
                return None
            # median over the table's own functions of the distance to the nearest home
            d = sorted(min(abs(g - x) for x in h) for g in own)
            return d[len(d) // 2]

        props = collections.defaultdict(list)
        for cls, V in ps2.vtables.items():
            if cls in self.vt_pairs or len(V) < 3:
                continue
            h = homes(cls)
            exact = []
            located = []
            for s in bylen.get(len(V), ()):
                k, bad, own = fits(V, pc.vtables[s])
                if k < 2:
                    continue
                if bad == 0:
                    exact.append((k, s))
                # platform differences (an override present on one side only)
                # are tolerated when the table's own functions sit with the class
                d = distance(h, own)
                if d is not None and bad <= 2:
                    located.append((d, bad, k, s))
            located.sort()
            if located and located[0][0] <= 0x1000 and \
                    (len(located) == 1 or located[1][0] >= 4 * located[0][0] + 0x1000):
                d, bad, k, s = located[0]
                props[s].append((d, cls, k, 'shape+locality'))
            elif len(exact) == 1 and not located:
                props[exact[0][1]].append((-1, cls, exact[0][0], 'shape'))
        new = 0
        for s, l in props.items():
            l.sort()
            if len(l) > 1 and not (l[0][0] >= 0 and l[1][0] >= 4 * l[0][0] + 0x800):
                continue
            d, cls, k, how = l[0]
            self.vt_pairs[cls] = s
            self.vt_info[cls] = dict(anchor=how, known_slots=k, length=len(ps2.vtables[cls]),
                                     **({'distance': d} if d >= 0 else {}))
            new += 1
        return new

    def refine(self):
        """Re-point constant-anchored pairs whose inventory entry turned out to
        hold several functions: the pair moves to the piece that actually
        references the shared strings/constants."""
        pc = self.pc
        inv = pc.inventory
        moved = 0
        for a in list(self.pairs):
            ev = self.ev[a]
            b = self.pairs[a]
            if ev['method'] != 'shared-constants' or b not in pc.size:
                continue
            i = bisect.bisect_left(inv, b)
            if i >= len(inv) or inv[i] != b:
                continue
            end = inv[i + 1] if i + 1 < len(inv) else pc.TEXT_END
            j = bisect.bisect_left(pc.starts, b)
            subs = [x for x in pc.starts[j:j + 64] if x < end]
            if len(subs) < 2:
                continue
            shared = set(ev.get('shared', []))
            has = [x for x in subs if pc.feats.get(x, set()) & shared]
            if b in has or len(has) != 1 or has[0] in self.rev:
                continue
            ev = dict(ev)
            ev['refined_from'] = '%08x' % b
            del self.rev[b]
            del self.pairs[a]
            self.add(a, has[0], ev)
            moved += 1
        return moved

    def table_support(self, f, g):
        """Best support among anchored tables that put PS2 f and PC g in one slot:
        other slots of the table whose own (unshared) functions are paired and
        agree, plus a matching GetObjectSize constant."""
        ps2, pc = self.ps2, self.pc
        nv = self._nv
        best = 0
        for cls, s in self.vt_pairs.items():
            V, W = ps2.vtables[cls], pc.vtables[s]
            if not any(v == f and i < len(W) and W[i] == g for i, v in enumerate(V)):
                continue
            sup = 0
            for i, v in enumerate(V):
                if v is None or v == f or i >= len(W):
                    continue
                if nv[v] == 1 and self.pairs.get(v) == W[i] and self.ev[v]['method'] != 'vtable':
                    sup += 1
                if ps2.func[v][0].startswith('GetObjectSize__') and v in ps2.retconst \
                        and pc.retconst.get(W[i]) == ps2.retconst[v]:
                    sup += 1
            best = max(best, sup)
        return best

    # ---- gap filling between pairs consecutive on both sides
    def gaps(self, maxgap=3):
        ps2, pc = self.ps2, self.pc
        pcidx = {a: i for i, a in enumerate(pc.game)}
        ps2order = [a for a in ps2.order if not LIB(ps2.func[a][0]) or a in self.pairs]
        ps2idx = {a: i for i, a in enumerate(ps2order)}
        anchors = sorted((a for a in self.pairs if a in ps2idx and self.pairs[a] in pcidx), key=lambda a: ps2idx[a])
        added = 0
        for x, y in zip(anchors, anchors[1:]):
            i0, i1 = ps2idx[x], ps2idx[y]
            j0, j1 = pcidx[self.pairs[x]], pcidx[self.pairs[y]]
            if not (0 < i1 - i0 <= maxgap + 1 and 0 < j1 - j0 <= maxgap + 1):
                continue
            gs = ps2order[i0 + 1:i1]
            gp = pc.game[j0 + 1:j1]
            if not gs or len(gs) != len(gp):
                continue
            if any(a in self.pairs or LIB(ps2.func[a][0]) for a in gs) or any(b in self.rev for b in gp):
                continue
            # both bounding pairs in the same PS2 class or file neighbourhood
            cx_, cy = split(ps2.func[x][0])[0], split(ps2.func[y][0])[0]
            ok = True
            for a, b in zip(gs, gp):
                r = pc.size[b] / max(ps2.func[a][1], 1)
                if not (0.25 <= r <= 3.0):
                    ok = False
            if not ok:
                continue
            same = cx_ is not None and cx_ == cy and all(split(ps2.func[a][0])[0] == cx_ for a in gs)
            if not same:
                continue   # free functions and class boundaries: too often reordered
            for a, b in zip(gs, gp):
                if self.add(a, b, {'method': 'gap', 'between': [ps2.func[x][0], ps2.func[y][0]],
                                   'sameclass': same, 'gap': len(gs)}):
                    added += 1
        return added

    # ---- call graph (namematch rule + ordered alignment)
    def callgraph(self, rnd):
        ps2, pc = self.ps2, self.pc
        pfun = set(a for a in ps2.func if not LIB(ps2.func[a][0]))
        def uniq(seq):
            out = []
            for x in seq:
                if x not in out:
                    out.append(x)
            return out
        def scalls(a):
            return uniq(c for c in ps2.calls.get(a, ()) if c in pfun)
        def pcalls(b):
            return uniq(c for c in pc.calls.get(b, ()) if c in pc.gameset)
        rev_ps = collections.defaultdict(set)
        rev_pc = collections.defaultdict(set)
        for a in pfun:
            for c in scalls(a):
                rev_ps[c].add(a)
        for b in pc.game:
            for c in pcalls(b):
                rev_pc[c].add(b)
        votes = collections.defaultdict(collections.Counter)
        for a, b in list(self.pairs.items()):
            cs, cp = scalls(a), pcalls(b)
            known_ok = all(self.pairs[c] in cp for c in cs if c in self.pairs)
            ms = [c for c in cs if c not in self.pairs]
            mp = [c for c in cp if c not in self.rev]
            if known_ok and ms and len(ms) == len(mp):
                for x, y in zip(ms, mp):
                    votes[x][y] += 1
            psc = [c for c in rev_ps.get(a, ()) if c not in self.pairs]
            pcc = [c for c in rev_pc.get(b, ()) if c not in self.rev]
            if len(psc) == 1 and len(pcc) == 1:
                votes[psc[0]][pcc[0]] += 1
        claimed = collections.Counter()
        for x, c in votes.items():
            y, n = c.most_common(1)[0]
            if len(c) == 1 or n >= 2 * c.most_common(2)[1][1]:
                claimed[y] += 1
        added = 0
        for x, c in votes.items():
            y, n = c.most_common(1)[0]
            if x in self.pairs or y in self.rev or claimed[y] > 1:
                continue
            if len(c) > 1 and n < 2 * c.most_common(2)[1][1]:
                continue
            r = pc.size[y] / max(ps2.func[x][1], 1)
            if not (0.2 <= r <= 3.0):
                continue
            if self.add(x, y, {'method': 'call-graph', 'votes': n, 'round': rnd, 'stage': 'struct'}):
                added += 1
        return added

    # ---- globals
    def globals_(self):
        ps2, pc = self.ps2, self.pc
        # map PS2 object -> PC address using paired functions that each reference exactly one unmapped rare global
        dfs = collections.Counter(o for a in ps2.data for o in set(ps2.data[a]))
        dfp = collections.Counter(o for b in pc.data for o in set(pc.data[b]))
        gv = collections.defaultdict(collections.Counter)
        for a, b in self.pairs.items():
            gs = set(ps2.data.get(a, ()))
            gp = set(pc.data.get(b, ()))
            if not gs or not gp:
                continue
            for g in gs:
                if dfs[g] > 8:
                    continue
                users = [x for x in self.pairs if g in ps2.data.get(x, ())]
                # PC addresses referenced by all paired users of g
                common = None
                for x in users:
                    s = set(pc.data.get(self.pairs[x], ()))
                    common = s if common is None else common & s
                if common and len(users) >= 2:
                    common = {h for h in common if dfp[h] <= 8}
                    if len(common) == 1:
                        gv[g][next(iter(common))] += 1
        gmap = {}
        rg = collections.Counter()
        for g, c in gv.items():
            if len(c) == 1:
                h = next(iter(c))
                gmap[g] = h
                rg[h] += 1
        gmap = {g: h for g, h in gmap.items() if rg[h] == 1}
        self.gmap = gmap
        # pair unpaired functions sharing rare mapped globals, both sides unique
        idx_s = collections.defaultdict(set)
        idx_p = collections.defaultdict(set)
        for a in ps2.data:
            if a in self.pairs or LIB(ps2.func[a][0]):
                continue
            for g in set(ps2.data[a]):
                if g in gmap and dfs[g] <= 4:
                    idx_s[g].add(a)
        for b in pc.data:
            if b in self.rev:
                continue
            for h in set(pc.data[b]):
                if dfp[h] <= 4:
                    idx_p[h].add(b)
        score = collections.Counter()
        for g, h in gmap.items():
            for a in idx_s.get(g, ()):
                for b in idx_p.get(h, ()):
                    score[(a, b)] += 1
        best_s = collections.defaultdict(list)
        best_p = collections.defaultdict(list)
        for (a, b), s in score.items():
            best_s[a].append((s, b))
            best_p[b].append((s, a))
        added = 0
        for a, l in best_s.items():
            l.sort(reverse=True)
            s, b = l[0]
            if s < 2 or (len(l) > 1 and l[1][0] * 2 > s):
                continue
            l2 = sorted(best_p[b], reverse=True)
            if l2[0][1] != a or (len(l2) > 1 and l2[1][0] * 2 > s):
                continue
            r = pc.size[b] / max(ps2.func[a][1], 1)
            if not (0.2 <= r <= 3.0):
                continue
            if self.add(a, b, {'method': 'globals', 'votes': s}):
                added += 1
        return added

    def run(self):
        self.vt_info = {}
        log = []
        self.refined = self.refine()
        print('re-pointed %d constant anchors to split-off functions' % self.refined)
        for rnd in range(1, 30):
            nt, nv = self.vtables()
            # A slot of a well-supported table outranks any other evidence: the
            # PC function at that slot is what the class calls by that name.
            for f, old, g, n in self.conflicts:
                if self.table_support(f, g) >= 2:
                    if f in self.pairs and self.pairs[f] != g:
                        self.drop(f, 'vtable slot says %08x' % g)
                    if g in self.rev and self.rev[g] != f:
                        self.drop(self.rev[g], 'vtable slot says %s' % self.ps2.func[f][0])
                    if self.add(f, g, {'method': 'vtable', 'votes': n, 'corrects': True,
                                       'tables': sorted(c for c, t in self.vt_pairs.items() if f in self.ps2.vtables[c])[:3]}):
                        nv += 1
            nct, ncd = self.ctors()
            nt += nct
            nv += ncd
            ng = self.gaps()
            nc = self.callgraph(rnd)
            nG = self.globals_() if rnd > 1 else 0
            log.append((rnd, nt, nv, ng, nc, nG, len(self.pairs)))
            print('round %d: tables +%d slots +%d gap +%d callgraph +%d globals +%d -> %d pairs'
                  % (rnd, nt, nv, ng, nc, nG, len(self.pairs)))
            if not (nt or nv or ng or nc or nG):
                break
        print('anchored tables', len(self.vt_pairs), 'of', len(self.ps2.vtables), 'PS2 /', len(self.pc.vtables), 'PC')
        print('mapped globals', len(self.gmap))
        print('remaining slot conflicts', len(self.conflicts), 'dropped', len(self.dropped))
        return log


def holdout(ps2, pc, matches, frac, seed):
    """Hide a fraction of the string-anchored pairs and measure how the structural
    stages re-pair them: a precision estimate per method."""
    import random
    rng = random.Random(seed)
    strong = sorted(k for k, v in matches.items() if v['method'] == 'shared-constants'
                    and any(not all(c in '0123456789abcdef' for c in s) or len(s) != 8 for s in v.get('shared', [])))
    hidden = set(rng.sample(strong, int(len(strong) * frac)))
    m0 = Matcher(ps2, pc, matches)   # truth: the anchors after splitting merged PC entries
    m0.refine()
    truth = {int(k, 16): m0.pairs[int(k, 16)] for k in hidden}
    rtruth = {b: a for a, b in truth.items()}
    m = Matcher(ps2, pc, {k: v for k, v in matches.items() if k not in hidden})
    m.run()
    res = collections.defaultdict(collections.Counter)
    for a, b in m.pairs.items():
        meth = m.ev[a]['method']
        if a in truth:
            res[meth]['right' if truth[a] == b else 'wrong'] += 1
            if truth[a] != b:
                print('    wrong %s: %s -> %08x, anchor says %08x' % (meth, ps2.func[a][0], b, truth[a]))
        elif b in rtruth:
            res[meth]['wrong'] += 1
            print('    wrong %s: %s -> %08x, anchor gives it to %s' % (meth, ps2.func[a][0], b, ps2.func[rtruth[b]][0]))
    print('holdout: hid %d of %d string-anchored pairs' % (len(hidden), len(strong)))
    for meth, c in sorted(res.items()):
        print('  %-12s re-paired %3d  right %3d  wrong %3d' % (meth, c['right'] + c['wrong'], c['right'], c['wrong']))
    return res


def main():
    elf, exe, inv, mj, out = sys.argv[1:6]
    ps2 = Ps2(elf)
    pc = Pc(exe, inv)
    print('PS2 vtables', len(ps2.vtables), 'PC tables', len(pc.vtables))
    if '--holdout' in sys.argv:
        frac = float(sys.argv[sys.argv.index('--holdout') + 1])
        for seed in range(3):
            holdout(ps2, pc, json.load(open(mj)), frac, seed)
        return
    m = Matcher(ps2, pc, json.load(open(mj)))
    m.run()
    # table strength: own slots confirmed by non-vtable evidence, plus a matching size
    strength = {}
    for key, t in m.vt_pairs.items():
        V, W = ps2.vtables[key], pc.vtables[t]
        n = 0
        for i, f in enumerate(V):
            if f is None or i >= len(W):
                continue
            if m._nv[f] == 1 and m.pairs.get(f) == W[i] and m.ev[f]['method'] not in ('vtable', 'ctor', 'dtor'):
                n += 1
            if ps2.func[f][0].startswith('GetObjectSize__') and f in ps2.retconst \
                    and pc.retconst.get(W[i]) == ps2.retconst[f]:
                n += 1
        strength[key] = n
        m.vt_info.setdefault(key, {})['strength'] = n
    plain = {parse_class(k, 0)[0]: k for k in ps2.vtables}
    res = {}
    for a, b in m.pairs.items():
        ev = dict(m.ev[a])
        ev['pc'] = '%08x' % b
        ev['ps2_name'] = ps2.func[a][0]
        if b not in pc.inventory_set:
            ev['not_in_inventory'] = True
        key = plain.get(split(ev['ps2_name'])[0])
        if key in m.vt_pairs:
            ev['class_vtable'] = '%08x' % m.vt_pairs[key]
        if ev['method'] == 'vtable':
            ev['support'] = max([m.table_support(a, b)] + [strength[k] for k in ev.get('tables', []) if k in strength])
        if ev['method'] in ('ctor', 'dtor') and key in strength:
            ev['support'] = strength[key]
        res['%08x' % a] = ev
    extra = {
        'vtables': {cls: dict(pc='%08x' % s, **m.vt_info.get(cls, {})) for cls, s in sorted(m.vt_pairs.items())},
        'dropped': [dict(ps2='%08x' % a, pc='%08x' % b, name=e['ps2_name'], why=w) for a, b, e, w in m.dropped],
        'conflicts': [dict(ps2='%08x' % f, pc='%08x' % o if o else None, slot_pc='%08x' % g, votes=n)
                      for f, o, g, n in m.conflicts],
    }
    json.dump(res, open(out, 'w'), indent=0)
    json.dump(extra, open(os.path.splitext(out)[0] + '-structure.json', 'w'), indent=1)


if __name__ == '__main__':
    main()
