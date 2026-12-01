"""Which copper objects of a captured board actually touch (mm, pure geometry).

Objects: pads, free pads, tracks, arcs (as short segments), vias and poured
polygon pieces (outline minus holes). Two objects connect when their copper
overlaps on a shared layer. Nets play no part in the touching test, so one
island carrying two net names is a short and one net on two islands is an open.

Pads are rounded rectangles (octagonal and custom shapes count as rectangles);
contact with a pour is tested at sample points spaced SAMPLE mm.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field

from . import geom

TOL = 1e-3
SAMPLE = 0.05
THROUGH = "MultiLayer"


@dataclass(eq=False)
class Item:
    kind: str          # pad, track, via, pour
    net: str
    name: str
    layers: frozenset  # copper layer names, or {THROUGH}
    data: dict
    bbox: tuple = field(default=(0, 0, 0, 0))


def _share(a: Item, b: Item) -> bool:
    return THROUGH in a.layers or THROUGH in b.layers or bool(a.layers & b.layers)


def pad_core(p: dict) -> tuple[float, float, float]:
    """A pad as a rounded rectangle: (core half width, core half height, corner
    radius). ROUND covers circles and obrounds."""
    w, h = (p.get("w", 0) or 0) / 2, (p.get("h", 0) or 0) / 2
    shape = str(p.get("shape", "")).upper()
    if shape == "ROUND":
        r = min(w, h)
    elif shape == "ROUNDEDRECTANGLE":
        r = min(w, h) * (p.get("corner_pct", 0) or 0) / 100.0
    else:
        r = 0.0
    return w - r, h - r, r


def _local(p: dict, x: float, y: float) -> tuple[float, float]:
    t = math.radians(p.get("rotation", 0) or 0)
    dx, dy = x - p["x"], y - p["y"]
    return dx * math.cos(t) + dy * math.sin(t), -dx * math.sin(t) + dy * math.cos(t)


def pad_point_gap(p: dict, x: float, y: float) -> float:
    """Distance from a point to the pad's copper (negative or zero inside)."""
    cw, ch, r = pad_core(p)
    lx, ly = _local(p, x, y)
    return math.hypot(max(0.0, abs(lx) - cw), max(0.0, abs(ly) - ch)) - r


def pad_seg_gap(p: dict, seg) -> float:
    cw, ch, r = pad_core(p)
    a, b = _local(p, *seg[:2]), _local(p, *seg[2:])
    return geom.rect_seg_dist((-cw, -ch, cw, ch), (*a, *b)) - r


def pad_rim(p: dict, step: float = SAMPLE) -> list[tuple[float, float]]:
    """Points along the pad outline, in board coordinates."""
    cw, ch, r = pad_core(p)
    local = []
    corners = [(cw, ch, 0), (-cw, ch, 90), (-cw, -ch, 180), (cw, -ch, 270)]
    for i, (cx, cy, a0) in enumerate(corners):
        arc = max(1, int(r * math.pi / 2 / step) + 1)
        for k in range(arc + 1):
            a = math.radians(a0 + 90 * k / arc)
            local.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        nx, ny, na = corners[(i + 1) % 4]
        start = local[-1]
        end = (nx + r * math.cos(math.radians(na)), ny + r * math.sin(math.radians(na)))
        local += _line(*start, *end)
    t = math.radians(p.get("rotation", 0) or 0)
    return [(p["x"] + x * math.cos(t) - y * math.sin(t), p["y"] + x * math.sin(t) + y * math.cos(t))
            for x, y in local]


def items(board: dict) -> list[Item]:
    out: list[Item] = []

    def add_pad(p: dict, name: str):
        layers = frozenset({p.get("layer") or THROUGH})
        r = geom.pad_rect(p)
        out.append(Item("pad", p.get("net", ""), name, layers, p, r))

    for c in board.get("components", []):
        for p in c.get("pads", []):
            add_pad(p, f"{c['designator']}.{p['number']}")
    for p in board.get("free_pads", []):
        add_pad(p, f"free pad {p.get('number', '')} @ {p['x']:.2f},{p['y']:.2f}")

    segments = [(t, (t["x1"], t["y1"], t["x2"], t["y2"])) for t in board.get("tracks", [])]
    for a in board.get("arcs", []):
        pts = _arc_points(a)
        segments += [(a, (*pts[i], *pts[i + 1])) for i in range(len(pts) - 1)]
    for t, s in segments:
        h = t["width"] / 2
        out.append(Item("track", t.get("net", ""),
                        f"track {t['layer']} {s[0]:.2f},{s[1]:.2f}-{s[2]:.2f},{s[3]:.2f}",
                        frozenset({t["layer"]}), {"seg": s, "width": t["width"], "src": t},
                        (min(s[0], s[2]) - h, min(s[1], s[3]) - h, max(s[0], s[2]) + h, max(s[1], s[3]) + h)))
    for v in board.get("vias", []):
        r = v["diameter"] / 2
        out.append(Item("via", v.get("net", ""), f"via @ {v['x']:.3f},{v['y']:.3f}", frozenset({THROUGH}), v,
                        (v["x"] - r, v["y"] - r, v["x"] + r, v["y"] + r)))
    for poly in board.get("polygons", []):
        for i, piece in enumerate(poly.get("pieces", [])):
            xs, ys = [x for x, _ in piece["outline"]], [y for _, y in piece["outline"]]
            data = dict(piece, polygon=poly["name"], hole_boxes=[_box(h) for h in piece.get("holes", [])])
            out.append(Item("pour", poly.get("net", ""), f"pour {poly['name']} #{i}",
                            frozenset({piece["layer"]}), data, (min(xs), min(ys), max(xs), max(ys))))
    return out


def _arc_points(a: dict, n: int = 8) -> list[tuple[float, float]]:
    """Polyline through the arc given by start, mid and end."""
    (ax, ay), (bx, by), (cx, cy) = a["start"], a["mid"], a["end"]
    d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
    if abs(d) < 1e-9:
        return [(ax, ay), (bx, by), (cx, cy)]
    s = [x * x + y * y for x, y in ((ax, ay), (bx, by), (cx, cy))]
    ux = (s[0] * (by - cy) + s[1] * (cy - ay) + s[2] * (ay - by)) / d
    uy = (s[0] * (cx - bx) + s[1] * (ax - cx) + s[2] * (bx - ax)) / d
    r = math.dist((ux, uy), (ax, ay))
    t0, tm, t1 = (math.atan2(y - uy, x - ux) for x, y in ((ax, ay), (bx, by), (cx, cy)))
    sweep = (t1 - t0) % (2 * math.pi)
    if (tm - t0) % (2 * math.pi) > sweep:
        sweep -= 2 * math.pi
    return [(ux + r * math.cos(t0 + sweep * i / n), uy + r * math.sin(t0 + sweep * i / n)) for i in range(n + 1)]


def _box(ring):
    xs, ys = [x for x, _ in ring], [y for _, y in ring]
    return (min(xs), min(ys), max(xs), max(ys))


def point_in_ring(x: float, y: float, ring) -> bool:
    inside = False
    j = len(ring) - 1
    for i in range(len(ring)):
        xi, yi = ring[i]
        xj, yj = ring[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            inside = not inside
        j = i
    return inside


def point_in_pour(x: float, y: float, piece: dict) -> bool:
    if not point_in_ring(x, y, piece["outline"]):
        return False
    for hole, box in zip(piece.get("holes", []), piece["hole_boxes"]):
        if geom.in_rect(x, y, box) and point_in_ring(x, y, hole):
            return False
    return True


def _line(x1, y1, x2, y2):
    n = max(1, int(math.dist((x1, y1), (x2, y2)) / SAMPLE) + 1)
    return [(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n) for i in range(n + 1)]


def _samples(it: Item):
    """Points of an object's copper, used to test contact with a pour."""
    d = it.data
    if it.kind == "track":
        return _line(*d["seg"])
    if it.kind == "via":
        r = d["diameter"] / 2
        return [(d["x"], d["y"])] + [(d["x"] + r * math.cos(k * math.pi / 12), d["y"] + r * math.sin(k * math.pi / 12))
                                     for k in range(24)]
    # pad: centre and the whole rim, where thermal spokes arrive
    return [(d["x"], d["y"])] + pad_rim(d)


def touches(a: Item, b: Item) -> bool:
    if not _share(a, b) or not (a.bbox[0] <= b.bbox[2] + TOL and b.bbox[0] <= a.bbox[2] + TOL
                                and a.bbox[1] <= b.bbox[3] + TOL and b.bbox[1] <= a.bbox[3] + TOL):
        return False
    order = {"pad": 0, "via": 1, "track": 2, "pour": 3}
    if order[a.kind] > order[b.kind]:
        a, b = b, a
    if b.kind == "pour":
        # pour against pour: same layer pieces of one polygon never overlap
        return a.kind != "pour" and any(point_in_pour(x, y, b.data) for x, y in _samples(a))
    if a.kind == "pad":
        if b.kind == "via":
            return pad_point_gap(a.data, b.data["x"], b.data["y"]) <= b.data["diameter"] / 2 + TOL
        if b.kind == "track":
            return pad_seg_gap(a.data, b.data["seg"]) <= b.data["width"] / 2 + TOL
        return any(pad_point_gap(a.data, x, y) <= TOL for x, y in _samples(b)) or \
            any(pad_point_gap(b.data, x, y) <= TOL for x, y in _samples(a))
    if a.kind == "via":
        p = (a.data["x"], a.data["y"])
        if b.kind == "via":
            return math.dist(p, (b.data["x"], b.data["y"])) <= (a.data["diameter"] + b.data["diameter"]) / 2 + TOL
        return geom.point_seg_dist(*p, *b.data["seg"]) <= (a.data["diameter"] + b.data["width"]) / 2 + TOL
    return geom.seg_seg_dist(a.data["seg"], b.data["seg"]) <= (a.data["width"] + b.data["width"]) / 2 + TOL


def contacts(objs: list[Item], cell: float = 2.0) -> list[tuple[int, int]]:
    """Index pairs of touching objects."""
    grid: dict[tuple[int, int], list[int]] = {}
    pours = [i for i, o in enumerate(objs) if o.kind == "pour"]
    for i, o in enumerate(objs):
        if o.kind == "pour":
            continue
        for gx in range(int(o.bbox[0] // cell), int(o.bbox[2] // cell) + 1):
            for gy in range(int(o.bbox[1] // cell), int(o.bbox[3] // cell) + 1):
                grid.setdefault((gx, gy), []).append(i)
    seen, out = set(), []
    for members in grid.values():
        for n, i in enumerate(members):
            for j in members[n + 1:]:
                if (i, j) not in seen:
                    seen.add((i, j))
                    if touches(objs[i], objs[j]):
                        out.append((i, j))
    for i in pours:
        out += [(j, i) for j, o in enumerate(objs) if o.kind != "pour" and touches(o, objs[i])]
    return out


def islands(count: int, pairs: list[tuple[int, int]]) -> list[int]:
    """Union-find: island id of every object."""
    parent = list(range(count))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    for i, j in pairs:
        parent[find(i)] = find(j)
    return [find(i) for i in range(count)]
