"""pcb_save_board_text dump -> neutral board schema (mm).

Beyond what the multi-reply bundle gives, this keeps free pads, locked state,
polygon outlines and the copper actually poured (with holes).

Neutral keys added to the schema of altium_json:
  component/pad: "locked"
  "free_pads": pads no component owns (fiducials, test and mounting pads)
  "polygons": {name, net, layer, locked, outline: [[x,y]..],
               pieces: [{layer, outline, holes: [..]}]}
Region contours are in Altium internal units (1 mil = 10000), the same
coordinate pcb_get_copper reports as coord_per_mil; every other length carries
its unit in the value.
"""
from __future__ import annotations

import math
import re

from . import boardtext
from .boardtext import MM_PER_MIL, length_mm
from .report import InputError

INTERNAL_MM = MM_PER_MIL / 10000.0
_COPPER = re.compile(r"^(TOP|BOTTOM|MID\d+|MULTILAYER)$")


def layer_name(layer: str) -> str:
    fixed = {"TOP": "TopLayer", "BOTTOM": "BottomLayer", "MULTILAYER": "MultiLayer"}
    if layer in fixed:
        return fixed[layer]
    m = re.match(r"^MID(\d+)$", layer or "")
    return f"MidLayer{m.group(1)}" if m else layer


def _flag(p: dict, key: str) -> bool:
    return str(p.get(key, "FALSE")).upper() == "TRUE"


def _mm(p: dict, key: str) -> float:
    if key not in p:
        raise InputError(f"{p.get('TYPE')} {p.get('ID')}: missing {key}")
    return round(length_mm(p[key], f"{p.get('TYPE')}.{key}"), 6)


def _ring(p: dict, fmt_x: str, fmt_y: str, count: int) -> list[list[float]]:
    try:
        return [[round(float(p[fmt_x.format(i)]) * INTERNAL_MM, 5),
                 round(float(p[fmt_y.format(i)]) * INTERNAL_MM, 5)] for i in range(count)]
    except KeyError as exc:
        raise InputError(f"region {p.get('ID')}: contour vertex {exc} is missing (truncated dump)")


def _region(p: dict) -> dict:
    holes = [_ring(p, f"H{h}VX{{}}", f"H{h}VY{{}}", int(p[f"HOLE{h}VERTEXCOUNT"]))
             for h in range(int(p.get("HOLECOUNT", 0)))]
    return {"layer": layer_name(p.get("LAYER", "")),
            "outline": _ring(p, "MVX{}", "MVY{}", int(p["MAINCONTOURVERTEXCOUNT"])),
            "holes": holes}


def _vertices(p: dict) -> list[list[float]]:
    out, i = [], 0
    while f"VX{i}" in p:
        out.append([_mm(p, f"VX{i}"), _mm(p, f"VY{i}")])
        i += 1
    return out


def convert(prims: list[dict]) -> dict:
    by_id = {str(p["ID"]): p for p in prims}

    def members(p: dict) -> list[dict]:
        out = []
        for m in p.get("GROUPOBJECTS") or []:
            child = by_id.get(str(m["ID"]))
            if child is None:
                raise InputError(f"{p.get('TYPE')} {p.get('ID')}: member {m['ID']} is not in the dump")
            out.append(child)
        return out

    net_of: dict[str, str] = {}
    for n in prims:
        if n.get("TYPE") == "Net":
            for child in members(n):
                net_of[str(child["ID"])] = n["NAME"]

    owner: dict[str, str] = {}
    components: dict[str, dict] = {}
    for c in prims:
        if c.get("TYPE") != "Comp":
            continue
        ref = boardtext.designator(c, by_id)
        if not ref or ref in components:
            raise InputError(f"component without a unique designator: {ref!r} (id {c.get('ID')})")
        comment = by_id.get(str(c.get("COMMENTID")), {})
        components[ref] = {"designator": ref, "x": _mm(c, "X"), "y": _mm(c, "Y"),
                           "rotation": float(c.get("ROTATION", 0)) % 360,
                           "side": "bottom" if c.get("LAYER") == "BOTTOM" else "top",
                           "footprint": c.get("PATTERN", ""), "value": comment.get("TEXT", ""),
                           "locked": _flag(c, "LOCKED"), "pads": []}
        for child in members(c):
            owner[str(child["ID"])] = ref

    free_pads, tracks, arcs, vias, polygons, outline = [], [], [], [], [], None
    for p in prims:
        kind, pid = p.get("TYPE"), str(p.get("ID"))
        net, layer = net_of.get(pid, ""), p.get("LAYER", "")
        if kind == "Pad":
            pad = {"number": str(p.get("NAME", "")), "net": net, "x": _mm(p, "X"), "y": _mm(p, "Y"),
                   "w": _mm(p, "XSIZE"), "h": _mm(p, "YSIZE"), "rotation": float(p.get("ROTATION", 0)),
                   "layer": layer_name(layer), "smd": _mm(p, "HOLESIZE") == 0, "hole": _mm(p, "HOLESIZE"),
                   "shape": p.get("SHAPE", ""), "locked": _flag(p, "LOCKED"),
                   "corner_pct": float(p.get("BOTTOMLAYERCRPCT" if layer == "BOTTOM" else "TOPLAYERCRPCT", 0) or 0)}
            if pid in owner:
                components[owner[pid]]["pads"].append(pad)
            else:
                free_pads.append(pad)
        elif kind == "SignalLayerPolygon":
            polygons.append({"name": p.get("NAME", ""), "layer": layer_name(layer),
                             "net": by_id.get(str(p.get("NETID")), {}).get("NAME", ""),
                             "locked": _flag(p, "LOCKED"), "shelved": _flag(p, "SHELVED"),
                             "outline": _vertices(p),
                             "pieces": [_region(r) for r in members(p) if r.get("TYPE") == "PolyRegion"]})
        elif kind == "BoardOutline":
            pts = _vertices(p)
            if pts:
                xs, ys = [x for x, _ in pts], [y for _, y in pts]
                outline = {"min_x": min(xs), "min_y": min(ys), "max_x": max(xs), "max_y": max(ys),
                           "polygon": pts}
        elif pid in owner or _flag(p, "KEEPOUT") or not _COPPER.match(layer):
            continue  # footprint primitives, keep-outs and drawing layers are not routed copper
        elif kind == "Track":
            tracks.append({"net": net, "layer": layer_name(layer), "x1": _mm(p, "X1"), "y1": _mm(p, "Y1"),
                           "x2": _mm(p, "X2"), "y2": _mm(p, "Y2"), "width": _mm(p, "WIDTH"),
                           "in_polygon": False})
        elif kind == "Arc":
            cx, cy, r = _mm(p, "LOCATION.X"), _mm(p, "LOCATION.Y"), _mm(p, "RADIUS")
            a1, a2 = float(p["STARTANGLE"]), float(p["ENDANGLE"])
            span = (a2 - a1) % 360 or 360
            pt = lambda a: [cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))]  # noqa: E731
            arcs.append({"net": net, "layer": layer_name(layer), "start": pt(a1), "mid": pt(a1 + span / 2),
                         "end": pt(a1 + span), "width": _mm(p, "WIDTH")})
        elif kind == "Via":
            vias.append({"net": net, "x": _mm(p, "X"), "y": _mm(p, "Y"), "diameter": _mm(p, "DIAMETER"),
                         "drill": _mm(p, "HOLESIZE"),
                         "layers": [layer_name(p.get("STARTLAYER", "TOP")), layer_name(p.get("ENDLAYER", "BOTTOM"))],
                         "tented": [_flag(p, "TENTINGTOP"), _flag(p, "TENTINGBOTTOM")],
                         "locked": _flag(p, "LOCKED")})
    if not components:
        raise InputError("dump has no components")
    return {"units": "mm", "source": "eda-agent-board-text", "outline": outline,
            "components": list(components.values()), "free_pads": free_pads, "tracks": tracks,
            "arcs": arcs, "vias": vias, "polygons": polygons}


def board_file(prims: list[dict]) -> str:
    return next((p.get("FILENAME", "") for p in prims if p.get("TYPE") == "Board"), "")


def load(path: str) -> dict:
    return convert(boardtext.load(path))
