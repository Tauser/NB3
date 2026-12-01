#!/usr/bin/env python3
"""Convert saved eda-agent (Altium MCP) replies into the neutral board JSON
that every analysis script reads. Read-only; never touches the PcbDoc.

Capture bundle (one JSON file, each value a saved tool reply):
  {"components": <pcb_get_components>, "pads": <pcb_get_pad_properties>,
   "copper": <pcb_get_copper kinds="track,arc,via", pages merged>,
   "outline": <pcb_get_board_outline>}
Output: neutral board JSON in mm (schema in hwlib/kicad.py + hwlib/altium_json.py).

Usage: altium_to_neutral.py BUNDLE.json -o board.json
"""
from __future__ import annotations

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.altium_json import convert  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("bundle")
    ap.add_argument("-o", "--out", required=True, help="neutral board JSON to write")
    ap.add_argument("--report", help="optional path for the conversion report")
    a = ap.parse_args()
    if not os.path.isfile(a.bundle):
        raise InputError(f"file not found: {a.bundle}")
    try:
        with open(a.bundle, encoding="utf-8") as fh:
            bundle = json.load(fh)
    except json.JSONDecodeError as exc:
        raise InputError(f"bundle is not JSON: {exc}")
    board = convert(bundle)
    with open(a.out, "w", encoding="utf-8") as fh:
        json.dump(board, fh, indent=1)
    rep = Report("altium_to_neutral", {"bundle": a.bundle, "out": a.out})
    pads = sum(len(c["pads"]) for c in board["components"])
    rep.metrics = {"components": len(board["components"]), "pads": pads, "tracks": len(board["tracks"]),
                   "arcs": len(board["arcs"]), "vias": len(board["vias"]), "outline": board["outline"] is not None}
    for c in board["components"]:
        if not c["pads"]:
            rep.add("component_without_pads", "warning", "no pads in the pads capture (capture incomplete?)", c["designator"])
    if not bundle.get("copper"):
        rep.limitations.append("no copper capture: routing checks will see an unrouted board")
    rep.limitations.append("pours/regions are not converted; plane checks stay with pcb_layout_audit")
    return emit(rep, a.report)


if __name__ == "__main__":
    run_main(main)
