"""A small C++ (VC6-era, C++98) tokenizer and parser for function bodies.

It is not a compiler front end: it recognises statements and expressions well
enough to find operand and statement boundaries for source mutations. When it
cannot parse something it says so (ParseError) and the caller skips that part.
Token positions are character offsets into the parsed text, so a mutation is a
text splice that keeps comments and formatting elsewhere untouched.
"""
import re

KEYWORDS = {
    "if", "else", "for", "while", "do", "switch", "case", "default", "return", "break", "continue",
    "goto", "sizeof", "new", "delete", "this", "operator", "typedef", "struct", "class", "union",
    "enum", "const", "volatile", "static", "extern", "register", "inline", "__inline", "__forceinline",
    "unsigned", "signed", "void", "char", "short", "int", "long", "float", "double", "bool",
    "__int64", "__asm", "_asm", "asm", "true", "false", "static_cast", "reinterpret_cast",
    "const_cast", "dynamic_cast", "template", "typename", "virtual", "public", "private", "protected",
    "try", "catch", "throw", "namespace", "using",
}
BUILTIN_TYPES = {"unsigned", "signed", "void", "char", "short", "int", "long", "float", "double", "bool",
                 "__int64", "const", "volatile", "struct", "class", "union", "enum"}

_PUNCT = sorted(""">>= <<= ->* ... :: -> ++ -- << >> <= >= == != && || += -= *= /= %= &= |= ^=
- + * / % & | ^ ~ ! = < > ? : ; , . ( ) { } [ ]""".split(), key=len, reverse=True)
_ID = re.compile(r"[A-Za-z_]\w*")
_NUM = re.compile(r"(?:0[xX][0-9a-fA-F]+|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)[uUlLfF]*")
_STR = re.compile(r'L?"(?:\\.|[^"\\\n])*"')
_CHR = re.compile(r"L?'(?:\\.|[^'\\\n])*'")
# Conditions that are false in the VC6 build (the port's host layer).
_INACTIVE_IF = re.compile(r"#\s*if\s+LR2_PLATFORM_LAYER\s*$")
_PP_LINE = re.compile(r"^[ \t]*#[ \t]*(\w+)", re.M)


def _skip_inactive_branch(text, pos, end):
    """End of the line before the #else/#elif/#endif closing the branch that starts at pos."""
    depth = 0
    for m in _PP_LINE.finditer(text, pos, end):
        word = m.group(1)
        if word in ("if", "ifdef", "ifndef"):
            depth += 1
        elif word == "endif":
            if depth == 0:
                return m.start() - 1
            depth -= 1
        elif word in ("else", "elif") and depth == 0:
            return m.start() - 1
    raise ParseError("unterminated #if")


class ParseError(Exception):
    pass


class Tok:
    __slots__ = ("kind", "text", "start", "end")

    def __init__(self, kind, text, start, end):
        self.kind, self.text, self.start, self.end = kind, text, start, end

    def __repr__(self):
        return "Tok(%s,%r)" % (self.kind, self.text)


def tokenize(text, start=0, end=None):
    """Code tokens of text[start:end]: id, num, str, chr, op, pp (a whole preprocessor line)."""
    end = len(text) if end is None else end
    toks = []
    i = start
    line_start = True
    while i < end:
        c = text[i]
        if c in " \t\r":
            i += 1
            continue
        if c == "\n":
            i += 1
            line_start = True
            continue
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = end if j < 0 else j
            continue
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            if j < 0:
                raise ParseError("unterminated comment")
            i = j + 2
            continue
        if c == "#" and line_start:
            j = i
            while True:
                k = text.find("\n", j)
                if k < 0:
                    k = end
                    break
                if text[k - 1] == "\\" or (text[k - 1] == "\r" and text[k - 2] == "\\"):
                    j = k + 1
                    continue
                break
            if _INACTIVE_IF.match(text[i:k]):
                # The branch VC6 never compiles (the port's host layer):
                # one opaque token up to its #else/#endif, so brackets that
                # are only balanced across both branches still parse.
                k = _skip_inactive_branch(text, k, end)
            toks.append(Tok("pp", text[i:k], i, k))
            i = k
            continue
        line_start = False
        m = _ID.match(text, i)
        if m:
            if m.group() == "L" and i + 1 < end and text[i + 1] in "\"'":
                m = None
            else:
                toks.append(Tok("id", m.group(), i, m.end()))
                i = m.end()
                continue
        if c.isdigit() or (c == "." and i + 1 < end and text[i + 1].isdigit()):
            m = _NUM.match(text, i)
            toks.append(Tok("num", m.group(), i, m.end()))
            i = m.end()
            continue
        m = _STR.match(text, i)
        if m:
            toks.append(Tok("str", m.group(), i, m.end()))
            i = m.end()
            continue
        m = _CHR.match(text, i)
        if m:
            toks.append(Tok("chr", m.group(), i, m.end()))
            i = m.end()
            continue
        for p in _PUNCT:
            if text.startswith(p, i):
                toks.append(Tok("op", p, i, i + len(p)))
                i += len(p)
                break
        else:
            raise ParseError("bad character %r at %d" % (c, i))
    return toks


def match_close(toks, i):
    """Index of the bracket closing toks[i] ((, [ or {)."""
    pairs = {"(": ")", "[": "]", "{": "}"}
    stack = []
    for j in range(i, len(toks)):
        t = toks[j].text if toks[j].kind == "op" else None
        if t in pairs:
            stack.append(pairs[t])
        elif t in (")", "]", "}"):
            if not stack or stack.pop() != t:
                raise ParseError("unbalanced %s" % t)
            if not stack:
                return j
    raise ParseError("unclosed bracket")


# ---------------------------------------------------------------- functions

ANNOTATION = re.compile(r"^[ \t]*//[ \t]*(FUNCTION|STUB):[ \t]*LEGORACERS2[ \t]+(0x[0-9a-fA-F]+)", re.M)


def find_function(text, address):
    """(sig_start, body_open, body_close) character offsets for the function annotated
    with `address`, where text[body_open] == '{' and text[body_close] == '}'."""
    for m in ANNOTATION.finditer(text):
        if int(m.group(2), 16) != address:
            continue
        # skip further annotation/comment lines
        pos = m.end()
        toks = tokenize(text, pos, min(len(text), pos + 200000))
        # the definition: tokens up to the first top-level '{' not preceded by '='
        depth = 0
        for k, t in enumerate(toks):
            if t.kind == "pp":
                continue
            if t.text in ("(", "["):
                depth += 1
            elif t.text in (")", "]"):
                depth -= 1
            elif t.text == ";" and depth == 0:
                break  # a declaration, not a definition
            elif t.text == "{" and depth == 0:
                close = match_close(toks, k)
                sig_start = toks[0].start
                return sig_start, t.start, toks[close].start
        return None
    return None


# ---------------------------------------------------------------- statements

class Stmt:
    """kind: block, if, for, while, do, switch, label, return, jump, decl, expr, empty, opaque.
    a/b: token index span [a, b) in the token list. Sub-spans in `parts`."""

    def __init__(self, kind, a, b, **parts):
        self.kind, self.a, self.b = kind, a, b
        self.parts = parts
        self.children = []  # direct sub-statements (block contents or bodies)

    def __repr__(self):
        return "Stmt(%s,%d,%d)" % (self.kind, self.a, self.b)


class Body:
    """A parsed function body. toks are code tokens of text[open+1:close]."""

    def __init__(self, text, open_pos, close_pos):
        self.text = text
        self.toks = tokenize(text, open_pos + 1, close_pos)
        self.root = Stmt("block", 0, len(self.toks))
        self.root.children = self._parse_list(0, len(self.toks))

    # --- helpers
    def t(self, i):
        return self.toks[i].text if i < len(self.toks) else None

    def span_text(self, a, b):
        if a >= b:
            return ""
        return self.text[self.toks[a].start:self.toks[b - 1].end]

    def _close(self, i):
        return match_close(self.toks, i)

    def _parse_list(self, a, b):
        out = []
        i = a
        while i < b:
            s = self._parse_stmt(i, b)
            out.append(s)
            i = s.b
        return out

    def _find_semicolon(self, i, b):
        depth = 0
        while i < b:
            tok = self.toks[i]
            if tok.kind == "op":
                if tok.text in "([{":
                    depth += 1
                elif tok.text in ")]}":
                    depth -= 1
                    if depth < 0:
                        raise ParseError("unbalanced")
                elif tok.text == ";" and depth == 0:
                    return i
            i += 1
        raise ParseError("missing ;")

    def _parse_stmt(self, i, b):
        tok = self.toks[i]
        t = tok.text
        if tok.kind == "pp":
            return Stmt("opaque", i, i + 1)
        if t == "{":
            j = self._close(i)
            s = Stmt("block", i, j + 1)
            s.children = self._parse_list(i + 1, j)
            return s
        if t == ";":
            return Stmt("empty", i, i + 1)
        if tok.kind == "id":
            if t in ("if", "while", "switch"):
                if self.t(i + 1) != "(":
                    raise ParseError(t)
                c = self._close(i + 1)
                body = self._parse_stmt(c + 1, b)
                end = body.b
                s = Stmt(t, i, end, cond=(i + 2, c), body=body)
                s.children = [body]
                if t == "if" and self.t(end) == "else":
                    other = self._parse_stmt(end + 1, b)
                    s.parts["orelse"] = other
                    s.children.append(other)
                    s.b = other.b
                return s
            if t == "for":
                if self.t(i + 1) != "(":
                    raise ParseError("for")
                c = self._close(i + 1)
                s1 = self._find_semicolon(i + 2, c)
                s2 = self._find_semicolon(s1 + 1, c)
                body = self._parse_stmt(c + 1, b)
                s = Stmt("for", i, body.b, init=(i + 2, s1), cond=(s1 + 1, s2), step=(s2 + 1, c), body=body)
                s.children = [body]
                return s
            if t == "do":
                body = self._parse_stmt(i + 1, b)
                if self.t(body.b) != "while" or self.t(body.b + 1) != "(":
                    raise ParseError("do")
                c = self._close(body.b + 1)
                if self.t(c + 1) != ";":
                    raise ParseError("do ;")
                s = Stmt("do", i, c + 2, cond=(body.b + 2, c), body=body)
                s.children = [body]
                return s
            if t in ("case", "default"):
                j = i + 1
                depth = 0
                while j < b:
                    x = self.toks[j].text
                    if x in "([":
                        depth += 1
                    elif x in ")]":
                        depth -= 1
                    elif x == ":" and depth == 0:
                        break
                    j += 1
                return Stmt("label", i, j + 1)
            if t in ("return", "break", "continue", "goto"):
                j = self._find_semicolon(i, b)
                return Stmt("return" if t == "return" else "jump", i, j + 1, word=t)
            if t in ("__asm", "_asm", "asm"):
                if self.t(i + 1) == "{":
                    j = self._close(i + 1)
                    return Stmt("opaque", i, j + 1)
                # one-line __asm: up to the end of the source line
                line_end = self.text.find("\n", tok.end)
                j = i + 1
                while j < b and self.toks[j].start < line_end:
                    j += 1
                return Stmt("opaque", i, j)
            if t in ("try", "catch", "throw", "typedef", "struct", "class", "union", "enum"):
                raise ParseError(t)
            if self.t(i + 1) == ":" and t not in KEYWORDS:
                return Stmt("label", i, i + 2)
        j = self._find_semicolon(i, b)
        kind = "decl" if self.looks_like_decl(i, j) else "expr"
        return Stmt(kind, i, j + 1)

    def looks_like_decl(self, a, b):
        """Heuristic: `[static|const] Type [::Type] [*|&]* name [= ... | [..] | (..)] , ...`."""
        i = a
        names = 0
        saw_builtin = False
        while i < b and self.toks[i].kind == "id" and self.t(i) in ("static", "const", "volatile", "register",
                                                                     "unsigned", "signed", "struct", "class",
                                                                     "enum", "union"):
            saw_builtin = saw_builtin or self.t(i) in BUILTIN_TYPES
            i += 1
        while i < b:
            tok = self.toks[i]
            if tok.kind == "id" and (tok.text not in KEYWORDS or tok.text in BUILTIN_TYPES):
                names += 1
                if tok.text in BUILTIN_TYPES:
                    saw_builtin = True
                i += 1
                if self.t(i) == "::":
                    i += 1
                    names -= 1
                    continue
                if self.t(i) == "<":  # template arguments
                    depth = 0
                    while i < b:
                        if self.t(i) == "<":
                            depth += 1
                        elif self.t(i) == ">":
                            depth -= 1
                            if depth == 0:
                                i += 1
                                break
                        i += 1
                continue
            if tok.text in ("*", "&") and names >= 1:
                i += 1
                while i < b and self.t(i) in ("*", "&", "const"):
                    i += 1
                if i < b and self.toks[i].kind == "id" and self.t(i) not in KEYWORDS:
                    return self.t(i + 1) in ("=", ";", ",", "[", ")", None) or i + 1 == b
                return False
            break
        if names >= 2 or (saw_builtin and names >= 1):
            return i == b or self.t(i) in ("=", ";", ",", "[", "(")
        return False

    def walk(self, stmt=None):
        stmt = stmt or self.root
        yield stmt
        for c in stmt.children:
            yield from self.walk(c)

    def blocks(self):
        return [s for s in self.walk() if s.kind == "block"]


# ---------------------------------------------------------------- declarations

class Decl:
    """A simple declaration statement: one or more declarators sharing a base type."""

    def __init__(self, base, declarators, stmt):
        self.base = base  # token span of the base type (a, b)
        self.declarators = declarators  # list of dict(name, name_idx, ptr, init, array, span)
        self.stmt = stmt


def parse_decl(body, stmt):
    """Split a decl statement into base type and declarators, or None."""
    toks = body.toks
    a, b = stmt.a, stmt.b - 1  # b: the ';'
    # base type: leading qualifiers and identifiers up to the last identifier before a declarator
    i = a
    while i < b and toks[i].kind == "id" and toks[i].text in ("static", "const", "volatile", "register",
                                                               "unsigned", "signed", "struct", "class",
                                                               "enum", "union"):
        i += 1
    if i < b and toks[i].kind == "id":
        i += 1
        while i < b and toks[i].text == "::" and i + 1 < b:
            i += 2
        if i < b and toks[i].text == "<":
            return None
    while i < b and toks[i].kind == "id" and toks[i].text in BUILTIN_TYPES | {"const", "volatile"}:
        i += 1
    base = (a, i)
    if base[0] == base[1]:
        return None
    decls = []
    while i < b:
        start = i
        ptr = []
        while i < b and toks[i].text in ("*", "&", "const"):
            ptr.append(toks[i].text)
            i += 1
        if i >= b or toks[i].kind != "id" or toks[i].text in KEYWORDS:
            return None
        name_idx = i
        i += 1
        array = None
        init = None
        if i < b and toks[i].text == "[":
            c = match_close(toks, i)
            array = (i, c + 1)
            i = c + 1
        if i < b and toks[i].text == "(":
            return None  # constructor call or function declaration
        if i < b and toks[i].text == "=":
            j = i + 1
            depth = 0
            while j < b:
                x = toks[j].text
                if x in "([{":
                    depth += 1
                elif x in ")]}":
                    depth -= 1
                elif x == "," and depth == 0:
                    break
                j += 1
            init = (i + 1, j)
            i = j
        decls.append(dict(name=toks[name_idx].text, name_idx=name_idx, ptr=ptr, array=array,
                          init=init, span=(start, i)))
        if i < b and toks[i].text == ",":
            i += 1
            continue
        if i != b:
            return None
    if not decls:
        return None
    return Decl(base, decls, stmt)


def collect_locals(body, params=None):
    """{name: type text} of simple scalar locals (and parameters); name -> None when ambiguous."""
    out = dict(params or {})
    for s in body.walk():
        decl = None
        if s.kind == "decl":
            decl = parse_decl(body, s)
        if not decl:
            continue
        base = body.span_text(*decl.base)
        for d in decl.declarators:
            if d["array"]:
                typ = None
            else:
                typ = (base + " " + "".join(d["ptr"])).strip() if d["ptr"] else base
                typ = typ.replace("static ", "") if not typ.startswith("static") else None
            out[d["name"]] = None if d["name"] in out else typ
    return out


def parse_params(sig_text):
    """{name: type} from a function signature's parameter list."""
    out = {}
    try:
        toks = tokenize(sig_text)
    except ParseError:
        return out
    opens = [i for i, t in enumerate(toks) if t.text == "("]
    if not opens:
        return out
    # the parameter list is the last top-level parenthesis group
    i = None
    depth = 0
    for k, t in enumerate(toks):
        if t.text == "(":
            if depth == 0:
                i = k
            depth += 1
        elif t.text == ")":
            depth -= 1
    if i is None:
        return out
    try:
        c = match_close(toks, i)
    except ParseError:
        return out
    groups = [[]]
    depth = 0
    for t in toks[i + 1:c]:
        if t.text in "([":
            depth += 1
        elif t.text in ")]":
            depth -= 1
        if t.text == "," and depth == 0:
            groups.append([])
        else:
            groups[-1].append(t)
    for g in groups:
        if len(g) >= 2 and g[-1].kind == "id" and g[-1].text not in KEYWORDS:
            out[g[-1].text] = " ".join(x.text for x in g[:-1]).replace(" *", "*").replace("* ", "*")
    return out


def return_type(sig_text):
    """Return type text of a free or member function signature, or None for void/ctors."""
    try:
        toks = tokenize(sig_text)
    except ParseError:
        return None
    k = next((i for i, t in enumerate(toks) if t.text == "("), None)
    if k is None or k < 2:
        return None
    # name is toks[k-1], possibly qualified A::B
    j = k - 1
    while j >= 2 and toks[j - 1].text == "::":
        j -= 2
    words = [t.text for t in toks[:j] if t.text not in ("static", "inline", "__inline", "__forceinline",
                                                        "LR2_FORCEINLINE", "virtual", "__fastcall",
                                                        "__stdcall", "__cdecl", "__thiscall", "extern")]
    if not words or words == ["void"]:
        return None
    return " ".join(words).replace(" *", "*")


# ---------------------------------------------------------------- expressions

BINARY_PREC = {
    "*": 13, "/": 13, "%": 13, "+": 12, "-": 12, "<<": 11, ">>": 11,
    "<": 10, "<=": 10, ">": 10, ">=": 10, "==": 9, "!=": 9, "&": 8, "^": 7, "|": 6,
    "&&": 5, "||": 4,
}
ASSIGN_OPS = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="}
CAST_WORDS = BUILTIN_TYPES | {"const", "volatile", "struct", "class", "union", "enum"}


class Expr:
    """kind: id, num, str, paren, call, index, member, postfix, unary, cast, binary, ternary, assign,
    comma, sizeof, other. a/b: token span. kids: sub-expressions. op: operator text."""

    __slots__ = ("kind", "a", "b", "kids", "op")

    def __init__(self, kind, a, b, kids=(), op=None):
        self.kind, self.a, self.b, self.kids, self.op = kind, a, b, list(kids), op

    def walk(self):
        yield self
        for k in self.kids:
            yield from k.walk()

    def __repr__(self):
        return "Expr(%s,%s,%d,%d)" % (self.kind, self.op, self.a, self.b)


class ExprParser:
    def __init__(self, body, type_names=()):
        self.body = body
        self.toks = body.toks
        self.type_names = set(type_names)

    def parse(self, a, b):
        self.end = b
        self.i = a
        e = self.comma()
        if self.i != b:
            raise ParseError("trailing tokens")
        return e

    def peek(self, k=0):
        j = self.i + k
        return self.toks[j].text if j < self.end else None

    def comma(self):
        a = self.i
        e = self.assign()
        if self.peek() == ",":
            kids = [e]
            while self.peek() == ",":
                self.i += 1
                kids.append(self.assign())
            return Expr("comma", a, self.i, kids, ",")
        return e

    def assign(self):
        a = self.i
        lhs = self.ternary()
        op = self.peek()
        if op in ASSIGN_OPS:
            self.i += 1
            rhs = self.assign()
            return Expr("assign", a, self.i, [lhs, rhs], op)
        return lhs

    def ternary(self):
        a = self.i
        c = self.binary(0)
        if self.peek() == "?":
            self.i += 1
            x = self.assign()
            if self.peek() != ":":
                raise ParseError("?:")
            self.i += 1
            y = self.assign()
            return Expr("ternary", a, self.i, [c, x, y], "?")
        return c

    def binary(self, min_prec):
        a = self.i
        lhs = self.unary()
        while True:
            op = self.peek()
            prec = BINARY_PREC.get(op)
            if prec is None or prec <= min_prec - 1 or prec < min_prec:
                return lhs
            self.i += 1
            rhs = self.binary(prec + 1)
            lhs = Expr("binary", a, self.i, [lhs, rhs], op)

    def is_type_start(self, j, close):
        """Is toks[j:close] a type name (for a C-style cast)?"""
        toks = self.toks[j:close]
        if not toks:
            return False
        if any(t.kind not in ("id", "op") for t in toks):
            return False
        if any(t.kind == "op" and t.text not in ("*", "&", "::") for t in toks):
            return False
        words = [t.text for t in toks if t.kind == "id"]
        if not words:
            return False
        if any(w in CAST_WORDS for w in words):
            return True
        if toks[-1].text in ("*", "&"):
            return True
        if len(words) == 1:
            w = words[0]
            return w in self.type_names or w.startswith("Lego") or w in (
                "DWORD", "WORD", "BYTE", "BOOL", "UINT", "LONG", "HRESULT", "HANDLE", "HWND", "LPVOID",
                "FLOAT", "INT", "ULONG", "USHORT", "UCHAR", "SHORT", "CHAR", "LPSTR", "LPCSTR", "size_t",
                "undefined", "undefined2", "undefined4", "D3DCOLOR")
        return False

    def unary(self):
        a = self.i
        t = self.peek()
        if t is None:
            raise ParseError("eof")
        if t in ("-", "+", "!", "~", "*", "&", "++", "--"):
            self.i += 1
            e = self.unary()
            return Expr("unary", a, self.i, [e], t)
        if t == "sizeof":
            self.i += 1
            if self.peek() == "(":
                c = match_close(self.toks, self.i)
                self.i = c + 1
                return Expr("sizeof", a, self.i, [], "sizeof")
            e = self.unary()
            return Expr("sizeof", a, self.i, [e], "sizeof")
        if t in ("new", "delete"):
            raise ParseError("new/delete")
        if t == "(":
            c = match_close(self.toks, self.i)
            if c + 1 < self.end and self.is_type_start(self.i + 1, c):
                nxt = self.toks[c + 1]
                starts_operand = nxt.kind in ("id", "num", "str", "chr") or nxt.text in ("(", "!", "~")
                ambiguous = nxt.text in ("*", "&", "-", "+", "++", "--")
                if starts_operand or ambiguous:
                    self.i = c + 1
                    e = self.unary()
                    return Expr("cast", a, self.i, [e], "cast")
        return self.postfix()

    def postfix(self):
        a = self.i
        e = self.primary()
        while True:
            t = self.peek()
            if t == "(":
                c = match_close(self.toks, self.i)
                args = []
                if c > self.i + 1:
                    sub = ExprParser(self.body, self.type_names)
                    inner = sub.parse(self.i + 1, c)
                    args = inner.kids if inner.kind == "comma" else [inner]
                self.i = c + 1
                e = Expr("call", a, self.i, [e] + args, "()")
            elif t == "[":
                c = match_close(self.toks, self.i)
                sub = ExprParser(self.body, self.type_names)
                idx = sub.parse(self.i + 1, c)
                self.i = c + 1
                e = Expr("index", a, self.i, [e, idx], "[]")
            elif t in (".", "->"):
                self.i += 1
                if self.peek() is None or self.toks[self.i].kind != "id":
                    raise ParseError("member")
                self.i += 1
                while self.peek() == "::":
                    self.i += 2
                e = Expr("member", a, self.i, [e], t)
            elif t in ("++", "--"):
                self.i += 1
                e = Expr("postfix", a, self.i, [e], t)
            else:
                return e

    def primary(self):
        a = self.i
        if self.i >= self.end:
            raise ParseError("eof")
        tok = self.toks[self.i]
        if tok.text == "(":
            c = match_close(self.toks, self.i)
            sub = ExprParser(self.body, self.type_names)
            inner = sub.parse(self.i + 1, c)
            self.i = c + 1
            return Expr("paren", a, self.i, [inner], "()")
        if tok.kind == "num" or tok.kind == "chr":
            self.i += 1
            return Expr("num", a, self.i)
        if tok.kind == "str":
            while self.i < self.end and self.toks[self.i].kind == "str":
                self.i += 1
            return Expr("str", a, self.i)
        if tok.text in ("static_cast", "reinterpret_cast", "const_cast", "dynamic_cast"):
            self.i += 1
            if self.peek() != "<":
                raise ParseError("cast<")
            depth = 0
            while self.i < self.end:
                if self.peek() == "<":
                    depth += 1
                elif self.peek() == ">":
                    depth -= 1
                    if depth == 0:
                        self.i += 1
                        break
                self.i += 1
            if self.peek() != "(":
                raise ParseError("cast(")
            c = match_close(self.toks, self.i)
            sub = ExprParser(self.body, self.type_names)
            inner = sub.parse(self.i + 1, c)
            self.i = c + 1
            return Expr("cast", a, self.i, [inner], "named_cast")
        if tok.text == "::":
            self.i += 1
            tok = self.toks[self.i] if self.i < self.end else None
            if tok is None or tok.kind != "id":
                raise ParseError("::")
        if tok.kind == "id":
            if tok.text in KEYWORDS and tok.text not in ("this", "true", "false") and \
                    tok.text not in BUILTIN_TYPES:
                raise ParseError("keyword %s" % tok.text)
            self.i += 1
            while self.peek() == "::" and self.i + 1 < self.end and self.toks[self.i + 1].kind == "id":
                self.i += 2
            if self.peek() == "::" and self.peek(1) == "~":
                raise ParseError("dtor")
            if tok.text in BUILTIN_TYPES and self.peek() == "(":
                # functional cast int(x)
                c = match_close(self.toks, self.i)
                sub = ExprParser(self.body, self.type_names)
                inner = sub.parse(self.i + 1, c)
                self.i = c + 1
                return Expr("cast", a, self.i, [inner], "fcast")
            return Expr("id", a, self.i)
        raise ParseError("unexpected %r" % tok.text)


def is_pure(expr, toks):
    """No calls, assignments, increments, new/delete or volatile access."""
    for e in expr.walk():
        if e.kind in ("call", "assign") or e.kind == "postfix":
            return False
        if e.kind == "unary" and e.op in ("++", "--"):
            return False
    return True


def identifiers(expr, toks):
    """Plain identifiers read in expr (not member names after . or ->)."""
    out = set()
    for e in expr.walk():
        if e.kind == "id":
            out.add(toks[e.a].text if toks[e.a].text != "::" else toks[e.a + 1].text)
    return out
