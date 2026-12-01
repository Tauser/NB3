"""Minimal S-expression reader for KiCad files (.kicad_pcb, .kicad_mod, netlists)."""
from __future__ import annotations

from .report import InputError


def parse(text: str):
    i, n = 0, len(text)
    stack: list[list] = [[]]
    while i < n:
        c = text[i]
        if c in " \t\r\n":
            i += 1
        elif c == "(":
            stack.append([])
            i += 1
        elif c == ")":
            if len(stack) == 1:
                raise InputError("unbalanced ')' in s-expression")
            done = stack.pop()
            stack[-1].append(done)
            i += 1
        elif c == '"':
            j = i + 1
            buf = []
            while j < n and text[j] != '"':
                if text[j] == "\\" and j + 1 < n:
                    buf.append(text[j + 1])
                    j += 2
                else:
                    buf.append(text[j])
                    j += 1
            if j >= n:
                raise InputError("unterminated string in s-expression")
            stack[-1].append("".join(buf))
            i = j + 1
        else:
            j = i
            while j < n and text[j] not in ' \t\r\n()"':
                j += 1
            stack[-1].append(text[i:j])
            i = j
    if len(stack) != 1:
        raise InputError("unbalanced '(' in s-expression")
    root = stack[0]
    if len(root) != 1 or not isinstance(root[0], list):
        raise InputError("expected a single top-level s-expression")
    return root[0]


def head(node) -> str:
    return node[0] if isinstance(node, list) and node and isinstance(node[0], str) else ""


def children(node, name: str) -> list:
    return [c for c in node[1:] if isinstance(c, list) and head(c) == name]


def child(node, name: str):
    found = children(node, name)
    return found[0] if found else None


def value(node, name: str, index: int = 1, default=None):
    c = child(node, name)
    if c is None or len(c) <= index:
        return default
    return c[index]
