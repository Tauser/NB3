#!/usr/bin/env python3
"""Compare two revisions by their BOM and/or pick-and-place exports. Read-only.

BOM: parts added/removed, value, footprint, MPN or DNP changes.
PnP: parts added/removed, moved (> --move-tol mm), rotated, side flipped.
Everything is reported as info (a diff is a fact, not a defect); use it as
evidence in an ECO or a before/after comparison.

Usage: compare_revisions.py [--bom OLD.csv NEW.csv] [--pnp OLD.csv NEW.csv]
           [--move-tol 0.01] [--units mm|mil] [-o out.json]
"""
from __future__ import annotations

import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402
from hwlib.tables import read_bom, read_pnp  # noqa: E402


def bom_map(path: str) -> dict:
    out = {}
    for it in read_bom(path):
        for r in it["designators"]:
            out[r] = {k: it[k] for k in ("comment", "footprint", "mpn", "dnp")}
    return out


def diff_bom(rep: Report, old: dict, new: dict) -> dict:
    added, removed, changed = sorted(set(new) - set(old)), sorted(set(old) - set(new)), 0
    for r in added:
        rep.add("bom_added", "info", f"added: {new[r]['comment']} {new[r]['mpn']}", r)
    for r in removed:
        rep.add("bom_removed", "info", f"removed: {old[r]['comment']} {old[r]['mpn']}", r)
    for r in sorted(set(old) & set(new)):
        for k in ("comment", "footprint", "mpn", "dnp"):
            if old[r][k] != new[r][k]:
                changed += 1
                rep.add(f"bom_{k}_changed", "info", f"{k}: {old[r][k]!r} -> {new[r][k]!r}", r)
    return {"added": len(added), "removed": len(removed), "field_changes": changed}


def diff_pnp(rep: Report, old: list, new: list, tol: float) -> dict:
    o = {p["designator"]: p for p in old}
    n = {p["designator"]: p for p in new}
    moved = rotated = flipped = 0
    for r in sorted(set(n) - set(o)):
        rep.add("pnp_added", "info", "new placement", r)
    for r in sorted(set(o) - set(n)):
        rep.add("pnp_removed", "info", "placement removed", r)
    for r in sorted(set(o) & set(n)):
        a, b = o[r], n[r]
        d = math.dist((a["x"], a["y"]), (b["x"], b["y"]))
        if d > tol:
            moved += 1
            rep.add("moved", "info", f"moved {d:.3f} mm", r, dx=round(b["x"] - a["x"], 4), dy=round(b["y"] - a["y"], 4))
        if abs((a["rotation"] - b["rotation"] + 180) % 360 - 180) > 0.01:
            rotated += 1
            rep.add("rotated", "info", f"rotation {a['rotation']} -> {b['rotation']}", r)
        if a["side"] != b["side"]:
            flipped += 1
            rep.add("side_changed", "info", f"{a['side']} -> {b['side']}", r)
    return {"added": len(set(n) - set(o)), "removed": len(set(o) - set(n)), "moved": moved, "rotated": rotated, "side_changed": flipped}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bom", nargs=2, metavar=("OLD", "NEW"))
    ap.add_argument("--pnp", nargs=2, metavar=("OLD", "NEW"))
    ap.add_argument("--move-tol", type=float, default=0.01)
    ap.add_argument("--units", default="mm", choices=["mm", "mil"])
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    if not a.bom and not a.pnp:
        raise InputError("give --bom and/or --pnp")
    rep = Report("compare_revisions", {"bom": a.bom, "pnp": a.pnp, "move_tol_mm": a.move_tol})
    if a.bom:
        rep.metrics["bom"] = diff_bom(rep, bom_map(a.bom[0]), bom_map(a.bom[1]))
    if a.pnp:
        rep.metrics["pnp"] = diff_pnp(rep, read_pnp(a.pnp[0], a.units), read_pnp(a.pnp[1], a.units), a.move_tol)
    rep.limitations = ["copper changes are not compared here: use analyze_routing.py on both revisions"]
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
