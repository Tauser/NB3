"""Minimal KiCad S-expression reader/writer and symbol-library access.

Used by the schematic generators in this folder; no dependency outside the
Python standard library.
"""
import os
import re

KICAD_SYMBOLS = os.environ.get(
    "KICAD9_SYMBOL_DIR", r"C:\Program Files\KiCad\9.0\share\kicad\symbols")

_TOKEN = re.compile(r'\s*(?:(\()|(\))|("(?:\\.|[^"\\])*")|([^\s()"]+))')


def parse(text):
    """Parse an S-expression into nested lists; strings keep their quotes."""
    stack, cur, pos = [], [], 0
    while True:
        m = _TOKEN.match(text, pos)
        if not m or m.end() == pos:
            break
        pos = m.end()
        if m.group(1):
            stack.append(cur)
            cur = []
        elif m.group(2):
            done = cur
            cur = stack.pop()
            cur.append(done)
        else:
            cur.append(m.group(3) or m.group(4))
    return cur


def dump(node, indent=0):
    if not isinstance(node, list):
        return node
    if all(not isinstance(c, list) for c in node):
        return "(" + " ".join(node) + ")"
    pad = "  " * (indent + 1)
    parts = [node[0]] if node and not isinstance(node[0], list) else []
    body = node[1:] if parts else node
    out = "(" + " ".join(parts)
    for c in body:
        if isinstance(c, list):
            out += "\n" + pad + dump(c, indent + 1)
        else:
            out += " " + c
    return out + ")"


def q(s):
    return '"' + str(s).replace(BS, BS + BS).replace('"', BS + '"') + '"'


def unq(s):
    return s[1:-1].replace(BS + '"', '"').replace(BS + BS, BS) if s.startswith('"') else s


BS = chr(92)


def find(node, key):
    return [c for c in node if isinstance(c, list) and c and c[0] == key]


def first(node, key):
    r = find(node, key)
    return r[0] if r else None


class SymbolLibs:
    def __init__(self, extra=None):
        self.files = {}
        self.extra = extra or {}

    def _lib(self, name):
        if name not in self.files:
            path = self.extra.get(name) or os.path.join(KICAD_SYMBOLS, name + ".kicad_sym")
            with open(path, encoding="utf-8") as f:
                self.files[name] = parse(f.read())[0]
        return self.files[name]

    def get(self, lib_id):
        """Return the symbol definition with `extends` resolved, named lib_id."""
        lib, name = lib_id.split(":")
        root = self._lib(lib)
        syms = {unq(s[1]): s for s in find(root, "symbol")}
        sym = syms[name]
        ext = first(sym, "extends")
        if ext:
            parent = self.get(lib + ":" + unq(ext[1]))
            pname = unq(parent[1]).split(":")[1]
            merged = [c for c in parent if not (isinstance(c, list) and c[0] == "property")]
            merged = [c for c in merged if not (isinstance(c, list) and c[0] == "symbol")]
            merged += [c for c in sym if isinstance(c, list) and c[0] == "property"]
            for sub in find(parent, "symbol"):
                sub = list(sub)
                sub[1] = q(unq(sub[1]).replace(pname, name, 1))
                merged.append(sub)
            sym = merged
        sym = list(sym)
        sym[1] = q(lib_id)
        return sym


def pins(sym):
    """Yield (unit, number, name, type, x, y, angle) for every pin."""
    name = unq(sym[1]).split(":")[-1]
    for sub in find(sym, "symbol"):
        sname = unq(sub[1])
        m = re.match(re.escape(name) + r"_(\d+)_(\d+)$", sname)
        unit = int(m.group(1)) if m else 0
        style = int(m.group(2)) if m else 1
        if style == 2:
            continue
        for p in find(sub, "pin"):
            at = first(p, "at")
            num = unq(first(p, "number")[1])
            pname = unq(first(p, "name")[1])
            yield unit, num, pname, p[1], float(at[1]), float(at[2]), float(at[3]) if len(at) > 3 else 0.0
