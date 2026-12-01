"""KiCad (v6+) board and footprint readers -> neutral dictionaries.

Neutral board schema (also accepted as JSON by the routing/placement scripts):
{
  "units": "mm",
  "outline": {"min_x":..,"min_y":..,"max_x":..,"max_y":..} | null,
  "components": [{"designator","x","y","rotation","side","footprint","value","pads":[{"number","net","x","y"}]}],
  "tracks": [{"net","layer","x1","y1","x2","y2","width"}],
  "arcs":   [{"net","layer","start":[x,y],"mid":[x,y],"end":[x,y],"width"}],
  "vias":   [{"net","x","y","drill","diameter","layers":[..]}]
}
"""
from __future__ import annotations

import math
import os

from . import sexpr
from .report import InputError


def _f(x) -> float:
    try:
        return float(x)
    except (TypeError, ValueError):
        raise InputError(f"expected a number, got {x!r}")


def _rotate(x: float, y: float, deg: float) -> tuple[float, float]:
    # KiCad rotation is counter-clockwise in a Y-down frame.
    r = math.radians(-deg)
    return x * math.cos(r) - y * math.sin(r), x * math.sin(r) + y * math.cos(r)


def _read(path: str):
    if not os.path.isfile(path):
        raise InputError(f"file not found: {path}")
    with open(path, encoding="utf-8") as fh:
        return sexpr.parse(fh.read())


def _net_names(root) -> dict[str, str]:
    names = {}
    for n in sexpr.children(root, "net"):
        if len(n) >= 3:
            names[str(n[1])] = str(n[2])
    return names


def _net_of(node, names: dict[str, str]) -> str:
    n = sexpr.child(node, "net")
    if n is None or len(n) < 2:
        return ""
    if len(n) >= 3:
        return str(n[2])
    ref = str(n[1])
    return names.get(ref, ref)  # KiCad 9 may store the name directly


def read_board(path: str) -> dict:
    root = _read(path)
    if sexpr.head(root) != "kicad_pcb":
        raise InputError(f"{path} is not a kicad_pcb file")
    names = _net_names(root)
    board: dict = {"units": "mm", "source": os.path.basename(path), "components": [], "tracks": [], "arcs": [], "vias": [], "outline": None}

    for fp in sexpr.children(root, "footprint") + sexpr.children(root, "module"):
        at = sexpr.child(fp, "at") or ["at", 0, 0]
        x, y = _f(at[1]), _f(at[2])
        rot = _f(at[3]) if len(at) > 3 else 0.0
        layer = sexpr.value(fp, "layer", default="F.Cu")
        ref, val = "", ""
        for prop in sexpr.children(fp, "property"):
            if len(prop) >= 3 and prop[1] == "Reference":
                ref = prop[2]
            if len(prop) >= 3 and prop[1] == "Value":
                val = prop[2]
        for t in sexpr.children(fp, "fp_text"):
            if len(t) >= 3 and t[1] == "reference" and not ref:
                ref = t[2]
            if len(t) >= 3 and t[1] == "value" and not val:
                val = t[2]
        pads = []
        for p in sexpr.children(fp, "pad"):
            pat = sexpr.child(p, "at") or ["at", 0, 0]
            dx, dy = _rotate(_f(pat[1]), _f(pat[2]), rot)
            pads.append({"number": str(p[1]) if len(p) > 1 else "", "net": _net_of(p, names), "x": x + dx, "y": y + dy})
        board["components"].append({
            "designator": ref, "x": x, "y": y, "rotation": rot % 360.0,
            "side": "bottom" if str(layer).startswith("B.") else "top",
            "footprint": str(fp[1]) if len(fp) > 1 else "", "value": val, "pads": pads,
        })

    for seg in sexpr.children(root, "segment"):
        s, e = sexpr.child(seg, "start"), sexpr.child(seg, "end")
        board["tracks"].append({
            "net": _net_of(seg, names), "layer": sexpr.value(seg, "layer", default=""),
            "x1": _f(s[1]), "y1": _f(s[2]), "x2": _f(e[1]), "y2": _f(e[2]),
            "width": _f(sexpr.value(seg, "width", default=0)),
        })
    for arc in sexpr.children(root, "arc"):
        s, m, e = sexpr.child(arc, "start"), sexpr.child(arc, "mid"), sexpr.child(arc, "end")
        if s is None or m is None or e is None:
            continue
        board["arcs"].append({
            "net": _net_of(arc, names), "layer": sexpr.value(arc, "layer", default=""),
            "start": [_f(s[1]), _f(s[2])], "mid": [_f(m[1]), _f(m[2])], "end": [_f(e[1]), _f(e[2])],
            "width": _f(sexpr.value(arc, "width", default=0)),
        })
    for via in sexpr.children(root, "via"):
        at = sexpr.child(via, "at")
        layers = sexpr.child(via, "layers")
        board["vias"].append({
            "net": _net_of(via, names), "x": _f(at[1]), "y": _f(at[2]),
            "drill": _f(sexpr.value(via, "drill", default=0)),
            "diameter": _f(sexpr.value(via, "size", default=0)),
            "layers": [str(v) for v in layers[1:]] if layers else [],
        })

    xs, ys = [], []
    for kind in ("gr_line", "gr_rect", "gr_arc", "gr_circle", "gr_poly"):
        for g in sexpr.children(root, kind):
            if sexpr.value(g, "layer") != "Edge.Cuts":
                continue
            for key in ("start", "end", "mid", "center"):
                pt = sexpr.child(g, key)
                if pt is not None:
                    xs.append(_f(pt[1]))
                    ys.append(_f(pt[2]))
            pts = sexpr.child(g, "pts")
            if pts is not None:
                for xy in sexpr.children(pts, "xy"):
                    xs.append(_f(xy[1]))
                    ys.append(_f(xy[2]))
    if xs:
        board["outline"] = {"min_x": min(xs), "min_y": min(ys), "max_x": max(xs), "max_y": max(ys)}
    return board


def read_footprint(path: str) -> dict:
    root = _read(path)
    if sexpr.head(root) not in ("footprint", "module"):
        raise InputError(f"{path} is not a KiCad footprint")
    pads = []
    for p in sexpr.children(root, "pad"):
        at = sexpr.child(p, "at") or ["at", 0, 0]
        size = sexpr.child(p, "size") or ["size", 0, 0]
        drill = sexpr.child(p, "drill")
        layers = sexpr.child(p, "layers")
        pads.append({
            "number": str(p[1]) if len(p) > 1 else "", "type": str(p[2]) if len(p) > 2 else "",
            "shape": str(p[3]) if len(p) > 3 else "", "x": _f(at[1]), "y": _f(at[2]),
            "w": _f(size[1]), "h": _f(size[2]) if len(size) > 2 else _f(size[1]),
            "drill": _f(drill[1]) if drill is not None and len(drill) > 1 and drill[1] != "oval" else None,
            "layers": [str(v) for v in layers[1:]] if layers else [],
        })
    layers_used: set[str] = set()
    for kind in ("fp_line", "fp_rect", "fp_circle", "fp_arc", "fp_poly", "fp_text"):
        for g in sexpr.children(root, kind):
            layer = sexpr.value(g, "layer")
            if layer:
                layers_used.add(str(layer))
    texts = {str(t[1]): str(t[2]) for t in sexpr.children(root, "fp_text") if len(t) >= 3}
    for prop in sexpr.children(root, "property"):
        if len(prop) >= 3:
            texts[str(prop[1]).lower()] = str(prop[2])
            layer = sexpr.value(prop, "layer")
            if layer:
                layers_used.add(str(layer))
    models = [str(m[1]) for m in sexpr.children(root, "model") if len(m) > 1]
    return {"name": str(root[1]) if len(root) > 1 else "", "pads": pads, "layers_used": sorted(layers_used), "texts": texts, "models": models}
