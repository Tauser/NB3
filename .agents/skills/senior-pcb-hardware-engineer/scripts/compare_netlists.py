#!/usr/bin/env python3
"""Compare two netlists (Protel/Altium .NET, KiCad export, neutral JSON, or a
.kicad_pcb whose pads carry nets). Read-only.

Electrical comparison is by pin sets, so a pure rename is reported as a rename,
not as a change. Reports: components added/removed/changed value or footprint,
nets renamed, nets whose pin set changed (pins moved between nets), nets added
or removed. Any electrical difference is an error (use it to prove a layout
rebuild preserved the netlist).

Usage: compare_netlists.py REFERENCE CANDIDATE [--ignore-unconnected] [-o out.json]
"""
from __future__ import annotations

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import kicad, netlist  # noqa: E402
from hwlib.report import Report, emit, run_main  # noqa: E402


def load(path: str) -> dict:
    if path.lower().endswith(".kicad_pcb"):
        return netlist.from_board(kicad.read_board(path))
    return netlist.read(path)


def compare(ref: dict, cand: dict, ignore_unconnected: bool) -> Report:
    rep = Report("compare_netlists", {})
    rc, cc = ref["components"], cand["components"]
    for r in sorted(set(rc) - set(cc)):
        rep.add("component_removed", "error", "component missing in candidate", r)
    for r in sorted(set(cc) - set(rc)):
        rep.add("component_added", "error", "component only in candidate", r)
    for r in sorted(set(rc) & set(cc)):
        for field in ("value", "footprint"):
            a, b = rc[r].get(field, ""), cc[r].get(field, "")
            if a and b and a != b:
                rep.add(f"component_{field}_changed", "warning", f"{field} '{a}' -> '{b}'", r)

    def norm(nets: dict) -> dict:
        out = {}
        for name, pins in nets.items():
            if ignore_unconnected and len(pins) < 2:
                continue
            out[name] = frozenset(pins)
        return out

    rn, cn = norm(ref["nets"]), norm(cand["nets"])
    by_pins_c = {pins: name for name, pins in cn.items()}
    matched_c = set()
    renamed = changed = 0
    for name, pins in sorted(rn.items()):
        if name in cn and cn[name] == pins:
            matched_c.add(name)
            continue
        if pins in by_pins_c:
            renamed += 1
            matched_c.add(by_pins_c[pins])
            rep.add("net_renamed", "warning", f"'{name}' -> '{by_pins_c[pins]}' (same pins)", name)
            continue
        changed += 1
        if name in cn:
            matched_c.add(name)
            lost, gained = sorted(pins - cn[name]), sorted(cn[name] - pins)
            rep.add("net_changed", "error", f"pins changed: -{lost} +{gained}", name, removed=lost, added=gained)
        else:
            rep.add("net_removed", "error", f"net absent in candidate ({len(pins)} pins)", name, pins=sorted(pins))
    for name in sorted(set(cn) - matched_c):
        rep.add("net_added", "error", f"net only in candidate ({len(cn[name])} pins)", name, pins=sorted(cn[name]))
    rep.metrics = {
        "reference": {"components": len(rc), "nets": len(rn)},
        "candidate": {"components": len(cc), "nets": len(cn)},
        "renamed_nets": renamed, "changed_nets": changed,
        "electrically_identical": not any(f.severity == "error" for f in rep.findings),
    }
    rep.limitations = ["pin numbering must match between sources (e.g. Altium pad designators vs symbol pin numbers)"]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("reference")
    ap.add_argument("candidate")
    ap.add_argument("--ignore-unconnected", action="store_true", help="skip single-pin nets")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    rep = compare(load(a.reference), load(a.candidate), a.ignore_unconnected)
    rep.inputs = {"reference": a.reference, "candidate": a.candidate}
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
