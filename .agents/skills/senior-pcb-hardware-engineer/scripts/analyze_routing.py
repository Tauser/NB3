#!/usr/bin/env python3
"""Analyze routed copper from a .kicad_pcb or a neutral board JSON. Read-only.

Checks per net: segment angles (non-45-multiple), acute corners, short
redundant segments, width transitions, dangling ends (possible stubs), vias
with no track, vias and layer changes, routed length by net and by net class.
With --profile/--class it also checks track widths, via drill/pad and annular
ring against the fab limits (error) and internal design targets (warning).

Net classes file (JSON): {"classes": {"POWER": {"patterns": ["^VBUS", "^\\\\+5V"],
  "min_width_mm": 0.5, "max_vias": 6}, ...}}

Usage: analyze_routing.py BOARD.(kicad_pcb|json) [--classes C.json]
         [--profile jlcpcb] [--class four-layer-embedded] [--layers 4] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import math
import os
import re
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import kicad, profiles  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

EPS = 1e-3
GND = re.compile(r"^(A|D|P|S)?GND\w*$", re.I)


def load_board(path: str) -> dict:
    if path.lower().endswith(".kicad_pcb"):
        return kicad.read_board(path)
    try:
        return json.load(open(path, encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read board JSON {path}: {exc}")


def _key(x: float, y: float) -> tuple[int, int]:
    return (round(x / EPS), round(y / EPS))


def _arc_length(a: dict) -> float:
    (x1, y1), (xm, ym), (x2, y2) = a["start"], a["mid"], a["end"]
    d = 2 * (x1 * (ym - y2) + xm * (y2 - y1) + x2 * (y1 - ym))
    if abs(d) < 1e-12:
        return math.dist(a["start"], a["end"])
    ux = ((x1**2 + y1**2) * (ym - y2) + (xm**2 + ym**2) * (y2 - y1) + (x2**2 + y2**2) * (y1 - ym)) / d
    uy = ((x1**2 + y1**2) * (x2 - xm) + (xm**2 + ym**2) * (x1 - x2) + (x2**2 + y2**2) * (xm - x1)) / d
    r = math.dist((ux, uy), (x1, y1))
    chord = math.dist(a["start"], a["end"])
    theta = 2 * math.asin(min(1.0, chord / (2 * r)))
    # mid point on the far side of the chord means the long arc
    side_mid = (x2 - x1) * (ym - y1) - (y2 - y1) * (xm - x1)
    side_ctr = (x2 - x1) * (uy - y1) - (y2 - y1) * (ux - x1)
    if side_mid * side_ctr > 0:
        theta = 2 * math.pi - theta
    return r * theta


def classify_nets(nets: set[str], classes: dict) -> dict[str, str]:
    out = {}
    for net in nets:
        for cname, spec in classes.items():
            if net in spec.get("nets", []) or any(re.search(p, net) for p in spec.get("patterns", [])):
                out[net] = cname
                break
        else:
            out[net] = "default"
    return out


def analyze(board: dict, classes: dict, limits: dict | None, targets: dict | None) -> Report:
    rep = Report("analyze_routing", {"source": board.get("source", "")})
    tracks, arcs, vias = board.get("tracks", []), board.get("arcs", []), board.get("vias", [])
    if not tracks and not arcs:
        rep.limitations.append("board has no routed tracks")
    nets = {t["net"] for t in tracks} | {a["net"] for a in arcs} | {v["net"] for v in vias}
    nets.discard("")
    cls_of = classify_nets(nets, classes)

    length = defaultdict(float)
    widths = defaultdict(set)
    vias_per_net = defaultdict(int)
    ends: dict[tuple, list] = defaultdict(list)  # (net, layer, key) -> [(dx, dy)]
    angle_counts = {"orthogonal": 0, "diagonal_45": 0, "any_angle": 0}
    short_min = 0.05

    for t in tracks:
        dx, dy = t["x2"] - t["x1"], t["y2"] - t["y1"]
        L = math.hypot(dx, dy)
        length[t["net"]] += L
        widths[t["net"]].add(round(t["width"], 4))
        loc = f"{t['net']} {t['layer']} ({t['x1']:.3f},{t['y1']:.3f})"
        if L < max(short_min, t["width"] * 0.5):
            rep.add("short_segment", "info", f"segment {L:.3f} mm shorter than half its width (redundant?)", loc)
        if L > EPS:
            ang = math.degrees(math.atan2(dy, dx)) % 180
            if min(ang % 90, 90 - ang % 90) < 0.5:
                angle_counts["orthogonal"] += 1
            elif abs(ang % 90 - 45) < 0.5:
                angle_counts["diagonal_45"] += 1
            else:
                angle_counts["any_angle"] += 1
                rep.add("any_angle_segment", "info", f"segment at {ang:.1f} deg (not a 45-degree multiple)", loc)
            ends[(t["net"], t["layer"], _key(t["x1"], t["y1"]))].append((dx / L, dy / L))
            ends[(t["net"], t["layer"], _key(t["x2"], t["y2"]))].append((-dx / L, -dy / L))
        if limits is not None and t["width"] > 0:
            _check_min(rep, "track_width", t["width"], limits.get("min_track_mm"), targets.get("min_track_mm"), loc)
        spec = classes.get(cls_of.get(t["net"], "default"), {})
        if spec.get("min_width_mm") and t["width"] + EPS < spec["min_width_mm"]:
            rep.add("class_width", "error", f"width {t['width']} < class {cls_of[t['net']]} minimum {spec['min_width_mm']}", loc)

    for a in arcs:
        length[a["net"]] += _arc_length(a)
        widths[a["net"]].add(round(a["width"], 4))
        for pt, other in ((a["start"], a["mid"]), (a["end"], a["mid"])):
            d = math.dist(pt, other) or 1
            ends[(a["net"], a["layer"], _key(*pt))].append(((other[0] - pt[0]) / d, (other[1] - pt[1]) / d))

    via_keys = defaultdict(set)
    for v in vias:
        vias_per_net[v["net"]] += 1
        via_keys[v["net"]].add(_key(v["x"], v["y"]))
        loc = f"via {v['net']} ({v['x']:.3f},{v['y']:.3f})"
        touching = [k for k in ends if k[0] == v["net"] and k[2] == _key(v["x"], v["y"])]
        if not touching and not GND.match(v["net"] or ""):
            rep.add("via_without_track", "warning", "via touches no track end (antenna or plane-only connection: confirm)", loc)
        if limits is not None:
            _check_min(rep, "via_drill", v["drill"], limits.get("min_via_drill_mm"), targets.get("min_via_drill_mm"), loc)
            _check_min(rep, "via_pad", v["diameter"], limits.get("min_via_pad_mm"), targets.get("min_via_pad_mm"), loc)
            ring = (v["diameter"] - v["drill"]) / 2
            _check_min(rep, "via_annular_ring", ring, limits.get("min_annular_ring_mm"), targets.get("min_annular_ring_mm"), loc)

    pad_keys = defaultdict(set)
    for c in board.get("components", []):
        for p in c.get("pads", []):
            if p.get("net"):
                pad_keys[p["net"]].add(_key(p["x"], p["y"]))

    acute = 0
    for (net, layer, k), dirs in ends.items():
        loc = f"{net} {layer} ({k[0]*EPS:.3f},{k[1]*EPS:.3f})"
        if len(dirs) == 1 and k not in via_keys[net] and k not in pad_keys[net] and pad_keys:
            rep.add("dangling_end", "warning", "track end not on a pad, via or other track (stub?)", loc)
        for i in range(len(dirs)):
            for j in range(i + 1, len(dirs)):
                cosang = dirs[i][0] * dirs[j][0] + dirs[i][1] * dirs[j][1]
                ang = math.degrees(math.acos(max(-1.0, min(1.0, cosang))))
                if ang < 90 - 0.5:
                    acute += 1
                    rep.add("acute_angle", "warning", f"corner of {ang:.1f} deg between segments", loc)

    for net, ws in widths.items():
        if len(ws) > 1:
            rep.add("width_transition", "info", f"{len(ws)} widths on one net: {sorted(ws)} (justify neck-downs)", net)
    for net, n in vias_per_net.items():
        spec = classes.get(cls_of.get(net, "default"), {})
        if spec.get("max_vias") is not None and n > spec["max_vias"]:
            rep.add("class_vias", "warning", f"{n} vias > class {cls_of[net]} limit {spec['max_vias']}", net)

    by_class = defaultdict(float)
    for net, L in length.items():
        by_class[cls_of.get(net, "default")] += L
    rep.metrics = {
        "nets_with_copper": len(nets),
        "tracks": len(tracks), "arcs": len(arcs), "vias": len(vias),
        "total_length_mm": round(sum(length.values()), 3),
        "length_by_class_mm": {k: round(v, 3) for k, v in sorted(by_class.items())},
        "length_by_net_mm": {k: round(v, 3) for k, v in sorted(length.items(), key=lambda kv: -kv[1])[:50]},
        "vias_by_net": dict(sorted(vias_per_net.items(), key=lambda kv: -kv[1])[:50]),
        "segment_angles": angle_counts,
        "acute_corners": acute,
    }
    rep.limitations = [
        "copper pours/zones are not analysed (plane continuity, necks and islands need the CAD)",
        "clearance between different nets is not checked: use the CAD DRC",
        "layer changes are approximated by via count per net",
        "dangling-end detection matches pad centres only; ends inside a pad but off-centre are reported",
    ]
    return rep


def _check_min(rep: Report, check: str, value: float, limit, target, loc: str) -> None:
    if limit is not None and value + EPS < limit:
        rep.add(check, "error", f"{value:.3f} mm below fab limit {limit}", loc)
    elif target is not None and value + EPS < target:
        rep.add(check, "warning", f"{value:.3f} mm below internal target {target} (needs registered exception)", loc)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("board")
    ap.add_argument("--classes")
    ap.add_argument("--profile")
    ap.add_argument("--class", dest="design_class")
    ap.add_argument("--layers", type=int, default=2)
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    classes = {}
    if a.classes:
        try:
            classes = json.load(open(a.classes, encoding="utf-8")).get("classes", {})
        except (OSError, json.JSONDecodeError) as exc:
            raise InputError(f"bad classes file: {exc}")
    limits = targets = None
    problems = []
    if a.profile:
        limits, targets, problems = profiles.effective(
            profiles.load(a.profile), profiles.load(a.design_class) if a.design_class else None, a.layers)
    rep = analyze(load_board(a.board), classes, limits, targets)
    rep.inputs.update({"profile": a.profile, "class": a.design_class, "layers": a.layers})
    for p in problems:
        rep.add("profile_config", "error", p)
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
