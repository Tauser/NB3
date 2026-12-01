#!/usr/bin/env python3
"""Validate KiCad footprints (.kicad_mod) against a datasheet-derived spec,
and run structural checks. Read-only.

Spec JSON (one per footprint, written from the datasheet with page reference):
  {"source": "datasheet rev, page", "tolerance_mm": 0.05,
   "pads": [{"number": "1", "x": -0.95, "y": 1.1, "w": 0.6, "h": 1.0}, ...],
   "pad_count": 6, "pitch_mm": 0.95}

Structural checks (no spec needed): duplicate pad numbers, courtyard and
fabrication layers present, reference text present, 3D model referenced,
pad 1 present, through-hole pads have a drill.

Usage: validate_footprints.py FOOTPRINT.kicad_mod [--spec spec.json] [-o out.json]
       validate_footprints.py DIR.pretty  (structural checks for every footprint)
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import kicad  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402


def structural(rep: Report, fp: dict) -> None:
    name = fp["name"]
    numbers = Counter(p["number"] for p in fp["pads"] if p["number"])
    for num, n in numbers.items():
        if n > 1:
            rep.add("duplicate_pad_number", "info", f"pad {num} appears {n} times (fine for EP/thermal splits; confirm)", name)
    if not any(l.endswith("CrtYd") for l in fp["layers_used"]):
        rep.add("no_courtyard", "error", "no courtyard layer", name)
    if not any(l.endswith("Fab") for l in fp["layers_used"]):
        rep.add("no_fab_layer", "warning", "no fabrication/assembly outline", name)
    if not any(k in fp["texts"] for k in ("reference",)):
        rep.add("no_reference_text", "warning", "no reference designator text", name)
    if not fp["models"]:
        rep.add("no_3d_model", "warning", "no 3D model referenced (mechanical check impossible)", name)
    if fp["pads"] and not any(p["number"] in ("1", "A1") for p in fp["pads"]):
        rep.add("no_pin1", "warning", "no pad numbered 1 or A1", name)
    for p in fp["pads"]:
        if p["type"] == "thru_hole" and not p["drill"]:
            rep.add("tht_without_drill", "error", f"through-hole pad {p['number']} has no round drill", name)


def against_spec(rep: Report, fp: dict, spec: dict) -> None:
    tol = float(spec.get("tolerance_mm", 0.05))
    name = fp["name"]
    copper = [p for p in fp["pads"] if p["number"]]
    if "pad_count" in spec and len({p["number"] for p in copper}) != spec["pad_count"]:
        rep.add("pad_count", "error", f"{len({p['number'] for p in copper})} numbered pads, spec {spec['pad_count']}", name)
    by_num: dict[str, list] = {}
    for p in copper:
        by_num.setdefault(p["number"], []).append(p)
    for sp in spec.get("pads", []):
        cand = by_num.get(str(sp["number"]))
        if not cand:
            rep.add("pad_missing", "error", f"pad {sp['number']} missing", name)
            continue
        p = min(cand, key=lambda q: math.dist((q["x"], q["y"]), (sp["x"], sp["y"])))
        d = math.dist((p["x"], p["y"]), (sp["x"], sp["y"]))
        if d > tol:
            rep.add("pad_position", "error", f"pad {sp['number']} at ({p['x']},{p['y']}) is {d:.3f} mm from spec", name)
        for k in ("w", "h"):
            if k in sp and abs(p[k] - sp[k]) > tol:
                # allow 90-degree swapped size
                if not ({round(p["w"], 3), round(p["h"], 3)} == {round(sp.get("w", -1), 3), round(sp.get("h", -1), 3)}):
                    rep.add("pad_size", "error", f"pad {sp['number']} {k}={p[k]} vs spec {sp[k]}", name)
                    break
    if "pitch_mm" in spec:
        xs = sorted({round(p["x"], 4) for p in copper})
        ys = sorted({round(p["y"], 4) for p in copper})
        steps = [b - a for seq in (xs, ys) for a, b in zip(seq, seq[1:]) if b - a > 1e-6]
        if steps and abs(min(steps) - spec["pitch_mm"]) > tol:
            rep.add("pitch", "error", f"smallest pad step {min(steps):.3f} mm vs spec pitch {spec['pitch_mm']}", name)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("path")
    ap.add_argument("--spec")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    if os.path.isdir(a.path):
        files = sorted(os.path.join(a.path, f) for f in os.listdir(a.path) if f.endswith(".kicad_mod"))
        if not files:
            raise InputError(f"no .kicad_mod in {a.path}")
        if a.spec:
            raise InputError("--spec applies to a single footprint")
    else:
        files = [a.path]
    rep = Report("validate_footprints", {"path": a.path, "spec": a.spec})
    for f in files:
        fp = kicad.read_footprint(f)
        structural(rep, fp)
        if a.spec:
            try:
                spec = json.load(open(a.spec, encoding="utf-8"))
            except (OSError, json.JSONDecodeError) as exc:
                raise InputError(f"cannot read spec: {exc}")
            rep.inputs["spec_source"] = spec.get("source", "")
            if not spec.get("source"):
                rep.add("spec_without_source", "warning", "spec has no datasheet source/page")
            against_spec(rep, fp, spec)
    rep.metrics = {"footprints": len(files)}
    rep.limitations = [
        "solder mask/paste expansion and courtyard clearance values are not compared",
        "3D model alignment is not checked here (use footprint_check_3d_model in the MCP)",
        "Altium .PcbLib is binary: use the MCP lib_audit_* tools for Altium libraries",
    ]
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
