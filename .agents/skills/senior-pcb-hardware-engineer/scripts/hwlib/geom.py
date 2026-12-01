"""Planar geometry on the neutral board schema (mm). Pure functions."""
from __future__ import annotations

import json
import math

from . import kicad
from .report import InputError


def load_board(path: str) -> dict:
    """Neutral board from a .kicad_pcb or a neutral JSON (e.g. altium_to_neutral.py output)."""
    if path.lower().endswith(".kicad_pcb"):
        return kicad.read_board(path)
    try:
        with open(path, encoding="utf-8") as fh:
            board = json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read board JSON {path}: {exc}")
    if not isinstance(board, dict) or not isinstance(board.get("components"), list):
        raise InputError(f"{path}: not a neutral board (needs a 'components' list)")
    return board


def pad_rect(p: dict) -> tuple[float, float, float, float]:
    """Axis-aligned extent of a pad (min_x, min_y, max_x, max_y). Pads without size are points."""
    w, h = float(p.get("w", 0) or 0), float(p.get("h", 0) or 0)
    t = math.radians(float(p.get("rotation", 0) or 0))
    ex = (abs(w * math.cos(t)) + abs(h * math.sin(t))) / 2
    ey = (abs(w * math.sin(t)) + abs(h * math.cos(t))) / 2
    return (p["x"] - ex, p["y"] - ey, p["x"] + ex, p["y"] + ey)


def rect_area(r) -> float:
    return max(0.0, r[2] - r[0]) * max(0.0, r[3] - r[1])


def rect_dist(a, b) -> float:
    """Edge-to-edge distance between two rectangles (0 when they touch or overlap)."""
    dx = max(0.0, a[0] - b[2], b[0] - a[2])
    dy = max(0.0, a[1] - b[3], b[1] - a[3])
    return math.hypot(dx, dy)


def rects_overlap(a, b, tol: float = 1e-6) -> bool:
    return a[0] < b[2] - tol and b[0] < a[2] - tol and a[1] < b[3] - tol and b[1] < a[3] - tol


def in_rect(x: float, y: float, r, margin: float = 0.0) -> bool:
    return r[0] - margin <= x <= r[2] + margin and r[1] - margin <= y <= r[3] + margin


def point_seg_dist(px: float, py: float, x1: float, y1: float, x2: float, y2: float) -> float:
    dx, dy = x2 - x1, y2 - y1
    L2 = dx * dx + dy * dy
    t = 0.0 if L2 == 0 else max(0.0, min(1.0, ((px - x1) * dx + (py - y1) * dy) / L2))
    return math.hypot(px - (x1 + t * dx), py - (y1 + t * dy))


def _cross(ax, ay, bx, by, cx, cy) -> float:
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)


def seg_seg_dist(a, b) -> float:
    """Centre-line distance between segments a=(x1,y1,x2,y2) and b (0 when they cross)."""
    d1, d2 = _cross(*a[:2], *a[2:], *b[:2]), _cross(*a[:2], *a[2:], *b[2:])
    d3, d4 = _cross(*b[:2], *b[2:], *a[:2]), _cross(*b[:2], *b[2:], *a[2:])
    if d1 * d2 < 0 and d3 * d4 < 0:
        return 0.0
    return min(point_seg_dist(*a[:2], *b), point_seg_dist(*a[2:], *b),
               point_seg_dist(*b[:2], *a), point_seg_dist(*b[2:], *a))


def rect_seg_dist(r, s) -> float:
    """Distance from a rectangle to a segment centre line (0 when the segment enters it)."""
    if in_rect(s[0], s[1], r) or in_rect(s[2], s[3], r):
        return 0.0
    edges = [(r[0], r[1], r[2], r[1]), (r[2], r[1], r[2], r[3]), (r[2], r[3], r[0], r[3]), (r[0], r[3], r[0], r[1])]
    return min(seg_seg_dist(e, s) for e in edges)


def mst_length(points: list[tuple[float, float]]) -> float:
    """Rectilinear-free (Euclidean) minimum spanning tree length, Prim O(n^2)."""
    if len(points) < 2:
        return 0.0
    best = {i: math.dist(points[0], points[i]) for i in range(1, len(points))}
    total = 0.0
    while best:
        i = min(best, key=best.get)
        total += best.pop(i)
        for j in best:
            best[j] = min(best[j], math.dist(points[i], points[j]))
    return total


def same_layer_family(layer_a: str, layer_b: str) -> bool:
    """True when two copper layers can touch: equal, or either is MultiLayer (through-hole/via)."""
    return layer_a == layer_b or "MultiLayer" in (layer_a, layer_b)
