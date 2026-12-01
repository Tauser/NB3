#!/usr/bin/env python3
"""Check an exported Gerber/Excellon set against a fab profile. Read-only.

Checks: required layers present (copper per layer count, mask, silk, outline,
drill), units declared, smallest drawn aperture on copper layers vs track
limits, smallest drill vs via/PTH limits, smallest aperture on silk vs silk
line limit, profile consistency (class targets not below fab limits).
Fab-limit violations are errors; values below internal targets are warnings
(allowed only as registered local exceptions).

Usage: validate_manufacturing.py GERBER_DIR --profile jlcpcb [--class X]
           [--layers 4] [-o out.json]
"""
from __future__ import annotations

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import gerber, profiles  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

EPS = 1e-4


def _check(rep: Report, what: str, value: float, limit, target, loc: str) -> None:
    if limit is not None and value + EPS < limit:
        rep.add(what, "error", f"{value:.3f} mm below fab limit {limit} mm", loc)
    elif target is not None and value + EPS < target:
        rep.add(what, "warning", f"{value:.3f} mm below internal target {target} mm (exception must be registered)", loc)
    if limit is None:
        rep.add(what + "_limit_unknown", "info", "fab limit not verified in profile", loc)


def validate(folder: str, limits: dict, targets: dict, layers: int) -> Report:
    rep = Report("validate_manufacturing", {"folder": folder, "layers": layers})
    if not os.path.isdir(folder):
        raise InputError(f"folder not found: {folder}")
    files = sorted(os.path.join(folder, f) for f in os.listdir(folder) if os.path.isfile(os.path.join(folder, f)))
    roles: dict[str, list] = {}
    gerbers, drills = [], []
    for path in files:
        head = open(path, encoding="utf-8", errors="replace").read(65536)
        if "M48" in head[:2000]:
            try:
                drills.append(gerber.read_excellon(path))
                roles.setdefault("drill", []).append(os.path.basename(path))
            except InputError as exc:
                rep.add("unreadable", "error", str(exc), os.path.basename(path))
        elif "%FS" in head or "%MO" in head:
            try:
                g = gerber.read_gerber(path)
            except InputError as exc:
                rep.add("unreadable", "error", str(exc), os.path.basename(path))
                continue
            gerbers.append(g)
            roles.setdefault(g["role"], []).append(os.path.basename(path))
    required = ["copper_top", "mask_top", "outline", "drill"]
    if layers >= 2:
        required += ["copper_bottom", "mask_bottom"]
    for r in required:
        if r not in roles:
            rep.add("missing_layer", "error", f"no file identified as {r}")
    inner = len(roles.get("copper_inner", [])) + len(roles.get("plane_inner", []))
    if layers > 2 and inner != layers - 2:
        rep.add("inner_layer_count", "error", f"expected {layers - 2} inner copper layers, found {inner}")
    if "silk_top" not in roles and "silk_bottom" not in roles:
        rep.add("missing_silk", "warning", "no silkscreen layer found")
    if "unknown" in roles:
        rep.add("unknown_files", "warning", f"files not classified: {roles['unknown']}")

    min_copper = None
    for g in gerbers:
        sizes = [g["apertures"][d]["min_dim_mm"] for d in g["draw_apertures"]
                 if d in g["apertures"] and g["apertures"][d]["min_dim_mm"]]
        sizes = [s for s in sizes if s > 0]
        if not sizes:
            continue
        smallest = min(sizes)
        name = os.path.basename(g["path"])
        if g["role"].startswith(("copper", "plane")):
            min_copper = smallest if min_copper is None else min(min_copper, smallest)
            _check(rep, "min_drawn_copper", smallest, limits.get("min_track_mm"), targets.get("min_track_mm"), name)
        elif g["role"].startswith("silk"):
            _check(rep, "min_silk_line", smallest, limits.get("min_silk_line_mm"), targets.get("min_silk_line_mm"), name)

    min_drill = {"plated": None, "non_plated": None}
    for d in drills:
        used = [d["tools"][t] for t in d["tools"] if d["hits"].get(t, 0) > 0]
        if not used:
            continue
        smallest = min(used)
        key = "non_plated" if d["plated"] is False else "plated"
        min_drill[key] = smallest if min_drill[key] is None else min(min_drill[key], smallest)
        name = os.path.basename(d["path"])
        if d["plated"] is False:
            _check(rep, "min_npth_drill", smallest, limits.get("min_npth_drill_mm"), targets.get("min_npth_drill_mm"), name)
        else:
            _check(rep, "min_plated_drill", smallest, limits.get("min_via_drill_mm"), targets.get("min_via_drill_mm"), name)
            if d["plated"] is None:
                rep.add("drill_plating_unknown", "info", "plated/non-plated not declared; treated as plated", name)
    # de-duplicate repeated 'limit unknown' notes
    seen, uniq = set(), []
    for f in rep.findings:
        k = (f.check, f.location)
        if k not in seen:
            seen.add(k)
            uniq.append(f)
    rep.findings = uniq
    rep.metrics = {"files": len(files), "roles": roles, "min_drawn_copper_mm": min_copper, "min_drill_mm": min_drill}
    rep.limitations = [
        "smallest drawn aperture approximates the minimum track width; it does not measure spacing, annular ring or copper-to-edge",
        "aperture macros (AM) are not sized",
        "use a Gerber viewer and the fab's own DFM check before ordering",
    ]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folder")
    ap.add_argument("--profile", required=True)
    ap.add_argument("--class", dest="design_class")
    ap.add_argument("--layers", type=int, default=2)
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    limits, targets, problems = profiles.effective(
        profiles.load(a.profile), profiles.load(a.design_class) if a.design_class else None, a.layers)
    rep = validate(a.folder, limits, targets, a.layers)
    rep.inputs.update({"profile": a.profile, "class": a.design_class})
    for p in problems:
        rep.add("profile_config", "error", p)
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
