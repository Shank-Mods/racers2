"""Find a function's source file and definition from its annotation."""
import os
import re

import config
import cparse

_INDEX = None
_TYPES = None


def annotation_index():
    """{address: path} for every FUNCTION/STUB annotation under LEGO Racers 2/src (.cpp files)."""
    global _INDEX
    if _INDEX is None:
        _INDEX = {}
        for dp, _, files in os.walk(os.path.join(config.SRC_ROOT, "src")):
            for fn in files:
                if not fn.endswith(".cpp"):
                    continue
                path = os.path.join(dp, fn)
                with open(path, encoding="latin-1") as f:
                    text = f.read()
                for m in cparse.ANNOTATION.finditer(text):
                    _INDEX.setdefault(int(m.group(2), 16), path)
    return _INDEX


def type_names():
    """Class, struct, enum and typedef names declared in the project's headers and sources."""
    global _TYPES
    if _TYPES is None:
        names = set()
        pat = re.compile(r"\b(?:struct|class|union|enum)\s+(\w+)|\btypedef\b[^;{]*?(\w+)\s*;")
        for base in (os.path.join(config.SRC_ROOT, "include"), os.path.join(config.ROOT, "util"),
                     os.path.join(config.SRC_ROOT, "src")):
            for dp, _, files in os.walk(base):
                for fn in files:
                    if fn.endswith((".h", ".cpp")):
                        with open(os.path.join(dp, fn), encoding="latin-1") as f:
                            for m in pat.finditer(f.read()):
                                names.add(m.group(1) or m.group(2))
        names.discard(None)
        _TYPES = names
    return _TYPES


_UNION = None


def union_members():
    """Names of every member declared inside a union in the project (they may overlap other members)."""
    global _UNION
    if _UNION is None:
        names = set()
        for base in (os.path.join(config.SRC_ROOT, "include"), os.path.join(config.ROOT, "util"),
                     os.path.join(config.SRC_ROOT, "src")):
            for dp, _, files in os.walk(base):
                for fn in files:
                    if not fn.endswith((".h", ".cpp")):
                        continue
                    with open(os.path.join(dp, fn), encoding="latin-1") as f:
                        text = f.read()
                    for m in re.finditer(r"\bunion\b[^{;]*\{", text):
                        depth, i = 1, m.end()
                        while i < len(text) and depth:
                            depth += {"{": 1, "}": -1}.get(text[i], 0)
                            i += 1
                        for d in re.finditer(r"(\w+)\s*(?:\[[^\]]*\])?\s*;", text[m.end():i]):
                            names.add(d.group(1))
        _UNION = names
    return _UNION


class FunctionSource:
    """One function inside its translation unit: text = prefix + body + suffix."""

    def __init__(self, address, path=None):
        self.address = address
        self.path = path or annotation_index().get(address)
        if self.path is None:
            raise KeyError("no annotation for 0x%08x" % address)
        with open(self.path, encoding="latin-1", newline="") as f:
            self.text = f.read()
        loc = cparse.find_function(self.text, address)
        if loc is None:
            raise KeyError("definition of 0x%08x not found in %s" % (address, self.path))
        sig_start, body_open, body_close = loc
        self.prefix = self.text[:body_open + 1]
        self.body = self.text[body_open + 1:body_close]
        self.suffix = self.text[body_close:]
        self.signature = self.text[sig_start:body_open]

    def unit(self, body=None, prefix=None):
        return (self.prefix if prefix is None else prefix) + (self.body if body is None else body) + self.suffix

    def full_function(self, body=None):
        return self.signature + "{" + (self.body if body is None else body) + "}"
