#!/usr/bin/env python3
"""Rank placement alternatives against a baseline, lexicographically. Read-only.

Tier 0 (hard): same designators, every part inside the outline, no same-side
        body overlap (bbox, else pad extents), locked parts unmoved, same
        pad-to-net connectivity. A failing candidate is rejected.
Tier 1 (critical): every critical pair gap (part or pin, edge-to-edge) must
        not grow by more than --tol-mm over the baseline. Regression rejects;
        a smaller summed gap (by > 0.1 mm) wins.
Tier 2: total HPWL of signal nets (ground and power excluded); lower wins when
        the difference exceeds --hpwl-eps (fraction, default 1%).
Tier 3: share of part origins on --grid-mm.
A tie keeps the baseline: change has to earn its place.

Pairs file (JSON): {"locked": ["J1", "H1"], "critical": [{"a": "C4", "b": "U2.1"}],
  "power_nets": ["VIN"]}   (power default: name pattern, as check_layout_rules.py)

Usage: compare_layouts.py BASELINE.json CANDIDATE.json [CANDIDATE2.json ...]
          [--pairs P.json] [--tol-mm 0.1] [--grid-mm 0.05] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_layout_rules import GND, Board, gap, is_power  # noqa: E402
from hwlib import geom, netlist  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

TOL_WIN = 0.1  # mm of summed critical gap that counts as a real improvement


def body(c: dict, B: Board):
    if c.get("bbox"):
        b = c["bbox"]
        return (b["min_x"], b["min_y"], b["max_x"], b["max_y"])
    rects = [geom.pad_rect(p) for p in B.target(c["designator"])] if c.get("pads") else []
    if not rects:
        return (c["x"], c["y"], c["x"], c["y"])
    return (min(r[0] for r in rects), min(r[1] for r in rects), max(r[2] for r in rects), max(r[3] for r in rects))


def tier0(base: dict, cand: dict, B0: Board, B: Board, locked: list[str]) -> list[str]:
    bad = []
    if set(B0.comps) != set(B.comps):
        bad.append(f"designators differ: +{sorted(set(B.comps) - set(B0.comps))} -{sorted(set(B0.comps) - set(B.comps))}")
    o = cand.get("outline")
    bodies = {r: body(c, B) for r, c in B.comps.items()}
    if o:
        for r, bb in bodies.items():
            if bb[0] < o["min_x"] or bb[1] < o["min_y"] or bb[2] > o["max_x"] or bb[3] > o["max_y"]:
                bad.append(f"{r} outside the outline")
    refs = sorted(bodies)
    for i, a in enumerate(refs):
        for b in refs[i + 1:]:
            ca, cb = B.comps[a], B.comps[b]
            if ca.get("side", "top") == cb.get("side", "top") and geom.rects_overlap(bodies[a], bodies[b]):
                bad.append(f"{a} overlaps {b}")
    for r in locked:
        if r in B0.comps and r in B.comps:
            c0, c1 = B0.comps[r], B.comps[r]
            if math.dist((c0["x"], c0["y"]), (c1["x"], c1["y"])) > 1e-3 or c0.get("rotation") != c1.get("rotation"):
                bad.append(f"locked part {r} moved")
    n0, n1 = netlist.from_board(base)["nets"], netlist.from_board(cand)["nets"]
    if sorted(map(sorted, n0.values())) != sorted(map(sorted, n1.values())):
        bad.append("pad-to-net connectivity differs from the baseline")
    return bad


def hpwl(B: Board, pairs: dict) -> float:
    total = 0.0
    for net, pads in B.net_pads.items():
        if GND.match(net) or is_power(net, pairs) or len(pads) < 2:
            continue
        xs, ys = [p["x"] for p in pads], [p["y"] for p in pads]
        total += (max(xs) - min(xs)) + (max(ys) - min(ys))
    return total


def on_grid(B: Board, grid: float) -> float:
    ok = sum(1 for c in B.comps.values() if all(abs(c[k] / grid - round(c[k] / grid)) < 1e-3 for k in ("x", "y")))
    return ok / max(1, len(B.comps))


def score(name: str, base: dict, cand: dict, pairs: dict, tol: float, grid: float) -> dict:
    B0, B = Board(base), Board(cand)
    s = {"name": name, "tier0": tier0(base, cand, B0, B, pairs.get("locked", [])), "tier1": [], "critical_mm": 0.0}
    for cp in pairs.get("critical", []):
        g0, g1 = gap(B0.target(cp["a"]), B0.target(cp["b"])), gap(B.target(cp["a"]), B.target(cp["b"]))
        s["critical_mm"] = round(s["critical_mm"] + g1, 3)
        if g1 > g0 + tol:
            s["tier1"].append(f"{cp['a']}-{cp['b']}: {g0:.2f} -> {g1:.2f} mm")
    s["hpwl_mm"], s["grid_share"] = round(hpwl(B, pairs), 3), round(on_grid(B, grid), 3)
    return s


def better(c: dict, b: dict, eps: float) -> tuple[bool, str]:
    """Is candidate c strictly better than b (both feasible)?"""
    if c["critical_mm"] < b["critical_mm"] - TOL_WIN:
        return True, f"critical gaps {b['critical_mm']} -> {c['critical_mm']} mm"
    if c["critical_mm"] > b["critical_mm"] + TOL_WIN:
        return False, f"critical gaps worse ({c['critical_mm']} vs {b['critical_mm']} mm)"
    if c["hpwl_mm"] < b["hpwl_mm"] * (1 - eps):
        return True, f"HPWL {b['hpwl_mm']} -> {c['hpwl_mm']} mm"
    if c["hpwl_mm"] > b["hpwl_mm"] * (1 + eps):
        return False, f"HPWL worse ({c['hpwl_mm']} vs {b['hpwl_mm']} mm)"
    if c["grid_share"] > b["grid_share"]:
        return True, f"HPWL tied; grid share {b['grid_share']} -> {c['grid_share']}"
    return False, "tie: baseline kept"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("baseline")
    ap.add_argument("candidates", nargs="+")
    ap.add_argument("--pairs")
    ap.add_argument("--tol-mm", type=float, default=0.1)
    ap.add_argument("--grid-mm", type=float, default=0.05)
    ap.add_argument("--hpwl-eps", type=float, default=0.01)
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    pairs = {}
    if a.pairs:
        try:
            with open(a.pairs, encoding="utf-8") as fh:
                pairs = json.load(fh)
        except (OSError, json.JSONDecodeError) as exc:
            raise InputError(f"cannot read pairs {a.pairs}: {exc}")
    base = geom.load_board(a.baseline)
    rep = Report("compare_layouts", {"baseline": a.baseline, "candidates": a.candidates, "tol_mm": a.tol_mm})
    b = score("baseline", base, base, pairs, a.tol_mm, a.grid_mm)
    best, why = b, "no candidate beats the baseline"
    rows = [b]
    for path in a.candidates:
        s = score(path, base, geom.load_board(path), pairs, a.tol_mm, a.grid_mm)
        rows.append(s)
        if s["tier0"]:
            rep.add("tier0_infeasible", "warning", "; ".join(s["tier0"][:5]), path, issues=s["tier0"])
            continue
        if s["tier1"]:
            rep.add("tier1_regression", "warning", "; ".join(s["tier1"]), path, issues=s["tier1"])
            continue
        win, reason = better(s, best, a.hpwl_eps)
        rep.add("tier2_3", "info", reason, path)
        if win:
            best, why = s, reason
    if b["tier0"]:
        rep.add("baseline_infeasible", "error", "; ".join(b["tier0"][:5]), a.baseline, issues=b["tier0"])
    rep.metrics = {"verdict": "keep_baseline" if best is b else "adopt_candidate", "winner": best["name"],
                   "reason": why, "scores": rows}
    rep.limitations = [
        "bodies are component bboxes when captured, else pad extents: courtyards and 3D need pcb_check_placement_collision",
        "HPWL is a placement proxy; routability and thermal spreading are judged by pcb_layout_audit and review",
    ]
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
