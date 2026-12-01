#!/usr/bin/env python3
"""Pad-to-net snapshot with a hash, pin contracts and a before/after diff.
Read-only. Take one before any board mutation and one after; a diff that is
not in the ECO is a regression. Schematic vs PCB parity stays with
compare_netlists.py.

Contracts file (JSON): {"U1.11": "GND", "U2.4": {"nc": "LDO NC pin per datasheet"}}
  a string = the pin must be on that net; {"nc": reason} = the pin must stay
  unconnected (the reason is mandatory, so an NC is a decision, not an accident).

Usage: connectivity_snapshot.py BOARD.(json|kicad_pcb) [--contracts C.json]
          [--before SNAP.json] [--save SNAP.json] [-o out.json]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import geom  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402


def snapshot(board: dict) -> dict:
    pins = {}
    for c in board.get("components", []):
        for p in c.get("pads", []):
            key = f"{c['designator']}.{p['number']}"
            net = p.get("net", "") or ""
            # multi-pad pins (EP split, THT pins repeated) must agree
            pins[key] = net if key not in pins or pins[key] == net else f"{pins[key]}|{net}"
    canon = json.dumps(sorted(pins.items()), separators=(",", ":"))
    return {"pins": dict(sorted(pins.items())), "sha256": hashlib.sha256(canon.encode()).hexdigest()}


def load_json(path: str, what: str) -> dict:
    try:
        with open(path, encoding="utf-8") as fh:
            return json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read {what} {path}: {exc}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("board")
    ap.add_argument("--contracts")
    ap.add_argument("--before")
    ap.add_argument("--save")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    snap = snapshot(geom.load_board(a.board))
    pins = snap["pins"]
    rep = Report("connectivity_snapshot", {"board": a.board, "contracts": a.contracts, "before": a.before})
    for k, n in pins.items():
        if "|" in n:
            rep.add("pin_split_nets", "error", f"pads of one pin sit on different nets: {n}", k)
    if a.contracts:
        for k, want in load_json(a.contracts, "contracts").items():
            if k not in pins:
                rep.add("contract_pin_missing", "error", "contract names a pin the board does not have", k)
            elif isinstance(want, dict):
                if not want.get("nc"):
                    rep.add("contract_nc_without_reason", "error", "NC contract needs a reason", k)
                elif pins[k]:
                    rep.add("contract_nc_violated", "error", f"must stay unconnected ({want['nc']}), is on {pins[k]}", k)
            elif pins[k] != want:
                rep.add("contract_net_violated", "error", f"must be on {want}, is on {pins[k] or 'no net'}", k)
    if a.before:
        old = load_json(a.before, "snapshot")
        old_pins = old.get("pins", {})
        for k in sorted(set(old_pins) | set(pins)):
            if k not in pins:
                rep.add("pin_removed", "error", f"was on {old_pins[k] or 'no net'}", k)
            elif k not in old_pins:
                rep.add("pin_added", "warning", f"new pin on {pins[k] or 'no net'}", k)
            elif old_pins[k] != pins[k]:
                rep.add("pin_net_changed", "error", f"{old_pins[k] or 'no net'} -> {pins[k] or 'no net'}", k)
        same = old.get("sha256") == snap["sha256"]
        rep.metrics["unchanged"] = same
    if a.save:
        with open(a.save, "w", encoding="utf-8") as fh:
            json.dump(snap, fh, indent=1)
    rep.metrics.update({"sha256": snap["sha256"], "pins": len(pins),
                        "unconnected": sorted(k for k, n in pins.items() if not n)})
    rep.limitations = ["net names come from the board pads: a renamed net shows as pin_net_changed on every pin; "
                       "use compare_netlists.py to tell renames from moves"]
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
