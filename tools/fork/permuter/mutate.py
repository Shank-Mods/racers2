"""Semantics-preserving source mutations of one function body.

Every mutation returns text edits for the body, a name and a readability cost
(0 = as readable as before, higher = clearly worse; see docs/permuter.md).
A mutation that cannot prove it keeps behaviour returns None. The rules are
deliberately conservative: statements are only reordered when their reads and
writes provably do not interact, operands are only swapped when neither side
has side effects, and type changes are limited to cases where every use is
sign-agnostic.
"""
import random
import re

import cparse
import source
from cparse import Expr, ExprParser, ParseError

COMMUTATIVE = {"+", "*", "&", "|", "^", "==", "!="}
FLIP_REL = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}
NEGATE_EQ = {"==": "!=", "!=": "=="}
SIGN_PAIRS = [("int", "unsigned int"), ("LegoS32", "LegoU32"), ("long", "unsigned long"),
              ("short", "unsigned short"), ("LegoS16", "LegoU16"), ("char", "unsigned char"),
              ("LegoS8", "LegoU8"), ("LegoChar", "LegoU8")]


_SCALAR = re.compile(r"^(?:const )?(?:(?:unsigned |signed )?(?:char|short|int|long|__int64)|unsigned|float|double|bool|"
                     r"Lego[SU](?:8|16|32)|LegoFloat|LegoDouble|LegoBool\d*|LegoChar|BOOL|BYTE|WORD|DWORD|UINT|"
                     r"LONG|ULONG|INT|FLOAT|HRESULT|size_t|undefined\d?)$")


def is_scalar_type(typ):
    """Built-in arithmetic types, their typedefs and pointers: no constructors or operators."""
    if not typ:
        return False
    typ = typ.strip()
    return typ.endswith("*") or bool(_SCALAR.match(typ))


class Ctx:
    """A parsed body plus facts the mutations need. body_text excludes the outer braces."""

    def __init__(self, body_text, type_names, params, ret_type):
        self.body_text = body_text
        self.wrapped = "{" + body_text + "}"
        self.body = cparse.Body(self.wrapped, 0, len(self.wrapped) - 1)
        self.toks = self.body.toks
        self.ep = ExprParser(self.body, type_names)
        self.type_names = type_names
        self.params = params
        self.ret_type = ret_type
        self.locals = cparse.collect_locals(self.body, params)
        self._exprs = {}
        self.addr_taken = set()
        for s in self.body.walk():
            for e in self.stmt_exprs(s):
                for x in e.walk():
                    if x.kind == "unary" and x.op == "&" and x.kids[0].kind == "id":
                        self.addr_taken.add(self.toks[x.kids[0].a].text)
        self.has_pp = any(t.kind == "pp" for t in self.toks)
        self.unit = "\t" if re.search(r"^\t", body_text, re.M) else "    "

    # --- parsing helpers
    def expr(self, a, b):
        key = (a, b)
        if key not in self._exprs:
            try:
                self._exprs[key] = self.ep.parse(a, b) if a < b else None
            except (ParseError, IndexError, RecursionError):
                self._exprs[key] = None
        return self._exprs[key]

    def stmt_exprs(self, s):
        out = []
        if s.kind == "expr":
            out.append(self.expr(s.a, s.b - 1))
        elif s.kind == "return" and s.b - 1 > s.a + 1:
            out.append(self.expr(s.a + 1, s.b - 1))
        elif s.kind in ("if", "while", "switch", "do"):
            out.append(self.expr(*s.parts["cond"]))
        elif s.kind == "for":
            for k in ("init", "cond", "step"):
                a, b = s.parts[k]
                if a < b:
                    decl_like = self.body.looks_like_decl(a, b)
                    if not decl_like:
                        out.append(self.expr(a, b))
        elif s.kind == "decl":
            d = cparse.parse_decl(self.body, s)
            if d:
                for dd in d.declarators:
                    if dd["init"]:
                        a, b = dd["init"]
                        if self.t(a) != "{":
                            out.append(self.expr(a, b))
        return [e for e in out if e is not None]

    def t(self, i):
        return self.toks[i].text if 0 <= i < len(self.toks) else None

    def text(self, a, b):
        return self.body.span_text(a, b)

    def etext(self, e):
        return self.text(e.a, e.b)

    def start(self, i):
        return self.toks[i].start

    def end(self, i):
        return self.toks[i - 1].end

    def is_local(self, name):
        typ = self.locals.get(name)
        return typ is not None and "&" not in typ and name not in self.addr_taken  # references alias memory

    def apply(self, edits):
        """Apply (start, end, text) edits to the wrapped text; returns the new body text."""
        out = self.wrapped
        last = None
        for s, e, r in sorted(edits, key=lambda x: x[0], reverse=True):
            if last is not None and e > last:
                return None  # overlapping edits
            out = out[:s] + r + out[e:]
            last = s
        return out[1:-1]

    def line_indent(self, pos):
        ls = self.wrapped.rfind("\n", 0, pos) + 1
        m = re.match(r"[ \t]*", self.wrapped[ls:])
        return m.group()


# ---------------------------------------------------------------- effects

class Effects:
    def __init__(self):
        self.reads = set()
        self.writes = set()
        self.barrier = False  # control flow or opaque code: never move


def _location(ctx, e):
    """A location key for an lvalue/rvalue expression."""
    toks = ctx.toks
    if e.kind == "paren":
        return _location(ctx, e.kids[0])
    if e.kind == "id":
        name = toks[e.a].text
        if ctx.is_local(name):
            return ("var", name)
        return ("mem",)
    if e.kind == "member":
        base = e.kids[0]
        member = toks[e.b - 1].text
        while base.kind == "paren":
            base = base.kids[0]
        if member in source.union_members():
            return ("mem",)  # may overlap any other member
        if cparse.is_pure(base, toks):
            if base.kind == "id" and ctx.locals.get(toks[base.a].text):
                key = "T:" + ctx.locals[toks[base.a].text].replace(" ", "").rstrip("*&")
            else:
                key = "X:" + ctx.etext(base).replace(" ", "")
            return ("field", key, member)
    return ("mem",)


def conflict(l1, l2):
    if l1[0] == "var" or l2[0] == "var":
        return l1 == l2
    if l1[0] == "field" and l2[0] == "field":
        if l1[2] != l2[2] and l1[1] == l2[1]:
            return False
        return True
    return True  # mem vs anything memory-like


def expr_effects(ctx, e, eff, write=False):
    toks = ctx.toks
    k = e.kind
    if k == "id":
        loc = _location(ctx, e)
        (eff.writes if write else eff.reads).add(loc)
        if loc[0] == "var":
            eff.reads.add(("name", loc[1]))
        else:
            eff.reads.add(("name", toks[e.a].text if toks[e.a].text != "::" else toks[e.a + 1].text))
        return
    if k in ("num", "str", "sizeof"):
        return
    if k == "member":
        loc = _location(ctx, e)
        (eff.writes if write else eff.reads).add(loc)
        expr_effects(ctx, e.kids[0], eff)  # the base is read
        return
    if k == "index" or (k == "unary" and e.op == "*"):
        (eff.writes if write else eff.reads).add(("mem",))
        for c in e.kids:
            expr_effects(ctx, c, eff)
        return
    if k == "assign":
        expr_effects(ctx, e.kids[0], eff, write=True)
        if e.op != "=":
            expr_effects(ctx, e.kids[0], eff)
        expr_effects(ctx, e.kids[1], eff)
        return
    if k == "postfix" or (k == "unary" and e.op in ("++", "--")):
        expr_effects(ctx, e.kids[0], eff, write=True)
        expr_effects(ctx, e.kids[0], eff)
        return
    if k == "call":
        eff.reads.add(("mem",))
        eff.writes.add(("mem",))
        callee = e.kids[0]
        if callee.kind != "id":
            expr_effects(ctx, callee, eff)
        for c in e.kids[1:]:
            expr_effects(ctx, c, eff)
        return
    if k == "unary" and e.op == "&":
        # taking an address reads nothing, but the base of a member/index still matters
        inner = e.kids[0]
        while inner.kind == "paren":
            inner = inner.kids[0]
        if inner.kind in ("member", "index"):
            for c in inner.kids:
                expr_effects(ctx, c, eff)
        elif inner.kind == "id":
            eff.reads.add(("name", toks[inner.a].text))
        else:
            # anything else, e.g. &*(p + i) after index_to_pointer, reads its operands:
            # run 3 swapped `quad = ...` below a use of `&*(quad->m_corners + 0)`
            expr_effects(ctx, inner, eff)
        return
    for c in e.kids:
        expr_effects(ctx, c, eff, write and k == "paren")


def stmt_effects(ctx, s):
    eff = Effects()
    if s.kind == "expr":
        e = ctx.expr(s.a, s.b - 1)
        if e is None:
            eff.barrier = True
            return eff
        expr_effects(ctx, e, eff)
        return eff
    if s.kind == "decl":
        d = cparse.parse_decl(ctx.body, s)
        if d is None or any(t.text == "static" for t in ctx.toks[s.a:s.b]):
            eff.barrier = True
            return eff
        for dd in d.declarators:
            if not is_scalar_type(ctx.locals.get(dd["name"])):
                eff.barrier = True  # constructors may have effects
                return eff
            eff.writes.add(("var", dd["name"]))
            eff.reads.add(("name", dd["name"]))
            eff.writes.add(("decl", dd["name"]))
            if dd["init"]:
                a, b = dd["init"]
                if ctx.t(a) == "{":
                    for t in ctx.toks[a:b]:
                        if t.kind == "id":
                            eff.reads.add(("name", t.text))
                            eff.reads.add(("mem",))
                    continue
                e = ctx.expr(a, b)
                if e is None:
                    eff.barrier = True
                    return eff
                expr_effects(ctx, e, eff)
        # names in the base type (e.g. an array size) are reads
        return eff
    eff.barrier = True
    return eff


def independent(ctx, s1, s2):
    e1, e2 = stmt_effects(ctx, s1), stmt_effects(ctx, s2)
    if e1.barrier or e2.barrier:
        return False
    # a declaration must not move across any mention of its name
    for e_decl, e_other in ((e1, e2), (e2, e1)):
        for w in e_decl.writes:
            if w[0] == "decl" and (("name", w[1]) in e_other.reads):
                return False
    for w in e1.writes:
        if w[0] == "decl":
            continue
        for x in e2.reads | e2.writes:
            if x[0] in ("name", "decl"):
                continue
            if conflict(w, x):
                return False
    for w in e2.writes:
        if w[0] == "decl":
            continue
        for x in e1.reads:
            if x[0] in ("name", "decl"):
                continue
            if conflict(w, x):
                return False
    return True


# ---------------------------------------------------------------- mutations

def _blocks_with_lists(ctx):
    out = []
    for s in ctx.body.walk():
        if s.kind == "block" and len(s.children) >= 2:
            out.append(s)
    return out


def m_swap_stmts(ctx, rng):
    blocks = _blocks_with_lists(ctx)
    pairs = []
    for b in blocks:
        for i in range(len(b.children) - 1):
            x, y = b.children[i], b.children[i + 1]
            if x.kind in ("expr", "decl") and y.kind in ("expr", "decl"):
                pairs.append((x, y))
    rng.shuffle(pairs)
    for x, y in pairs[:8]:
        if independent(ctx, x, y):
            tx, ty = ctx.text(x.a, x.b), ctx.text(y.a, y.b)
            return [(ctx.start(x.a), ctx.end(x.b), ty), (ctx.start(y.a), ctx.end(y.b), tx)], "swap_stmts", 0
    return None


def _all_exprs(ctx):
    out = []
    for s in ctx.body.walk():
        for e in ctx.stmt_exprs(s):
            out.extend(e.walk())
    return out


def _wrap(ctx, e, need):
    t = ctx.etext(e)
    return "(" + t + ")" if need else t


def m_swap_operands(ctx, rng):
    cands = [e for e in _all_exprs(ctx) if e.kind == "binary" and (e.op in COMMUTATIVE or e.op in FLIP_REL)]
    rng.shuffle(cands)
    for e in cands:
        l, r = e.kids
        if not (cparse.is_pure(l, ctx.toks) and cparse.is_pure(r, ctx.toks)):
            continue
        prec = cparse.BINARY_PREC[e.op]

        def needs(x):
            return x.kind in ("binary",) and cparse.BINARY_PREC[x.op] <= prec or x.kind in ("ternary", "assign",
                                                                                           "comma")
        op = FLIP_REL.get(e.op, e.op)
        new = "%s %s %s" % (_wrap(ctx, r, needs(r)), op, _wrap(ctx, l, needs(l)))
        cost = 0
        if r.kind == "num" and e.op not in ("+", "*", "&", "|", "^"):
            cost = 1  # constant on the left of a comparison
        if needs(r) or needs(l):
            cost += 1
        return [(ctx.start(e.a), ctx.end(e.b), new)], "swap_operands", cost
    return None


def _negate(ctx, e):
    """Text of !e, simplified where that is exact (also for floats)."""
    while e.kind == "paren":
        e = e.kids[0]
    if e.kind == "unary" and e.op == "!":
        inner = e.kids[0]
        return ctx.etext(inner), 0
    if e.kind == "binary" and e.op in NEGATE_EQ:
        return "%s %s %s" % (ctx.etext(e.kids[0]), NEGATE_EQ[e.op], ctx.etext(e.kids[1])), 0
    if e.kind in ("id", "member", "call", "index", "paren"):
        return "!" + ctx.etext(e), 0
    return "!(" + ctx.etext(e) + ")", 1


def _as_block(ctx, s, indent):
    t = ctx.text(s.a, s.b)
    if s.kind == "block":
        return t
    return "{\n" + indent + ctx.unit + t + "\n" + indent + "}"


def m_flip_if(ctx, rng):
    ifs = [s for s in ctx.body.walk() if s.kind == "if" and "orelse" in s.parts]
    rng.shuffle(ifs)
    for s in ifs:
        cond = ctx.expr(*s.parts["cond"])
        if cond is None:
            continue
        neg, cost = _negate(ctx, cond)
        body, orelse = s.parts["body"], s.parts["orelse"]
        if any(t.kind == "pp" for t in ctx.toks[s.a:s.b]):
            continue
        indent = ctx.line_indent(ctx.start(s.a))
        new = "if (%s) %s else %s" % (neg, _as_block(ctx, orelse, indent), _as_block(ctx, body, indent))
        return [(ctx.start(s.a), ctx.end(s.b), new)], "flip_if", cost + 1
    return None


def _conditions(ctx):
    """(expression, context) for truth values: 'stmt' = a whole if/while/do/for condition,
    'logic' = operand of && || or a ?: condition, 'not' = operand of !."""
    out = []
    for s in ctx.body.walk():
        if s.kind in ("if", "while", "do") or (s.kind == "for" and s.parts["cond"][0] < s.parts["cond"][1]):
            e = ctx.expr(*s.parts["cond"])
            if e is not None:
                out.append((e, "stmt"))
    for e in _all_exprs(ctx):
        if e.kind == "binary" and e.op in ("&&", "||"):
            out.extend((k, "logic") for k in e.kids)
        elif e.kind == "unary" and e.op == "!":
            out.append((e.kids[0], "not"))
        elif e.kind == "ternary":
            out.append((e.kids[0], "logic"))
    return out


def m_cond_style(ctx, rng):
    """`x != 0` <-> `x` and `x == 0` <-> `!x` where only the truth value is used."""
    conds = _conditions(ctx)
    rng.shuffle(conds)
    for e, where in conds:
        inner = e
        while inner.kind == "paren":
            inner = inner.kids[0]
        if inner.kind == "binary" and inner.op in ("!=", "==") and inner.kids[1].kind in ("num", "id"):
            rhs = ctx.etext(inner.kids[1])
            if rhs in ("0", "NULL", "FALSE", "0.0f", "0.0"):
                lhs = inner.kids[0]
                if inner.op == "!=" and where == "stmt" and lhs.kind == "paren":
                    lt = ctx.etext(lhs.kids[0])  # if ((a & b) != 0) -> if (a & b)
                else:
                    lt = ctx.etext(lhs)
                    if lhs.kind not in ("id", "member", "call", "index", "paren"):
                        lt = "(" + lt + ")"
                new = lt if inner.op == "!=" else "!" + lt
                return [(ctx.start(inner.a), ctx.end(inner.b), new)], "cond_style", 0
        if where == "not":
            continue
        if inner.kind in ("id", "member", "call", "index"):
            return [(ctx.start(inner.a), ctx.end(inner.b), ctx.etext(inner) + " != 0")], "cond_style", 0
        if inner.kind == "unary" and inner.op == "!" and inner.kids[0].kind in ("id", "member", "call", "index"):
            return [(ctx.start(inner.a), ctx.end(inner.b), ctx.etext(inner.kids[0]) + " == 0")], "cond_style", 0
    return None


def m_incdec(ctx, rng):
    cands = []
    for s in ctx.body.walk():
        spans = []
        if s.kind == "expr":
            spans.append((s.a, s.b - 1))
        elif s.kind == "for" and s.parts["step"][0] < s.parts["step"][1]:
            spans.append(s.parts["step"])
        for sp in spans:
            e = ctx.expr(*sp)
            if e is not None:
                parts = e.kids if e.kind == "comma" else [e]
                cands.extend(parts)
    rng.shuffle(cands)
    for e in cands:
        if e.kind == "postfix" or (e.kind == "unary" and e.op in ("++", "--")):
            target = e.kids[0]
            if not cparse.is_pure(target, ctx.toks):
                continue
            t = ctx.etext(target)
            op = e.op
            choice = rng.choice(["swap", "compound"])
            if choice == "swap":
                new = (op + t) if e.kind == "postfix" else (t + op)
                return [(ctx.start(e.a), ctx.end(e.b), new)], "incdec", 0
            new = "%s %s= 1" % (t, op[0])
            return [(ctx.start(e.a), ctx.end(e.b), new)], "incdec", 0
        if e.kind == "assign" and e.op in ("+=", "-=") and ctx.etext(e.kids[1]) == "1" and \
                cparse.is_pure(e.kids[0], ctx.toks):
            new = ctx.etext(e.kids[0]) + e.op[0] * 2
            return [(ctx.start(e.a), ctx.end(e.b), new)], "incdec", 0
    return None


def _contains_word(ctx, a, b, word, skip_nested_loops=False):
    toks = ctx.toks
    i = a
    while i < b:
        if toks[i].text == word:
            return True
        i += 1
    return False


def m_loop(ctx, rng):
    loops = [s for s in ctx.body.walk() if s.kind in ("for", "while")]
    rng.shuffle(loops)
    for s in loops:
        if any(t.kind == "pp" for t in ctx.toks[s.a:s.b]):
            continue
        body = s.parts["body"]
        indent = ctx.line_indent(ctx.start(s.a))
        if s.kind == "for":
            ia, ib = s.parts["init"]
            ca, cb = s.parts["cond"]
            sa, sb = s.parts["step"]
            if _contains_word(ctx, body.a, body.b, "continue"):
                continue
            cond = ctx.text(ca, cb) if ca < cb else "1"
            inner = ctx.text(body.a, body.b)
            if body.kind == "block":
                inner = inner[1:-1].rstrip()
                blk = "{" + inner + ("\n" + indent + ctx.unit + ctx.text(sa, sb) + ";" if sa < sb else "") + \
                      "\n" + indent + "}"
            else:
                blk = "{\n" + indent + ctx.unit + inner + ("\n" + indent + ctx.unit + ctx.text(sa, sb) + ";"
                                                       if sa < sb else "") + "\n" + indent + "}"
            pre = (ctx.text(ia, ib) + ";\n" + indent) if ia < ib else ""
            new = pre + "while (%s) %s" % (cond, blk)
            return [(ctx.start(s.a), ctx.end(s.b), new)], "for_to_while", 1
        # while
        ca, cb = s.parts["cond"]
        cond_e = ctx.expr(ca, cb)
        if rng.random() < 0.5:
            new = "for (; %s;) %s" % (ctx.text(ca, cb), ctx.text(body.a, body.b))
            return [(ctx.start(s.a), ctx.end(s.b), new)], "while_to_for", 1
        if cond_e is None or not cparse.is_pure(cond_e, ctx.toks):
            continue
        cond = ctx.text(ca, cb)
        new = "if (%s) {\n%s%sdo %s while (%s);\n%s}" % (cond, indent, ctx.unit, ctx.text(body.a, body.b), cond,
                                                       indent)
        return [(ctx.start(s.a), ctx.end(s.b), new)], "while_to_do", 2
    return None


def m_index_pointer(ctx, rng):
    cands = [e for e in _all_exprs(ctx) if e.kind == "index" or (e.kind == "unary" and e.op == "*")]
    rng.shuffle(cands)
    for e in cands:
        if e.kind == "index":
            base, idx = e.kids
            bt = ctx.etext(base)
            if base.kind not in ("id", "member", "paren", "index", "call"):
                bt = "(" + bt + ")"
            new = "*(%s + %s)" % (bt, ctx.etext(idx))
            if ctx.t(e.b) in (".", "->", "[", "(", "++", "--"):
                new = "(" + new + ")"
            return [(ctx.start(e.a), ctx.end(e.b), new)], "index_to_pointer", 2
        inner = e.kids[0]
        if inner.kind == "paren" and inner.kids[0].kind == "binary" and inner.kids[0].op == "+":
            l, r = inner.kids[0].kids
            if l.kind == "num" or (l.kind == "id" and ctx.locals.get(ctx.toks[l.a].text) and
                                   not ctx.locals[ctx.toks[l.a].text].endswith("*")):
                l, r = r, l  # keep the pointer outside: p[i], never i[p]
            lt = ctx.etext(l)
            if l.kind not in ("id", "member", "paren", "index", "call"):
                lt = "(" + lt + ")"
            new = "%s[%s]" % (lt, ctx.etext(r))
            return [(ctx.start(e.a), ctx.end(e.b), new)], "pointer_to_index", 0
    return None


def _uses(ctx, name, a, b):
    return [i for i in range(a, b) if ctx.toks[i].kind == "id" and ctx.toks[i].text == name and
            ctx.t(i - 1) not in (".", "->", "::")]


def m_inline_temp(ctx, rng):
    """`T t = e; ... use(t)` with a single later use and nothing in between touching e -> `use((e))`."""
    blocks = _blocks_with_lists(ctx)
    cands = []
    for blk in blocks:
        for i, s in enumerate(blk.children):
            if s.kind != "decl":
                continue
            d = cparse.parse_decl(ctx.body, s)
            if not d or len(d.declarators) != 1:
                continue
            dd = d.declarators[0]
            if not dd["init"] or dd["array"] or not ctx.is_local(dd["name"]) or \
                    not is_scalar_type(ctx.locals.get(dd["name"])):
                continue
            cands.append((blk, i, s, dd))
    rng.shuffle(cands)
    for blk, i, s, dd in cands:
        name = dd["name"]
        init = ctx.expr(*dd["init"])
        if init is None or not cparse.is_pure(init, ctx.toks):
            continue
        uses = _uses(ctx, name, s.b, blk.b)
        if len(uses) != 1:
            continue
        use = uses[0]
        # the statement holding the use, and everything between must not write what init reads
        init_eff = Effects()
        expr_effects(ctx, init, init_eff)
        ok = True
        k = i + 1
        while k < len(blk.children) and blk.children[k].b <= use:
            mid = stmt_effects(ctx, blk.children[k])
            if mid.barrier or any(conflict(w, r) for w in mid.writes if w[0] != "decl"
                                  for r in init_eff.reads if r[0] not in ("name", "decl")):
                ok = False
                break
            k += 1
        if not ok or k >= len(blk.children):
            continue
        user = blk.children[k]
        if not (user.a <= use < user.b) or user.kind not in ("expr", "decl", "return", "if", "switch"):
            continue
        if user.kind in ("if", "switch") and not (user.parts["cond"][0] <= use < user.parts["cond"][1]):
            continue
        ue = ctx.stmt_exprs(user)
        if len(ue) != 1:
            continue
        root = ue[0]
        # side effects inside the using statement (other than its root `=`) must not touch what init reads
        side = [x for x in root.walk() if x.kind in ("call", "postfix", "assign") or
                (x.kind == "unary" and x.op in ("++", "--"))]
        if side and side[0] is root and root.kind == "assign" and root.op == "=":
            side = side[1:]
        if side:
            user_eff = Effects()
            expr_effects(ctx, root, user_eff)
            if any(conflict(w, r) for w in user_eff.writes for r in init_eff.reads
                   if r[0] not in ("name", "decl")):
                continue
        typ = ctx.locals[name]
        init_text = ctx.text(*dd["init"])
        same_type = init.kind == "id" and ctx.locals.get(ctx.toks[init.a].text) == typ
        if same_type or init.kind == "num" and typ in ("int", "LegoS32", "LegoU32", "unsigned int"):
            repl, cost = init_text if init.kind in ("id", "num") else "(" + init_text + ")", 0
        else:
            repl, cost = "((%s)(%s))" % (typ, init_text), 1
        # remove the declaration line
        ds, de = ctx.start(s.a), ctx.end(s.b)
        ls = ctx.wrapped.rfind("\n", 0, ds)
        if ctx.wrapped[ls + 1:ds].strip() == "":
            ds = ls
        edits = [(ds, de, ""), (ctx.toks[use].start, ctx.toks[use].end, repl)]
        return edits, "inline_temp", cost
    return None


def m_return_temp(ctx, rng):
    """`return e;` -> `T result = e; return result;` (T = the function's return type)."""
    if not ctx.ret_type or "&" in ctx.ret_type or not is_scalar_type(ctx.ret_type):
        return None
    rets = [s for s in ctx.body.walk() if s.kind == "return" and s.b - 1 > s.a + 1]
    rng.shuffle(rets)
    for s in rets:
        e = ctx.expr(s.a + 1, s.b - 1)
        if e is None or e.kind in ("id", "num"):
            continue
        name = "result"
        n = 0
        while any(t.text == name for t in ctx.toks):
            n += 1
            name = "result%d" % n
        indent = ctx.line_indent(ctx.start(s.a))
        new = "%s %s = %s;\n%sreturn %s;" % (ctx.ret_type, name, ctx.text(s.a + 1, s.b - 1), indent, name)
        # wrap in braces when the return is the direct body of an if/loop
        parents = [p for p in ctx.body.walk() if s in p.children]
        plain = parents and parents[0].kind == "block" and not any(c.kind == "label" for c in parents[0].children)
        if not plain:
            new = "{\n" + indent + ctx.unit + new.replace("\n", "\n" + ctx.unit) + "\n" + indent + "}"
        return [(ctx.start(s.a), ctx.end(s.b), new)], "return_temp", 1
    return None


def m_cast(ctx, rng):
    """Remove a cast to a local's own type, or add one (no conversion either way)."""
    exprs = _all_exprs(ctx)
    casts = [e for e in exprs if e.kind == "cast" and e.op == "cast"]
    rng.shuffle(casts)
    for e in casts:
        inner = e.kids[0]
        while inner.kind == "paren":
            inner = inner.kids[0]
        if inner.kind != "id":
            continue
        name = ctx.toks[inner.a].text
        typ = ctx.locals.get(name)
        cast_type = ctx.text(e.a + 1, _cast_close(ctx, e)).replace(" ", "")
        if typ and typ.replace(" ", "") == cast_type:
            return [(ctx.start(e.a), ctx.end(e.b), name)], "remove_cast", 0
    if rng.random() < 0.3:
        ids = [e for e in exprs if e.kind == "id" and ctx.locals.get(ctx.toks[e.a].text)]
        rng.shuffle(ids)
        for e in ids:
            if ctx.t(e.a - 1) in ("&", "++", "--") or ctx.t(e.b) in ASSIGN_LIKE:
                continue
            typ = ctx.locals[ctx.toks[e.a].text]
            return [(ctx.start(e.a), ctx.end(e.b), "(%s)%s" % (typ, ctx.etext(e)))], "add_cast", 2
    return None


ASSIGN_LIKE = cparse.ASSIGN_OPS | {"++", "--", "(", "[", ".", "->"}


def _cast_close(ctx, e):
    return cparse.match_close(ctx.toks, e.a)


def m_split_decl(ctx, rng):
    """`T a, b;` -> `T a; T b;` and `T a = e;` -> `T a; a = e;` (no conversion difference for scalars)."""
    decls = [s for s in ctx.body.walk() if s.kind == "decl"]
    rng.shuffle(decls)
    for s in decls:
        d = cparse.parse_decl(ctx.body, s)
        if not d or any(t.text in ("static", "const") for t in ctx.toks[s.a:s.b]):
            continue
        base = ctx.text(*d.base)
        indent = ctx.line_indent(ctx.start(s.a))
        if len(d.declarators) > 1:
            parts = [base + " " + ctx.text(*dd["span"]) + ";" for dd in d.declarators]
            return [(ctx.start(s.a), ctx.end(s.b), ("\n" + indent).join(parts))], "split_decl", 0
        dd = d.declarators[0]
        if dd["init"] and not dd["array"] and ctx.t(dd["init"][0]) != "{" and \
                is_scalar_type(ctx.locals.get(dd["name"])):
            head = ctx.text(s.a, dd["init"][0] - 1)
            new = "%s;\n%s%s = %s;" % (head, indent, dd["name"], ctx.text(*dd["init"]))
            return [(ctx.start(s.a), ctx.end(s.b), new)], "split_init", 0
    return None


def m_merge_init(ctx, rng):
    """`T a; a = e;` (adjacent) -> `T a = e;`."""
    for blk in _blocks_with_lists(ctx):
        for i in range(len(blk.children) - 1):
            s, n = blk.children[i], blk.children[i + 1]
            if s.kind != "decl" or n.kind != "expr":
                continue
            d = cparse.parse_decl(ctx.body, s)
            if not d or len(d.declarators) != 1 or d.declarators[0]["init"] or d.declarators[0]["array"]:
                continue
            name = d.declarators[0]["name"]
            if not is_scalar_type(ctx.locals.get(name)):
                continue
            e = ctx.expr(n.a, n.b - 1)
            if e is None or e.kind != "assign" or e.op != "=" or e.kids[0].kind != "id" or \
                    ctx.toks[e.kids[0].a].text != name or _uses(ctx, name, e.kids[1].a, e.kids[1].b):
                continue
            new = ctx.text(s.a, s.b - 1) + " = " + ctx.etext(e.kids[1]) + ";"
            return [(ctx.start(s.a), ctx.end(n.b), new)], "merge_init", 0
    return None


def m_move_decl(ctx, rng):
    """Sink an uninitialised declaration into the only non-loop block that uses it, or hoist one
    to the top of the function."""
    blocks = [s for s in ctx.body.walk() if s.kind == "block"]
    loops_bodies = set()
    switch_bodies = set()
    for s in ctx.body.walk():
        if s.kind in ("for", "while", "do"):
            loops_bodies.add(id(s.parts["body"]))
        elif s.kind == "switch":
            switch_bodies.add(id(s.parts["body"]))
    decls = []
    for blk in blocks:
        for s in blk.children:
            if s.kind == "decl":
                d = cparse.parse_decl(ctx.body, s)
                if d and len(d.declarators) == 1 and not d.declarators[0]["init"] and \
                        is_scalar_type(ctx.locals.get(d.declarators[0]["name"])) and \
                        not any(t.text == "static" for t in ctx.toks[s.a:s.b]):
                    decls.append((blk, s, d.declarators[0]["name"]))
    rng.shuffle(decls)
    for blk, s, name in decls:
        uses = _uses(ctx, name, 0, len(ctx.toks))
        uses = [u for u in uses if not (s.a <= u < s.b)]
        if not uses:
            continue
        if rng.random() < 0.5 and blk is not ctx.body.root:
            # hoist: name must not appear anywhere outside this block
            if any(not (blk.a <= u < blk.b) for u in uses):
                continue
            if sum(1 for t in ctx.toks if t.text == name) != len(uses) + 1:
                continue
            first = ctx.body.root.children[0] if ctx.body.root.children else None
            if first is None or any(t.kind == "pp" for t in ctx.toks[:s.b]):
                continue
            indent = ctx.line_indent(ctx.start(first.a))
            ds, de = ctx.start(s.a), ctx.end(s.b)
            ls = ctx.wrapped.rfind("\n", 0, ds)
            if ctx.wrapped[ls + 1:ds].strip() == "":
                ds = ls
            return [(ds, de, ""), (ctx.start(first.a), ctx.start(first.a), ctx.text(s.a, s.b) + "\n" + indent)], \
                "hoist_decl", 0
        # sink: all uses inside one child block (not a loop body) of blk that comes after s
        target = None
        for c in blocks:
            if c is blk or id(c) in loops_bodies or id(c) in switch_bodies or not (c.a > s.a and c.b <= blk.b):
                continue
            if all(c.a < u < c.b for u in uses):
                if target is None or (c.b - c.a) < (target.b - target.a):
                    target = c
        if target is None or not target.children:
            continue
        # the target must not sit inside a loop below blk
        inner_loop = any(id(x.parts["body"]) in loops_bodies and x.a > s.a and x.a <= target.a and x.b >= target.b
                         for x in ctx.body.walk() if x.kind in ("for", "while", "do"))
        if inner_loop:
            continue
        first = target.children[0]
        if first.kind == "opaque":
            continue
        indent = ctx.line_indent(ctx.start(first.a))
        ds, de = ctx.start(s.a), ctx.end(s.b)
        ls = ctx.wrapped.rfind("\n", 0, ds)
        if ctx.wrapped[ls + 1:ds].strip() == "":
            ds = ls
        return [(ds, de, ""), (ctx.start(first.a), ctx.start(first.a), ctx.text(s.a, s.b) + "\n" + indent)], \
            "sink_decl", 0
    return None


def m_split_assign(ctx, rng):
    """`x = a OP b;` <-> `x = a; x OP= b;` for a local x when a has x's type and b does not mention x."""
    for blk in _blocks_with_lists(ctx) + [s for s in ctx.body.walk() if s.kind == "block"]:
        kids = blk.children
        order = list(range(len(kids)))
        rng.shuffle(order)
        for i in order:
            s = kids[i]
            if s.kind != "expr":
                continue
            e = ctx.expr(s.a, s.b - 1)
            if e is None or e.kind != "assign" or e.kids[0].kind != "id":
                continue
            x = ctx.toks[e.kids[0].a].text
            if not ctx.is_local(x):
                continue
            typ = ctx.locals[x]
            rhs = e.kids[1]
            if e.op == "=" and rhs.kind == "binary" and rhs.op in ("+", "-", "*", "&", "|", "^", "<<", ">>"):
                a, b = rhs.kids
                if _uses(ctx, x, b.a, b.b):
                    continue
                if not (a.kind == "id" and ctx.locals.get(ctx.toks[a.a].text) == typ):
                    continue
                if not cparse.is_pure(a, ctx.toks):
                    continue
                indent = ctx.line_indent(ctx.start(s.a))
                new = "%s = %s;\n%s%s %s= %s;" % (x, ctx.etext(a), indent, x, rhs.op, ctx.etext(b))
                return [(ctx.start(s.a), ctx.end(s.b), new)], "split_assign", 1
            if e.op == "=" and i + 1 < len(kids) and kids[i + 1].kind == "expr":
                n = ctx.expr(kids[i + 1].a, kids[i + 1].b - 1)
                if n is None or n.kind != "assign" or n.op not in ("+=", "-=", "*=", "&=", "|=", "^=") or \
                        n.kids[0].kind != "id" or ctx.toks[n.kids[0].a].text != x:
                    continue
                if _uses(ctx, x, n.kids[1].a, n.kids[1].b):
                    continue
                if not (rhs.kind == "id" and ctx.locals.get(ctx.toks[rhs.a].text) == typ):
                    continue
                b = n.kids[1]
                bt = ctx.etext(b)
                if b.kind in ("binary", "ternary", "assign", "comma"):
                    bt = "(" + bt + ")"
                new = "%s = %s %s %s;" % (x, ctx.etext(rhs), n.op[0], bt)
                return [(ctx.start(s.a), ctx.end(kids[i + 1].b), new)], "merge_assign", 0
    return None


def m_ternary(ctx, rng):
    """`x = c ? a : b;` <-> `if (c) x = a; else x = b;` for a pure lvalue x."""
    stmts = list(ctx.body.walk())
    rng.shuffle(stmts)
    for s in stmts:
        if s.kind == "expr":
            e = ctx.expr(s.a, s.b - 1)
            if e is None or e.kind != "assign" or e.op != "=" or e.kids[1].kind != "ternary":
                continue
            if not cparse.is_pure(e.kids[0], ctx.toks):
                continue
            c, a, b = e.kids[1].kids
            lv = ctx.etext(e.kids[0])
            indent = ctx.line_indent(ctx.start(s.a))
            u = ctx.unit
            new = "if (%s) {\n%s%s%s = %s;\n%s} else {\n%s%s%s = %s;\n%s}" % (
                ctx.etext(c), indent, u, lv, ctx.etext(a), indent, indent, u, lv, ctx.etext(b), indent)
            return [(ctx.start(s.a), ctx.end(s.b), new)], "ternary_to_if", 1
        if s.kind == "if" and "orelse" in s.parts:
            bodies = []
            for part in (s.parts["body"], s.parts["orelse"]):
                inner = part
                if inner.kind == "block" and len(inner.children) == 1:
                    inner = inner.children[0]
                if inner.kind != "expr":
                    break
                e = ctx.expr(inner.a, inner.b - 1)
                if e is None or e.kind != "assign" or e.op != "=":
                    break
                bodies.append(e)
            if len(bodies) != 2:
                continue
            l1, l2 = ctx.etext(bodies[0].kids[0]), ctx.etext(bodies[1].kids[0])
            if l1.replace(" ", "") != l2.replace(" ", "") or not cparse.is_pure(bodies[0].kids[0], ctx.toks):
                continue
            # only for a local scalar target: the conversion of both arms then matches
            if bodies[0].kids[0].kind != "id" or not ctx.is_local(l1):
                continue
            c = ctx.text(*s.parts["cond"])
            new = "%s = %s ? %s : %s;" % (l1, c, ctx.etext(bodies[0].kids[1]), ctx.etext(bodies[1].kids[1]))
            return [(ctx.start(s.a), ctx.end(s.b), new)], "if_to_ternary", 1
    return None


def m_chain(ctx, rng):
    """`a = b = c;` <-> `b = c; a = b;` for pure locals/fields."""
    for blk in _blocks_with_lists(ctx) + [s for s in ctx.body.walk() if s.kind == "block"]:
        kids = blk.children
        for i, s in enumerate(kids):
            if s.kind != "expr":
                continue
            e = ctx.expr(s.a, s.b - 1)
            if e is None or e.kind != "assign" or e.op != "=":
                continue
            inner = e.kids[1]
            if inner.kind == "assign" and inner.op == "=" and cparse.is_pure(e.kids[0], ctx.toks) and \
                    cparse.is_pure(inner.kids[0], ctx.toks) and inner.kids[0].kind == "id":
                indent = ctx.line_indent(ctx.start(s.a))
                new = "%s;\n%s%s = %s;" % (ctx.etext(inner), indent, ctx.etext(e.kids[0]), ctx.etext(inner.kids[0]))
                return [(ctx.start(s.a), ctx.end(s.b), new)], "split_chain", 0
    return None


def m_signedness(ctx, rng):
    """Flip a local integer between signed and unsigned when every use is sign-agnostic."""
    names = [n for n, t in ctx.locals.items() if t and ctx.is_local(n) and n not in ctx.params]
    rng.shuffle(names)
    allowed_after = {";", ")", "]", ",", "++", "--", "+=", "-=", "==", "!=", "&", "|", "^", "&=", "|=", "^="}
    for name in names:
        typ = ctx.locals[name]
        new_type = None
        for s_, u_ in SIGN_PAIRS:
            if typ == s_:
                new_type = u_
            elif typ == u_:
                new_type = s_
        if new_type is None:
            continue
        if typ not in ("int", "unsigned int", "LegoS32", "LegoU32", "long", "unsigned long"):
            continue  # narrower types promote differently
        ok = True
        decl_tok = None
        for i, t in enumerate(ctx.toks):
            if t.kind != "id" or t.text != name or ctx.t(i - 1) in (".", "->", "::"):
                continue
            prev, nxt = ctx.t(i - 1), ctx.t(i + 1)
            if decl_tok is None and (prev == typ.split()[-1]):
                decl_tok = i
                if nxt == "=":
                    ok = False  # initialiser type unknown
                continue
            if nxt in ("++", "--") or prev in ("++", "--"):
                continue
            if nxt in ("+=", "-=", "==", "!=") and ctx.toks[i + 2].kind == "num" and ctx.t(i + 3) in (";", ")"):
                continue
            if nxt == "=" and ctx.toks[i + 2].kind == "num" and ctx.t(i + 3) in (";", ","):
                continue
            ok = False
            break
        if not ok or decl_tok is None:
            continue
        # replace the declaration's base type (single-declarator declarations only)
        for s in ctx.body.walk():
            if s.kind == "decl" and s.a <= decl_tok < s.b:
                d = cparse.parse_decl(ctx.body, s)
                if d and len(d.declarators) == 1:
                    return [(ctx.start(d.base[0]), ctx.end(d.base[1]), new_type)], "signedness", 1
    return None


MUTATIONS = [
    (m_swap_stmts, 6), (m_swap_operands, 3), (m_flip_if, 2), (m_cond_style, 3), (m_incdec, 2),
    (m_loop, 2), (m_index_pointer, 1), (m_inline_temp, 3), (m_return_temp, 1), (m_cast, 1),
    (m_split_decl, 2), (m_merge_init, 2), (m_move_decl, 3), (m_split_assign, 2), (m_ternary, 1),
    (m_chain, 1), (m_signedness, 1),
]


def random_mutation(body_text, type_names, params, ret_type, rng, tries=12):
    """Apply one random mutation; returns (new body text, name, cost) or None."""
    try:
        ctx = Ctx(body_text, type_names, params, ret_type)
    except (ParseError, IndexError, RecursionError):
        return None
    funcs = [f for f, _ in MUTATIONS]
    weights = [w for _, w in MUTATIONS]
    for _ in range(tries):
        f = rng.choices(funcs, weights)[0]
        try:
            r = f(ctx, rng)
        except (ParseError, IndexError, KeyError, RecursionError):
            r = None
        if not r:
            continue
        edits, name, cost = r
        new = ctx.apply(edits)
        if new is None or new == body_text:
            continue
        return new, name, cost
    return None
