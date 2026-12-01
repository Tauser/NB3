"""Netlist readers: Protel/Altium (.NET), KiCad s-expression export, neutral JSON.

All return {"components": {ref: {"value":..,"footprint":..}}, "nets": {name: set("REF.PIN")}}.
"""
from __future__ import annotations

import json
import os

from . import sexpr
from .report import InputError


def _protel(text: str) -> dict:
    comps, nets = {}, {}
    lines = [ln.strip() for ln in text.splitlines()]
    i = 0
    while i < len(lines):
        ln = lines[i]
        if ln == "[":
            block = []
            i += 1
            while i < len(lines) and lines[i] != "]":
                block.append(lines[i])
                i += 1
            if not block or not block[0]:
                raise InputError("component block without designator")
            ref = block[0]
            comps[ref] = {"footprint": block[1] if len(block) > 1 else "", "value": block[2] if len(block) > 2 else ""}
        elif ln == "(":
            block = []
            i += 1
            while i < len(lines) and lines[i] != ")":
                if lines[i]:
                    block.append(lines[i])
                i += 1
            if not block:
                raise InputError("net block without name")
            name, nodes = block[0], set()
            for node in block[1:]:
                if "-" not in node:
                    raise InputError(f"bad net node '{node}' in net {name}")
                ref, pin = node.rsplit("-", 1)
                nodes.add(f"{ref}.{pin}")
            nets[name] = nodes
        i += 1
    if not comps and not nets:
        raise InputError("no Protel netlist blocks found")
    return {"components": comps, "nets": nets}


def _kicad(text: str) -> dict:
    root = sexpr.parse(text)
    if sexpr.head(root) != "export":
        raise InputError("not a KiCad netlist export")
    comps, nets = {}, {}
    cs = sexpr.child(root, "components")
    for c in sexpr.children(cs, "comp") if cs else []:
        comps[sexpr.value(c, "ref")] = {"value": sexpr.value(c, "value", default=""), "footprint": sexpr.value(c, "footprint", default="")}
    ns = sexpr.child(root, "nets")
    for n in sexpr.children(ns, "net") if ns else []:
        name = sexpr.value(n, "name")
        nets[name] = {f"{sexpr.value(nd, 'ref')}.{sexpr.value(nd, 'pin')}" for nd in sexpr.children(n, "node")}
    return {"components": comps, "nets": nets}


def read(path: str) -> dict:
    if not os.path.isfile(path):
        raise InputError(f"file not found: {path}")
    text = open(path, encoding="utf-8", errors="replace").read()
    stripped = text.lstrip()
    if path.lower().endswith(".json"):
        try:
            data = json.loads(text)
        except json.JSONDecodeError as exc:
            raise InputError(f"bad JSON netlist: {exc}")
        if isinstance(data.get("components"), list):  # neutral board (e.g. altium_to_neutral.py)
            return from_board(data)
        return {"components": data.get("components", {}), "nets": {k: set(v) for k, v in data.get("nets", {}).items()}}
    if stripped.startswith("(export"):
        return _kicad(text)
    return _protel(text)


def from_board(board: dict) -> dict:
    """Netlist implied by a neutral board (pads with nets)."""
    nets: dict[str, set] = {}
    comps = {}
    for c in board.get("components", []):
        comps[c["designator"]] = {"value": c.get("value", ""), "footprint": c.get("footprint", "")}
        for p in c.get("pads", []):
            if p.get("net"):
                nets.setdefault(p["net"], set()).add(f"{c['designator']}.{p['number']}")
    return {"components": comps, "nets": nets}
