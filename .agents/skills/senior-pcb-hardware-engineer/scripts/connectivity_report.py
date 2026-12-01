#!/usr/bin/env python3
"""Six separate connectivity verdicts. Read-only. A matching netlist hash is
not proof of copper continuity, so each question is answered by its own check:

  logical    pin -> net association (against --before snapshot or --contracts)
  physical   every net is one piece of copper (geometry of the capture)
  sch_pcb    schematic pins and nets match the board   (--sch-nets)
  unrouted   Altium's own ratsnest                     (--unrouted)
  shorts     one piece of copper carrying two nets (geometry), plus DRC (--drc)
  polygons   every poured piece connects to its net; no polygon left unpoured

Each is "passed", "failed" or "not_verified" (an input was not given). BOARD
must be a capture_board.py output: it carries pours and free pads.

Inputs: --sch-nets   reply of proj_get_nets with no filter
        --unrouted   reply of pcb_get_unrouted_nets
        --drc        reply of pcb_run_drc / pcb_get_clearance_violations

Usage: connectivity_report.py board.json [--before SNAP] [--contracts C]
          [--sch-nets R] [--unrouted R] [--drc R] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import connectivity_snapshot  # noqa: E402
from hwlib import copper, geom  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

CHECKS = ("logical", "physical", "sch_pcb", "unrouted", "shorts", "polygons")


def load(path: str, what: str) -> dict:
    try:
        with open(path, encoding="utf-8-sig") as fh:
            data = json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read {what} {path}: {exc}")
    data = data.get("result", data) if isinstance(data, dict) else data
    if not isinstance(data, dict) or "error" in data:
        raise InputError(f"{what}: the saved reply is an error or not an object")
    return data


def check_logical(rep: Report, board: dict, before: dict | None, contracts: dict | None) -> str:
    pins = connectivity_snapshot.snapshot(board)["pins"]
    bad = [k for k, n in pins.items() if "|" in n]
    for k in bad:
        rep.add("logical", "error", f"pads of one pin sit on different nets: {pins[k]}", k)
    if before is None and contracts is None:
        return "failed" if bad else "not_verified"
    if before is not None:
        old = before.get("pins", {})
        for k in sorted(set(old) | set(pins)):
            if old.get(k) != pins.get(k):
                bad.append(k)
                rep.add("logical", "error", f"net was {old.get(k)!r}, is {pins.get(k)!r}", k)
    for k, want in (contracts or {}).items():
        ok = k in pins and (not pins[k] if isinstance(want, dict) else pins[k] == want)
        if not ok:
            bad.append(k)
            rep.add("logical", "error", f"contract {want!r} not met (is {pins.get(k)!r})", k)
    return "failed" if bad else "passed"


def check_copper(rep: Report, board: dict) -> dict[str, str]:
    objs = copper.items(board)
    pairs = copper.contacts(objs)
    ids = copper.islands(len(objs), pairs)
    islands: dict[int, list[copper.Item]] = defaultdict(list)
    for i, o in enumerate(objs):
        islands[ids[i]].append(o)

    shorts = 0
    for group in islands.values():
        nets = sorted({o.net for o in group if o.net})
        if len(nets) > 1:
            shorts += 1
            where = [o.name for o in group if o.net == nets[-1]][:5]
            rep.add("shorts", "error", f"one piece of copper carries {', '.join(nets)}", nets[0],
                    nets=nets, sample=where)

    opens = 0
    nets: dict[str, set[int]] = defaultdict(set)
    for i, o in enumerate(objs):
        if o.net and o.kind == "pad":
            nets[o.net].add(ids[i])
    for net, groups in sorted(nets.items()):
        if len(groups) > 1:
            opens += 1
            parts = [sorted(o.name for o in islands[g] if o.kind == "pad")[:6] for g in groups]
            rep.add("physical", "error", f"pads sit on {len(groups)} separate pieces of copper", net, pads=parts)
    for group in islands.values():
        if any(o.kind in ("track", "via") for o in group) and not any(o.kind == "pad" for o in group) \
                and any(o.net for o in group):
            rep.add("physical", "warning", f"copper that reaches no pad: {group[0].name}",
                    next(o.net for o in group if o.net))

    status = {"physical": "failed" if opens else "passed", "shorts": "failed" if shorts else "passed"}
    polygons = board.get("polygons")
    if polygons is None:
        status["polygons"] = "not_verified"
        status["physical"] = status["physical"] if not opens else "not_verified"
        rep.add("polygons", "warning", "the board has no polygon capture: use capture_board.py", "")
        return status
    bad = 0
    for poly in polygons:
        if not poly.get("pieces"):
            bad += 1
            rep.add("polygons", "error", "no poured copper (shelved or not repoured)", poly["name"])
    for i, o in enumerate(objs):
        if o.kind == "pour" and not any(m.kind != "pour" and m.net == o.net for m in islands[ids[i]]):
            bad += 1
            rep.add("polygons", "error", "poured piece connects to nothing on its net (dead copper)", o.name)
    status["polygons"] = "failed" if bad else "passed"
    return status


def check_sch(rep: Report, board: dict, reply: dict) -> str:
    if reply.get("limit_hit") or reply.get("pins") is None:
        raise InputError("schematic nets reply is truncated or not a proj_get_nets reply")
    if reply.get("count") not in (None, len(reply["pins"])):
        raise InputError("schematic nets reply: count does not match the pins carried")
    sch = {f"{p['component']}.{p['pin']}": ("" if p["net"] == "?" else p["net"]) for p in reply["pins"]}
    pcb = connectivity_snapshot.snapshot(board)["pins"]
    if not sch:
        return "not_verified"
    per_net: dict[str, int] = defaultdict(int)
    for net in sch.values():
        per_net[net] += 1
    bad = 0
    for key in sorted(set(sch) | set(pcb)):
        s, p = sch.get(key), pcb.get(key)
        if s == p or (not s and not p):
            continue
        # A one-pin auto net of the schematic is an unconnected pin by another name.
        if s and not p and key in pcb and per_net[s] == 1 and s.startswith("Net"):
            rep.add("sch_pcb", "info", f"single-pin net {s} is not on the board", key)
            continue
        bad += 1
        what = ("pin is not on the board" if p is None else "pad is not in the schematic" if s is None
                else f"schematic {s or 'unconnected'}, board {p or 'no net'}")
        rep.add("sch_pcb", "error", what, key)
    return "failed" if bad else "passed"


def check_unrouted(rep: Report, reply: dict) -> str:
    if "unrouted_nets" not in reply:
        raise InputError("not a pcb_get_unrouted_nets reply")
    for n in reply["unrouted_nets"]:
        rep.add("unrouted", "error", "Altium reports an unrouted connection",
                n if isinstance(n, str) else json.dumps(n))
    return "failed" if reply["unrouted_nets"] or reply.get("total_unrouted") else "passed"


def drc_shorts(rep: Report, reply: dict) -> int:
    found = reply.get("violations")
    if found is None:
        raise InputError("DRC reply has no violations list")
    shorts = [v for v in found if "short" in json.dumps(v).lower()]
    for v in shorts:
        rep.add("shorts", "error", "DRC short-circuit violation", str(v.get("name", "")), violation=v)
    return len(shorts)


def analyze(board: dict, before=None, contracts=None, sch=None, unrouted=None, drc=None) -> Report:
    rep = Report("connectivity_report", {"source": board.get("source", "")})
    status = dict.fromkeys(CHECKS, "not_verified")
    status["logical"] = check_logical(rep, board, before, contracts)
    status.update(check_copper(rep, board))
    if sch is not None:
        status["sch_pcb"] = check_sch(rep, board, sch)
    if unrouted is not None:
        status["unrouted"] = check_unrouted(rep, unrouted)
    if drc is not None and drc_shorts(rep, drc):
        status["shorts"] = "failed"
    rep.metrics = {"checks": status, "shorts_by_drc": drc is not None}
    rep.limitations = [
        "pads are rounded rectangles (octagonal and custom shapes count as rectangles); pour contact is sampled every 0.05 mm",
        "net ties and intentional multi-net copper show up as shorts and need a documented exception",
        "geometry says the copper touches, not that the joint carries the current (see check_layout_rules.py)",
    ]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("board")
    for flag in ("--before", "--contracts", "--sch-nets", "--unrouted", "--drc", "-o"):
        ap.add_argument(flag, dest="out" if flag == "-o" else None)
    a = ap.parse_args()
    opt = lambda path, what: load(path, what) if path else None  # noqa: E731
    rep = analyze(geom.load_board(a.board), opt(a.before, "snapshot"), opt(a.contracts, "contracts"),
                  opt(a.sch_nets, "schematic nets"), opt(a.unrouted, "unrouted"), opt(a.drc, "drc"))
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
