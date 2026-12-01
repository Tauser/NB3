#!/usr/bin/env python3
"""One-shot audit of a board file: placement + routing (+ profile) and,
optionally, netlist equivalence against a reference. Read-only.

Inputs: a .kicad_pcb or a neutral board JSON (schema in hwlib/kicad.py).
Altium .PcbDoc is binary and not read here: for Altium boards use the MCP
(pcb_layout_audit, review_design, run_drc) or export a neutral JSON.

Usage: audit_pcb.py BOARD [--profile jlcpcb] [--class X] [--layers 4]
           [--classes classes.json] [--reference-netlist REF] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analyze_placement  # noqa: E402
import analyze_routing  # noqa: E402
import compare_netlists  # noqa: E402
from hwlib import netlist, profiles  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("board")
    ap.add_argument("--profile")
    ap.add_argument("--class", dest="design_class")
    ap.add_argument("--layers", type=int, default=2)
    ap.add_argument("--classes")
    ap.add_argument("--reference-netlist")
    ap.add_argument("--edge-mm", type=float, default=1.0)
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    if a.board.lower().endswith((".pcbdoc", ".schdoc")):
        raise InputError("Altium binary documents are not parsed: use the MCP or a neutral JSON export")
    board = analyze_routing.load_board(a.board)
    classes = {}
    if a.classes:
        try:
            classes = json.load(open(a.classes, encoding="utf-8")).get("classes", {})
        except (OSError, json.JSONDecodeError) as exc:
            raise InputError(f"bad classes file: {exc}")
    limits = targets = None
    problems: list[str] = []
    if a.profile:
        limits, targets, problems = profiles.effective(
            profiles.load(a.profile), profiles.load(a.design_class) if a.design_class else None, a.layers)

    parts = {
        "placement": analyze_placement.analyze(board, None, a.edge_mm, None, None),
        "routing": analyze_routing.analyze(board, classes, limits, targets),
    }
    if a.reference_netlist:
        parts["netlist"] = compare_netlists.compare(
            compare_netlists.load(a.reference_netlist), netlist.from_board(board), ignore_unconnected=True)

    rep = Report("audit_pcb", {"board": a.board, "profile": a.profile, "class": a.design_class, "layers": a.layers})
    for name, sub in parts.items():
        rep.metrics[name] = sub.metrics
        for f in sub.findings:
            f.check = f"{name}.{f.check}"
            rep.findings.append(f)
        rep.limitations += [f"{name}: {l}" for l in sub.limitations]
    for p in problems:
        rep.add("profile_config", "error", p)
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
