#!/usr/bin/env python3
"""Analyze component placement from a pick-and-place CSV, a .kicad_pcb or a
neutral board JSON. Read-only.

Checks: non-orthogonal rotations, duplicate positions, parts outside / near
the board outline, side distribution, rotation consistency per prefix,
off-grid positions (optional). With pads+nets (KiCad / neutral JSON) or
--netlist + PnP it also reports half-perimeter wire length (HPWL) per net and
the decoupling-capacitor distance to the nearest IC pin on the same rail.

Usage:
  analyze_placement.py BOARD.(csv|kicad_pcb|json) [--outline minx,miny,maxx,maxy]
      [--edge-mm 1.0] [--grid-mm 0.05] [--netlist NET] [--units mm|mil] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import math
import os
import re
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import kicad, netlist  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402
from hwlib.tables import read_pnp  # noqa: E402

GND_NAMES = re.compile(r"^(A|D|P|S)?GND\w*$", re.I)


def load_board(path: str, units: str) -> dict:
    low = path.lower()
    if low.endswith(".kicad_pcb"):
        return kicad.read_board(path)
    if low.endswith(".json"):
        try:
            return json.load(open(path, encoding="utf-8"))
        except json.JSONDecodeError as exc:
            raise InputError(f"bad board JSON: {exc}")
    parts = read_pnp(path, units)
    return {"units": "mm", "components": [dict(p, pads=[]) for p in parts], "tracks": [], "vias": [], "outline": None}


def prefix(ref: str) -> str:
    m = re.match(r"[A-Za-z]+", ref)
    return m.group(0).upper() if m else "?"


def analyze(board: dict, outline: dict | None, edge_mm: float, grid_mm: float | None, net: dict | None) -> Report:
    rep = Report("analyze_placement", {"source": board.get("source", ""), "edge_mm": edge_mm, "grid_mm": grid_mm})
    comps = board.get("components", [])
    if not comps:
        raise InputError("no components found")
    outline = outline or board.get("outline")
    pos = Counter()
    rot_by_prefix: dict[str, Counter] = defaultdict(Counter)
    for c in comps:
        ref = c["designator"]
        rot = round(c.get("rotation", 0.0), 3) % 360
        if rot % 90:
            rep.add("non_orthogonal_rotation", "warning", f"rotation {rot} deg (needs justification)", ref)
        rot_by_prefix[prefix(ref)][(c.get("side", "top"), rot % 180)] += 1
        key = (round(c["x"], 3), round(c["y"], 3), c.get("side", "top"))
        pos[key] += 1
        if grid_mm:
            for axis in ("x", "y"):
                q = c[axis] / grid_mm
                if abs(q - round(q)) > 1e-3:
                    rep.add("off_grid", "info", f"{axis}={c[axis]:.4f} not on {grid_mm} mm grid", ref)
                    break
        if outline:
            x, y = c["x"], c["y"]
            if not (outline["min_x"] <= x <= outline["max_x"] and outline["min_y"] <= y <= outline["max_y"]):
                rep.add("outside_outline", "error", f"origin ({x:.2f},{y:.2f}) outside board outline", ref)
            else:
                d = min(x - outline["min_x"], outline["max_x"] - x, y - outline["min_y"], outline["max_y"] - y)
                if d < edge_mm and not prefix(ref) in ("J", "P", "H", "MH", "SW", "ANT", "FID"):
                    rep.add("near_edge", "warning", f"origin {d:.2f} mm from edge (< {edge_mm})", ref, distance_mm=round(d, 3))
    for key, n in pos.items():
        if n > 1:
            refs = [c["designator"] for c in comps if (round(c["x"], 3), round(c["y"], 3), c.get("side", "top")) == key]
            rep.add("duplicate_position", "error", f"{n} parts share origin {key[:2]} on {key[2]}", ",".join(refs))

    consistency = {}
    for pfx, cnt in rot_by_prefix.items():
        total = sum(cnt.values())
        consistency[pfx] = {"parts": total, "dominant_orientation_share": round(max(cnt.values()) / total, 3)}
        if pfx in ("R", "C", "L", "D", "LED") and total >= 4 and max(cnt.values()) / total < 0.6:
            rep.add("orientation_mixed", "info", f"{pfx}: no orientation shared by >=60% of parts (check if justified)", pfx)

    hpwl = {}
    decap = []
    pads_by_ref = {c["designator"]: c.get("pads", []) for c in comps}
    have_pads = any(pads_by_ref.values())
    nets = netlist.from_board(board)["nets"] if have_pads else (net["nets"] if net else {})
    if nets:
        centers = {c["designator"]: (c["x"], c["y"]) for c in comps}
        pad_xy = {}
        for c in comps:
            for p in c.get("pads", []):
                pad_xy[f"{c['designator']}.{p['number']}"] = (p["x"], p["y"])
        for name, nodes in nets.items():
            pts = [pad_xy.get(n) or centers.get(n.split(".")[0]) for n in nodes]
            pts = [p for p in pts if p]
            if len(pts) >= 2 and not GND_NAMES.match(name):
                xs, ys = [p[0] for p in pts], [p[1] for p in pts]
                hpwl[name] = round((max(xs) - min(xs)) + (max(ys) - min(ys)), 3)
        if have_pads:
            for name, nodes in nets.items():
                if GND_NAMES.match(name):
                    continue
                caps = [n for n in nodes if prefix(n) == "C"]
                ics = [n for n in nodes if prefix(n) == "U"]
                for cap in caps:
                    if cap not in pad_xy or not ics:
                        continue
                    best = min(ics, key=lambda u: math.dist(pad_xy[cap], pad_xy.get(u, centers[u.split('.')[0]])))
                    d = math.dist(pad_xy[cap], pad_xy.get(best, centers[best.split('.')[0]]))
                    decap.append({"net": name, "cap_pad": cap, "nearest_ic_pin": best, "distance_mm": round(d, 3)})
    sides = Counter(c.get("side", "top") for c in comps)
    rep.metrics = {
        "components": len(comps),
        "sides": dict(sides),
        "outline": outline,
        "orientation_consistency": consistency,
        "hpwl_total_mm": round(sum(hpwl.values()), 3) if hpwl else None,
        "hpwl_by_net_mm": dict(sorted(hpwl.items(), key=lambda kv: -kv[1])[:50]),
        "decoupling_distance": sorted(decap, key=lambda d: -d["distance_mm"])[:50],
    }
    rep.limitations = [
        "uses component origins / pad centres only: courtyard overlap and 3D collisions need the CAD (pcb_check_placement_collision)",
        "decoupling distance is geometric to the nearest IC pin on the same net; the electrically relevant pin must be confirmed by inspection",
        "HPWL is a placement-quality proxy, not routed length",
    ]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("board")
    ap.add_argument("--outline", help="min_x,min_y,max_x,max_y in mm")
    ap.add_argument("--edge-mm", type=float, default=1.0)
    ap.add_argument("--grid-mm", type=float)
    ap.add_argument("--netlist")
    ap.add_argument("--units", default="mm", choices=["mm", "mil"], help="unit for unit-less CSV coordinates")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    outline = None
    if a.outline:
        try:
            v = [float(s) for s in a.outline.split(",")]
            outline = {"min_x": v[0], "min_y": v[1], "max_x": v[2], "max_y": v[3]}
        except (ValueError, IndexError):
            raise InputError("--outline needs min_x,min_y,max_x,max_y")
    board = load_board(a.board, a.units)
    net = netlist.read(a.netlist) if a.netlist else None
    return emit(analyze(board, outline, a.edge_mm, a.grid_mm, net), a.out)


if __name__ == "__main__":
    run_main(main)
