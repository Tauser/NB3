"""DC copper network of one net and the currents that really flow in it.

Pads, vias, track pieces and poured pieces become nodes and resistors; the
declared load currents are solved as a resistive network from the source pads.
So each element gets the current it carries, not the net's total, and vias
share current by their position and resistance, not equally.

Elements: track piece R = rho L / (w t); via and through-hole barrel between
adjacent copper layers, R from finished hole, plating and length; pour pieces
are ideal nodes (spreading resistance is NOT modelled). Capacity is IPC-2221
(CALC class) with no credit for short length.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field

from . import calc, copper, geom
from .report import InputError

MM_PER_MIL = calc.MM_PER_MIL
SNAP = 0.002          # mm: endpoints closer than this are one point
OUTER = ("TopLayer", "BottomLayer")


@dataclass
class Params:
    outer_oz: float = 1.0
    inner_oz: float = 1.0
    delta_t_c: float = 10.0
    ambient_c: float = 25.0
    board_mm: float = 1.6
    plating_um: float = 20.0
    layer_z_mm: dict = field(default_factory=dict)
    resistance_temp_c: float | None = None   # default: ambient + delta_t

    @property
    def temp_c(self) -> float:
        return self.ambient_c + self.delta_t_c if self.resistance_temp_c is None else self.resistance_temp_c

    def oz(self, layer: str) -> float:
        return self.outer_oz if layer in OUTER else self.inner_oz


@dataclass
class Edge:
    a: int
    b: int
    r: float
    kind: str            # track, barrel
    desc: str
    layer: str
    cap_a: float
    width_mm: float = 0.0
    length_mm: float = 0.0
    area_mm2: float = 0.0
    refs: tuple = ()      # pads at the ends, for transitions


class Net:
    """Nodes by key, with zero-resistance merging."""

    def __init__(self):
        self.parent: list[int] = []
        self.keys: dict = {}
        self.label: list[str] = []
        self.edges: list[Edge] = []

    def node(self, key, label="") -> int:
        if key not in self.keys:
            self.keys[key] = len(self.parent)
            self.parent.append(len(self.parent))
            self.label.append(label or str(key))
        return self.keys[key]

    def find(self, i: int) -> int:
        while self.parent[i] != i:
            self.parent[i] = self.parent[self.parent[i]]
            i = self.parent[i]
        return i

    def merge(self, i: int, j: int) -> None:
        self.parent[self.find(i)] = self.find(j)


def barrel_capacity_a(hole_mm: float, plating_um: float, delta_t: float) -> tuple[float, float]:
    """(area mm2, IPC-2221 internal-conductor current) of the plated barrel wall."""
    r_in = hole_mm / 2
    r_out = r_in + plating_um / 1000.0
    area = math.pi * (r_out ** 2 - r_in ** 2)
    mil2 = area / (MM_PER_MIL ** 2)
    return area, 0.024 * delta_t ** 0.44 * mil2 ** 0.725


def barrel_resistance(hole_mm: float, length_mm: float, plating_um: float, temp_c: float) -> float:
    r_in = hole_mm / 2 / 1000.0
    r_out = r_in + plating_um * 1e-6
    rho = calc.RHO_CU_20C * (1 + calc.ALPHA_CU * (temp_c - 20.0))
    return rho * (length_mm / 1000.0) / (math.pi * (r_out ** 2 - r_in ** 2))


def layer_z(layers: list[str], prm: Params) -> dict[str, float]:
    if prm.layer_z_mm:
        missing = [l for l in layers if l not in prm.layer_z_mm]
        if missing:
            raise InputError(f"layer_z_mm lacks {missing}")
        return {l: float(prm.layer_z_mm[l]) for l in layers}
    n = len(layers)
    return {l: prm.board_mm * i / (n - 1) for i, l in enumerate(layers)} if n > 1 else {layers[0]: 0.0}


def copper_layers(board: dict) -> list[str]:
    names = {"TopLayer", "BottomLayer"}
    for t in board.get("tracks", []):
        names.add(t["layer"])
    for p in board.get("polygons", []):
        names.add(p["layer"])
    for v in board.get("vias", []):
        names.update(v.get("layers", []))
    mids = sorted((n for n in names if n.startswith("MidLayer")), key=lambda n: int(n[8:]))
    return ["TopLayer", *mids, "BottomLayer"]


def _project(q, seg):
    """Point of the segment nearest to q and its parameter along it (0..1)."""
    x1, y1, x2, y2 = seg
    L2 = (x2 - x1) ** 2 + (y2 - y1) ** 2
    t = 0.0 if L2 == 0 else ((q[0] - x1) * (x2 - x1) + (q[1] - y1) * (y2 - y1)) / L2
    t = max(0.0, min(1.0, t))
    return (x1 + t * (x2 - x1), y1 + t * (y2 - y1)), t


def _breakpoints(segs: list[dict]):
    """Each segment's end points plus the points where another same-layer track
    lands on its side or crosses it; and the joins that tie those landings
    to the neighbour's own end."""
    pts = [[(s["seg"][0], s["seg"][1]), (s["seg"][2], s["seg"][3])] for s in segs]
    joins = []
    for i, a in enumerate(segs):
        for j, b in enumerate(segs):
            if i == j or a["layer"] != b["layer"]:
                continue
            for q in ((b["seg"][0], b["seg"][1]), (b["seg"][2], b["seg"][3])):
                p, t = _project(q, a["seg"])
                if 0 < t < 1 and math.dist(q, p) <= a["width"] / 2 and \
                        min(math.dist(p, e) for e in pts[i][:2]) > SNAP:
                    pts[i].append(p)
                    joins.append((q, p, a["layer"]))
            if i < j and geom.seg_seg_dist(a["seg"], b["seg"]) <= SNAP:
                x = _intersection(a["seg"], b["seg"])
                if x:
                    for k in (i, j):
                        if min(math.dist(x, p) for p in pts[k][:2]) > SNAP:
                            pts[k].append(x)
    return pts, joins


def _intersection(a, b):
    x1, y1, x2, y2 = a
    x3, y3, x4, y4 = b
    d = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4)
    if abs(d) < 1e-12:
        return None
    t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / d
    return (x1 + t * (x2 - x1), y1 + t * (y2 - y1))


def build(board: dict, net: str, prm: Params) -> tuple[Net, dict]:
    """The copper network of one net. Returns it and a map pad name -> pad node ids."""
    g = Net()
    layers = copper_layers(board)
    z = layer_z(layers, prm)
    objs = [o for o in copper.items(board) if o.net == net]
    pads = [o for o in objs if o.kind == "pad"]
    vias = [o for o in objs if o.kind == "via"]
    pours = [o for o in objs if o.kind == "pour"]
    track_items = [o for o in objs if o.kind == "track"]

    def stack_node(owner: str, layer: str) -> int:
        return g.node((owner, layer), f"{owner} [{layer}]")

    def point_node(layer: str, x: float, y: float) -> int:
        return g.node(("pt", layer, round(x / SNAP), round(y / SNAP)), f"({x:.2f},{y:.2f}) {layer}")

    def add_barrel(owner: str, hole: float, plating: float, used: list[str], refs):
        used = [l for l in layers if l in used]
        for la, lb in zip(used, used[1:]):
            length = abs(z[lb] - z[la])
            area, cap = barrel_capacity_a(hole, plating, prm.delta_t_c)
            g.edges.append(Edge(stack_node(owner, la), stack_node(owner, lb),
                                barrel_resistance(hole, length, plating, prm.temp_c), "barrel",
                                f"{owner} barrel {la}->{lb}", f"{la}->{lb}", cap, length_mm=length,
                                area_mm2=area, width_mm=hole, refs=refs))

    for p in pads:
        d = p.data
        through = copper.THROUGH in p.layers
        if through:
            add_barrel(p.name, max(d.get("hole", 0), 0.1), prm.plating_um, layers, (p.name,))
    # A layer with nothing attached to a barrel is an isolated node and carries no current.
    for v in vias:
        d = v.data
        span = [l for l in layers if z[l] >= min(z[d["layers"][0]], z[d["layers"][1]]) - 1e-9 and
                z[l] <= max(z[d["layers"][0]], z[d["layers"][1]]) + 1e-9] if d.get("layers") else layers
        add_barrel(v.name, d["drill"], prm.plating_um, span, (v.name,))

    segs = [{"seg": o.data["seg"], "layer": next(iter(o.layers)), "width": o.data["width"]} for o in track_items]
    pieces, joins = _breakpoints(segs)
    for q, p, layer in joins:
        g.merge(point_node(layer, *q), point_node(layer, *p))
    for s, pts in zip(segs, pieces):
        x1, y1, x2, y2 = s["seg"]
        ordered = sorted(pts, key=lambda q: math.dist(q, (x1, y1)))
        for qa, qb in zip(ordered, ordered[1:]):
            length = math.dist(qa, qb)
            if length < SNAP:
                continue
            layer = s["layer"]
            oz = prm.oz(layer)
            cap = calc.ipc2221_current_a(s["width"], oz, prm.delta_t_c, "external" if layer in OUTER else "internal")
            g.edges.append(Edge(point_node(layer, *qa), point_node(layer, *qb),
                                calc.copper_resistance_ohm(length, s["width"], oz, prm.temp_c), "track",
                                f"track {layer} ({qa[0]:.2f},{qa[1]:.2f})->({qb[0]:.2f},{qb[1]:.2f})", layer, cap,
                                width_mm=s["width"], length_mm=length,
                                area_mm2=s["width"] * oz * 0.035))

    # Zero-resistance joints: a point inside a pad or via copper belongs to it on that layer.
    point_keys = [k for k in g.keys if k[0] == "pt"]
    for k in point_keys:
        _, layer, ix, iy = k
        x, y = ix * SNAP, iy * SNAP
        here = g.keys[k]
        for p in pads:
            if (copper.THROUGH in p.layers or layer in p.layers) and copper.pad_point_gap(p.data, x, y) <= copper.TOL:
                g.merge(here, stack_node(p.name, layer if copper.THROUGH in p.layers else next(iter(p.layers))))
        for v in vias:
            if math.hypot(x - v.data["x"], y - v.data["y"]) <= v.data["diameter"] / 2 + copper.TOL \
                    and (v.name, layer) in g.keys:
                g.merge(here, stack_node(v.name, layer))
    # A via inside a pad, or two vias sharing a pad, join on the layers they have in common.
    for v in vias:
        for p in pads:
            if copper.pad_point_gap(p.data, v.data["x"], v.data["y"]) <= v.data["diameter"] / 2 + copper.TOL:
                for layer in layers:
                    if (v.name, layer) in g.keys and (copper.THROUGH in p.layers or layer in p.layers):
                        g.merge(stack_node(v.name, layer), stack_node(p.name, layer if copper.THROUGH in p.layers
                                                                      else next(iter(p.layers))))
    for a in range(len(vias)):
        for b in range(a + 1, len(vias)):
            va, vb = vias[a], vias[b]
            if math.dist((va.data["x"], va.data["y"]), (vb.data["x"], vb.data["y"])) <= \
                    (va.data["diameter"] + vb.data["diameter"]) / 2:
                for layer in layers:
                    if (va.name, layer) in g.keys and (vb.name, layer) in g.keys:
                        g.merge(g.keys[(va.name, layer)], g.keys[(vb.name, layer)])
    # Poured pieces are ideal: whatever touches one on its layer shares its node.
    for pr in pours:
        layer = next(iter(pr.layers))
        hub = g.node(("pour", pr.name), pr.name)
        for p in pads:
            if (copper.THROUGH in p.layers or layer in p.layers) and copper.touches(p, pr):
                g.merge(hub, stack_node(p.name, layer if copper.THROUGH in p.layers else layer))
        for v in vias:
            if copper.touches(v, pr):
                g.merge(hub, stack_node(v.name, layer))
        for k in point_keys:
            if k[1] == layer and copper.point_in_pour(k[2] * SNAP, k[3] * SNAP, pr.data):
                g.merge(hub, g.keys[k])

    pad_nodes = {}
    for p in pads:
        ids = [g.keys[k] for k in g.keys if k[0] == p.name]
        if not ids:
            ids = [stack_node(p.name, next(iter(p.layers)) if copper.THROUGH not in p.layers else layers[0])]
        pad_nodes[p.name] = ids
    return g, pad_nodes


def solve(g: Net, sources: list[int], loads: dict[int, float], iters: int = 5000, tol: float = 1e-12):
    """Voltage drop (V) at every merged node, relative to the sources. Jacobi-preconditioned CG."""
    root = {i: g.find(i) for i in range(len(g.parent))}
    src = {root[i] for i in sources}
    adj: dict[int, list[tuple[int, float]]] = {}
    for e in g.edges:
        a, b = root[e.a], root[e.b]
        if a == b:
            continue
        gc = 1.0 / max(e.r, 1e-12)
        adj.setdefault(a, []).append((b, gc))
        adj.setdefault(b, []).append((a, gc))
    # only the part reachable from a source can be solved
    seen, stack = set(src), list(src)
    while stack:
        n = stack.pop()
        for m, _ in adj.get(n, []):
            if m not in seen:
                seen.add(m)
                stack.append(m)
    free = sorted(n for n in seen if n not in src)
    index = {n: i for i, n in enumerate(free)}
    b = [0.0] * len(free)
    for n, amps in loads.items():
        r = root[n]
        if r in index:
            b[index[r]] += amps
    diag = [sum(gc for _, gc in adj[n]) for n in free]
    x = [0.0] * len(free)

    def mul(v):
        out = [diag[i] * v[i] for i in range(len(free))]
        for n in free:
            i = index[n]
            for m, gc in adj[n]:
                if m in index:
                    out[i] -= gc * v[index[m]]
        return out

    r = b[:]
    z = [r[i] / diag[i] for i in range(len(free))]
    p = z[:]
    rz = sum(a * c for a, c in zip(r, z))
    for _ in range(iters):
        if rz < tol * max(1.0, sum(c * c for c in b)):
            break
        ap = mul(p)
        alpha = rz / sum(a * c for a, c in zip(p, ap))
        x = [xi + alpha * pi for xi, pi in zip(x, p)]
        r = [ri - alpha * ai for ri, ai in zip(r, ap)]
        z = [r[i] / diag[i] for i in range(len(free))]
        rz_new = sum(a * c for a, c in zip(r, z))
        p = [z[i] + rz_new / rz * p[i] for i in range(len(free))]
        rz = rz_new
    drop = {n: 0.0 for n in src}
    drop.update({n: x[index[n]] for n in free})
    return drop, root, seen


def edge_current(e: Edge, drop: dict, root: dict) -> float | None:
    a, b = root[e.a], root[e.b]
    if a not in drop or b not in drop:
        return None
    return abs(drop[a] - drop[b]) / max(e.r, 1e-12)


def delta_t_at(current_a: float, area_mm2: float, internal: bool) -> float:
    """Temperature rise (K) for a current in a conductor of this cross section (IPC-2221)."""
    if current_a <= 0 or area_mm2 <= 0:
        return 0.0
    mil2 = area_mm2 / (MM_PER_MIL ** 2)
    return (current_a / ((0.024 if internal else 0.048) * mil2 ** 0.725)) ** (1 / 0.44)
