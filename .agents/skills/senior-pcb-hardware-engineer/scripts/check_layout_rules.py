#!/usr/bin/env python3
"""Deterministic layout rules that pcb_layout_audit (eda-agent) does not cover.
Read-only; input is a neutral board (altium_to_neutral.py or .kicad_pcb).

Checks (each finding carries the rule id and a confidence label):
  PW-001  every track piece and via barrel at the current it really carries (resistive network
          of the net's copper between declared source pads and load pads)
  PW-002  narrowings, rated like any other piece: no credit for short length
  PW-003  copper voltage drop per load and dissipation (limit: max_drop_mv)
  PW-004  connector pin current vs rating_a_per_pin
  PW-005  what could not be verified (no source/loads, unreachable load, ideal pours)
  BR-*    block near/apart rules between parts or pins (edge-to-edge, pad copper)
  DC-001  decoupling cap far from its IC pin (warn/crit)   DC-002 IC power pin without cap
  DC-003  cap ground pad far from a ground via
  NS-001  noisy net copper closer than min gap to sensitive net copper
  DT-001  routed length / minimum spanning tree of the net's pads above max ratio
  TP-001  exposed/thermal pad with too few vias        VP-001 via inside a non-thermal SMD pad
  VG-001  via edge closer than min gap to a pad of another net
  KO-001  via or track inside a declared keep-out (connector shell, antenna, mounting)

Rules file (JSON, all lengths in mm, every key optional):
  {"copper_oz": 1, "copper_inner_oz": 0.5, "delta_t_c": 10, "ambient_c": 25,
   "board_thickness_mm": 1.6, "plating_um": 20,      # plating: assumption until the fab confirms
   "power_nets": ["VIN", "V3V3"],            # default: name pattern
   "power_paths": [{"net": "VIN", "source": ["J1.1"], "loads": {"U1.5": 1.2, "U1.6": 0.1},
                    "max_drop_mv": 50, "connectors": {"J1": {"rating_a_per_pin": 3.0, "note": "datasheet p.2"}}}],
   "blocks": [{"id": "BR-01", "kind": "near", "a": "C4", "b": "U2.1", "max_mm": 2},
              {"id": "BR-02", "kind": "apart", "a": "L1", "b": "U2", "min_mm": 5}],
   "decoupling": {"warn_mm": 5, "crit_mm": 8, "orphan_mm": 10, "via_mm": 3},
   "net_roles": {"noisy": ["SW1", "SW2"], "sensitive": ["FB"], "min_gap_mm": 0.5},
   "detour": {"max_ratio": 3.0, "min_straight_mm": 2.0, "exclude": ["GND"]},
   "thermal_pads": {"min_area_mm2": 4.0, "mm2_per_via": 2.0, "pads": ["U1.11"]},
   "via_pad_gap_mm": 0.2,
   "keepouts": [{"id": "J1-shell", "rect": [x1, y1, x2, y2], "forbid": ["via", "track"],
                 "layers": ["TopLayer"], "except_nets": ["GND"]}]}

Usage: check_layout_rules.py BOARD.(json|kicad_pcb) [--rules R.json] [-o out.json]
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
from hwlib import calc, copper, geom, pdn  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

GND = re.compile(r"^(A|D|P|S)?GND\w*$", re.I)
POWER = re.compile(r"^(\+|V(CC|DD|IN|BAT|BUS|SYS|\d)|\d+V\d*)", re.I)
DET, HEU = "deterministic", "heuristic"


def prefix(ref: str) -> str:
    m = re.match(r"[A-Za-z]+", ref)
    return m.group(0).upper() if m else "?"


class Board:
    def __init__(self, b: dict):
        self.raw = b
        self.comps = {c["designator"]: c for c in b.get("components", [])}
        self.pads = {}            # "REF.N" -> pad dict (+ "ref")
        self.net_pads = defaultdict(list)
        for ref, c in self.comps.items():
            for p in c.get("pads", []):
                key = f"{ref}.{p['number']}"
                q = dict(p, ref=ref, key=key)
                q.setdefault("layer", "TopLayer" if c.get("side", "top") == "top" else "BottomLayer")
                self.pads[key] = q
                if p.get("net"):
                    self.net_pads[p["net"]].append(q)
        self.tracks = b.get("tracks", [])
        self.vias = b.get("vias", [])
        self.net_tracks = defaultdict(list)
        for t in self.tracks:
            self.net_tracks[t.get("net", "")].append(t)

    def target(self, name: str) -> list[dict]:
        """A part ("U2") -> its pads; a pin ("U2.1") -> that pad."""
        if name in self.pads:
            return [self.pads[name]]
        if name in self.comps:
            return [p for p in self.pads.values() if p["ref"] == name]
        raise InputError(f"rules reference unknown part or pin {name!r}")


def gap(pads_a: list[dict], pads_b: list[dict]) -> float:
    return min(geom.rect_dist(geom.pad_rect(a), geom.pad_rect(b)) for a in pads_a for b in pads_b)


def seg(t: dict):
    return (t["x1"], t["y1"], t["x2"], t["y2"])


def power_params(R: dict) -> pdn.Params:
    oz = R.get("copper_oz", 1.0)
    return pdn.Params(outer_oz=oz, inner_oz=R.get("copper_inner_oz", oz), delta_t_c=R.get("delta_t_c", 10.0),
                      ambient_c=R.get("ambient_c", 25.0), board_mm=R.get("board_thickness_mm", 1.6),
                      plating_um=R.get("plating_um", 20.0), layer_z_mm=R.get("layer_z_mm", {}),
                      resistance_temp_c=R.get("resistance_temp_c"))


def severity(util: float) -> str | None:
    return "error" if util > 1.0 else "warning" if util > 0.8 else None


def pad_nodes_of(B: Board, nodes: dict, name: str, net: str) -> list[int]:
    if name not in B.pads:
        raise InputError(f"power path {net}: {name!r} is not a pad of the board")
    if B.pads[name].get("net") != net:
        raise InputError(f"power path {net}: {name} is on net {B.pads[name].get('net')!r}")
    if name not in nodes:
        raise InputError(f"power path {net}: {name} has no copper in the capture")
    return nodes[name]


def check_power(rep: Report, B: Board, R: dict) -> None:
    """PW-001 element rating at the current it really carries, PW-002 narrowings,
    PW-003 drop and dissipation, PW-004 connector pins, PW-005 what was not verified."""
    prm = power_params(R)
    for pp in R.get("power_paths", []):
        net = pp["net"]
        prm_p = pdn.Params(**{**prm.__dict__, "delta_t_c": pp.get("delta_t_c", prm.delta_t_c)})
        if not pp.get("source") or not pp.get("loads"):
            tr = B.net_tracks.get(net, [])
            note = ""
            if tr and pp.get("current_a"):
                oz = prm_p.outer_oz
                bound = calc.ipc2221_current_a(min(t["width"] for t in tr), oz, prm_p.delta_t_c)
                note = (f" Upper bound only: if all {pp['current_a']} A crossed the narrowest track "
                        f"({min(t['width'] for t in tr):.3f} mm, rated {bound:.2f} A).")
            rep.add("PW-005", "warning", f"{net}: not verified, declare 'source' pads and 'loads' (pad: amps) so the "
                    "current can be followed through the copper." + note, net, rule="PW-005", confidence=DET)
            continue
        g, nodes = pdn.build(B.raw, net, prm_p)
        src_names = list(pp["source"])
        loads = {k: float(v) for k, v in pp["loads"].items()}
        if "current_a" in pp and abs(sum(loads.values()) - float(pp["current_a"])) > 1e-6:
            rep.add("PW-005", "warning", f"{net}: loads add up to {sum(loads.values()):.3f} A, current_a says "
                    f"{pp['current_a']}", net, rule="PW-005", confidence=DET)
        src_ids = [i for n in src_names for i in pad_nodes_of(B, nodes, n, net)]
        load_ids = {}
        for name, amps in loads.items():
            ids = pad_nodes_of(B, nodes, name, net)
            load_ids[name] = (ids, amps)
        drop, root, reach = pdn.solve(g, src_ids, {ids[0]: a for ids, a in load_ids.values()})
        unreachable = [n for n, (ids, _) in load_ids.items() if root[ids[0]] not in reach]
        for n in unreachable:
            rep.add("PW-005", "error", f"{net}: load {n} has no copper path to the source: current cannot flow",
                    n, rule="PW-005", confidence=DET)
        # --- elements
        rows = []
        for e in g.edges:
            cur = pdn.edge_current(e, drop, root)
            if cur is None or cur < 1e-9:
                continue
            rows.append((cur / e.cap_a, cur, e))
        rows.sort(key=lambda r: -r[0])
        # current at every node, to see which edges are narrowings along the path
        widest_at: dict[int, float] = {}
        for _, cur, e in rows:
            if e.kind == "track":
                for n in (root[e.a], root[e.b]):
                    widest_at[n] = max(widest_at.get(n, 0.0), e.width_mm)
        flagged = 0
        for util, cur, e in rows:
            internal = e.layer not in pdn.OUTER and e.kind == "track" or e.kind == "barrel"
            data = dict(rule="PW-001", confidence=DET, current_a=round(cur, 4), rating_a=round(e.cap_a, 3),
                        utilization=round(util, 3), width_mm=round(e.width_mm, 4), length_mm=round(e.length_mm, 3),
                        layer=e.layer, delta_t_est_c=round(pdn.delta_t_at(cur, e.area_mm2, internal), 1),
                        resistance_mohm=round(e.r * 1e3, 3))
            sev = severity(util)
            if sev:
                flagged += 1
                rep.add("PW-001", sev, f"{net}: {e.desc} carries {cur:.3f} A of {e.cap_a:.3f} A rating "
                        f"({util * 100:.0f} %, about +{data['delta_t_est_c']} C)", e.desc, **data)
            neck = e.kind == "track" and e.width_mm < 0.8 * max(widest_at.get(root[e.a], 0.0), widest_at.get(root[e.b], 0.0))
            if neck:
                nsev = sev or "info"
                rep.add("PW-002", nsev, f"{net}: narrowing to {e.width_mm:.3f} mm over {e.length_mm:.2f} mm at "
                        f"{cur:.3f} A, {util * 100:.0f} % of its rating; no credit is given for the short length",
                        e.desc, **{**data, "rule": "PW-002"})
        top = rows[0] if rows else None
        if top:
            rep.add("PW-001", "info", f"{net}: {len(rows)} elements carry current; most loaded is {top[2].desc} at "
                    f"{top[0] * 100:.0f} % ({top[1]:.3f} A)", net, rule="PW-001", confidence=DET,
                    worst=top[2].desc, utilization=round(top[0], 3), flagged=flagged,
                    vias=[dict(via=r[2].desc, current_a=round(r[1], 3), utilization=round(r[0], 3))
                          for r in rows if r[2].kind == "barrel"][:12])
        # --- drop and dissipation
        power = sum(cur * cur * e.r for _, cur, e in rows)
        worst_name, worst_mv = None, 0.0
        for name, (ids, amps) in load_ids.items():
            if root[ids[0]] in drop:
                mv = drop[root[ids[0]]] * 1e3
                if mv > worst_mv:
                    worst_name, worst_mv = name, mv
        limit = pp.get("max_drop_mv")
        if worst_name:
            bad = limit is not None and worst_mv > limit
            rep.add("PW-003", "error" if bad else "info",
                    f"{net}: worst copper drop {worst_mv:.1f} mV at {worst_name}"
                    f"{'' if limit is None else f' (limit {limit} mV)'}, {power * 1e3:.1f} mW dissipated in the copper "
                    "(pours counted as ideal)", worst_name, rule="PW-003", confidence=HEU,
                    drop_mv=round(worst_mv, 2), power_mw=round(power * 1e3, 2),
                    per_load_mv={n: round(drop[root[i[0]]] * 1e3, 2) for n, (i, _) in load_ids.items()
                                 if root[i[0]] in drop})
        # --- connector pins
        for ref, spec in (pp.get("connectors") or {}).items():
            rating = float(spec["rating_a_per_pin"])
            for name in [n for n in src_names + list(loads) if n.split(".")[0] == ref]:
                cur = loads.get(name)
                if cur is None:
                    ids = set(pad_nodes_of(B, nodes, name, net))
                    roots = {root[i] for i in ids}
                    cur = 0.0
                    for e in g.edges:
                        ra, rb = root[e.a], root[e.b]
                        if (ra in roots) != (rb in roots):
                            c = pdn.edge_current(e, drop, root)
                            cur += c or 0.0
                sev = severity(cur / rating)
                rep.add("PW-004", sev or "info", f"{net}: {name} carries {cur:.3f} A of {rating} A per pin "
                        f"({spec.get('note', 'connector rating')})", name, rule="PW-004", confidence=DET,
                        current_a=round(cur, 4), rating_a=rating)
        pours = [o.name for o in copper.items(B.raw) if o.kind == "pour" and o.net == net]
        if pours:
            rep.add("PW-005", "info", f"{net}: {len(pours)} poured piece(s) are treated as ideal, so drop and heat "
                    "inside the pour are not counted", net, rule="PW-005", confidence=DET)


def check_blocks(rep: Report, B: Board, R: dict) -> None:
    for i, r in enumerate(R.get("blocks", [])):
        rid = r.get("id", f"BR-{i + 1:02d}")
        d = gap(B.target(r["a"]), B.target(r["b"]))
        sev = r.get("severity", "error")
        if r["kind"] == "near" and d > r["max_mm"]:
            rep.add(rid, sev, f"{r['a']} to {r['b']}: {d:.2f} mm > {r['max_mm']} mm. {r.get('why', '')}".strip(),
                    f"{r['a']}/{r['b']}", rule=rid, distance_mm=round(d, 3), confidence=DET)
        elif r["kind"] == "apart" and d < r["min_mm"]:
            rep.add(rid, sev, f"{r['a']} to {r['b']}: {d:.2f} mm < {r['min_mm']} mm. {r.get('why', '')}".strip(),
                    f"{r['a']}/{r['b']}", rule=rid, distance_mm=round(d, 3), confidence=DET)
        elif r["kind"] not in ("near", "apart"):
            raise InputError(f"block rule {rid}: kind must be near or apart")


def is_power(net: str, R: dict) -> bool:
    if "power_nets" in R:
        return net in R["power_nets"]
    return bool(POWER.match(net)) and not GND.match(net)


def check_decoupling(rep: Report, B: Board, R: dict) -> None:
    cfg = {"warn_mm": 5.0, "crit_mm": 8.0, "orphan_mm": 10.0, "via_mm": 3.0, **R.get("decoupling", {})}
    gnd_vias = [v for v in B.vias if GND.match(v.get("net", ""))]
    caps = [c for c in B.comps if prefix(c) == "C" and len(B.target(c)) == 2]
    ic_pins = [p for p in B.pads.values() if prefix(p["ref"]) == "U" and p.get("net") and is_power(p["net"], R)]
    served = set()
    for cap in caps:
        pa, pb = B.target(cap)
        if not (GND.match(pa.get("net", "")) or GND.match(pb.get("net", ""))):
            continue
        rail, gpad = (pb, pa) if GND.match(pa.get("net", "")) else (pa, pb)
        pins = [p for p in ic_pins if p["net"] == rail.get("net")]
        if pins:
            near = min(pins, key=lambda p: gap([rail], [p]))
            d = gap([rail], [near])
            served |= {(p["ref"], p["net"]) for p in pins if gap([rail], [p]) <= cfg["orphan_mm"]}
            sev = "error" if d > cfg["crit_mm"] else "warning" if d > cfg["warn_mm"] else None
            if sev:
                rep.add("DC-001", sev, f"{cap} is {d:.2f} mm from {near['key']} ({rail['net']})", cap,
                        rule="DC-001", distance_mm=round(d, 3), ic_pin=near["key"], confidence=HEU)
        if B.vias:
            dv = min((math.dist((gpad["x"], gpad["y"]), (v["x"], v["y"])) for v in gnd_vias), default=None)
            if dv is None or dv > cfg["via_mm"]:
                rep.add("DC-003", "warning", f"{cap}: ground pad {gpad['key']} has no ground via within {cfg['via_mm']} mm",
                        cap, rule="DC-003", nearest_via_mm=None if dv is None else round(dv, 3), confidence=HEU)
    for ref, net in sorted({(p["ref"], p["net"]) for p in ic_pins} - served):
        keys = sorted(p["key"] for p in ic_pins if p["ref"] == ref and p["net"] == net)
        rep.add("DC-002", "warning", f"{ref} {net} ({', '.join(keys)}): no decoupling cap within {cfg['orphan_mm']} mm",
                ref, rule="DC-002", pins=keys, confidence=HEU)


def check_roles(rep: Report, B: Board, R: dict) -> None:
    roles = R.get("net_roles")
    if not roles:
        return
    mg = roles.get("min_gap_mm", 0.5)
    for n in roles.get("noisy", []):
        for s in roles.get("sensitive", []):
            best = None
            for a in B.net_tracks.get(n, []):
                for b in B.net_tracks.get(s, []):
                    if not geom.same_layer_family(a["layer"], b["layer"]):
                        continue
                    d = geom.seg_seg_dist(seg(a), seg(b)) - (a["width"] + b["width"]) / 2
                    best = d if best is None else min(best, d)
            if best is not None and best < mg:
                rep.add("NS-001", "warning", f"{n} (noisy) copper {max(best, 0):.2f} mm from {s} (sensitive) < {mg} mm",
                        f"{n}/{s}", rule="NS-001", gap_mm=round(best, 3), confidence=DET)


def check_detour(rep: Report, B: Board, R: dict) -> None:
    cfg = {"max_ratio": 3.0, "min_straight_mm": 2.0, "exclude": [], **R.get("detour", {})}
    for net, tr in B.net_tracks.items():
        if not net or GND.match(net) or net in cfg["exclude"] or len(B.net_pads.get(net, [])) < 2:
            continue
        routed = sum(math.dist((t["x1"], t["y1"]), (t["x2"], t["y2"])) for t in tr)
        straight = geom.mst_length([(p["x"], p["y"]) for p in B.net_pads[net]])
        if straight >= cfg["min_straight_mm"] and routed / straight > cfg["max_ratio"]:
            rep.add("DT-001", "warning", f"{net}: routed {routed:.1f} mm vs {straight:.1f} mm minimum ({routed / straight:.1f}x)",
                    net, rule="DT-001", routed_mm=round(routed, 2), straight_mm=round(straight, 2), confidence=DET)


def thermal_pads(B: Board, R: dict) -> dict[str, dict]:
    cfg = {"min_area_mm2": 4.0, "pads": [], **R.get("thermal_pads", {})}
    out = {k: B.pads[k] for k in cfg["pads"] if k in B.pads}
    for ref in B.comps:
        pads = [p for p in B.pads.values() if p["ref"] == ref and p.get("smd", True)]
        if len(pads) >= 5:
            big = max(pads, key=lambda p: geom.rect_area(geom.pad_rect(p)))
            if geom.rect_area(geom.pad_rect(big)) >= cfg["min_area_mm2"]:
                out[big["key"]] = big
    return out


def check_vias(rep: Report, B: Board, R: dict) -> None:
    tp = thermal_pads(B, R)
    per = R.get("thermal_pads", {}).get("mm2_per_via", 2.0)
    for k, p in tp.items():
        r = geom.pad_rect(p)
        n = sum(1 for v in B.vias if v.get("net") == p.get("net") and geom.in_rect(v["x"], v["y"], r))
        need = max(1, math.ceil(geom.rect_area(r) / per))
        if n < need:
            rep.add("TP-001", "warning", f"{k}: {n} via(s) in {geom.rect_area(r):.1f} mm2 thermal pad, plan >= {need}",
                    k, rule="TP-001", vias=n, recommended=need, confidence=HEU)
    gmin = R.get("via_pad_gap_mm", 0.2)
    for v in B.vias:
        vr = v.get("diameter", 0) / 2
        for p in B.pads.values():  # a through via meets pads on every layer
            r = geom.pad_rect(p)
            inside = geom.in_rect(v["x"], v["y"], r)
            loc = f"via ({v['x']:.2f},{v['y']:.2f})"
            if inside and p.get("net") == v.get("net"):
                if p["key"] not in tp and p.get("smd", True):
                    rep.add("VP-001", "warning", f"{loc} inside SMD pad {p['key']}: needs fill/cap or move out (solder wicking)",
                            loc, rule="VP-001", pad=p["key"], confidence=DET)
                continue
            if p.get("net") == v.get("net") and v.get("net"):
                continue
            d = 0.0 if inside else max(0.0, geom.rect_dist(r, (v["x"], v["y"], v["x"], v["y"])) - vr)
            if d < gmin:
                rep.add("VG-001", "error", f"{loc} {v.get('net')} is {d:.2f} mm from pad {p['key']} ({p.get('net') or 'no net'})",
                        loc, rule="VG-001", pad=p["key"], gap_mm=round(d, 3), confidence=DET)


def check_keepouts(rep: Report, B: Board, R: dict) -> None:
    for k in R.get("keepouts", []):
        r, forbid, exc = k["rect"], k.get("forbid", ["via", "track"]), set(k.get("except_nets", []))
        layers = set(k.get("layers", []))
        if "via" in forbid:
            for v in B.vias:
                if v.get("net") not in exc and geom.in_rect(v["x"], v["y"], r, v.get("diameter", 0) / 2):
                    rep.add("KO-001", "error", f"via {v.get('net')} at ({v['x']:.2f},{v['y']:.2f}) inside keep-out {k['id']}",
                            k["id"], rule="KO-001", confidence=DET)
        if "track" in forbid:
            for t in B.tracks:
                if t.get("net") in exc or (layers and t["layer"] not in layers):
                    continue
                if geom.rect_seg_dist(r, seg(t)) < t["width"] / 2:
                    rep.add("KO-001", "error", f"track {t.get('net')} on {t['layer']} enters keep-out {k['id']}",
                            k["id"], rule="KO-001", confidence=DET)


def analyze(board: dict, rules: dict) -> Report:
    B = Board(board)
    if not B.comps:
        raise InputError("board has no components")
    rep = Report("check_layout_rules", {"source": board.get("source", ""), "rules": sorted(rules)})
    for fn in (check_power, check_blocks, check_decoupling, check_roles, check_detour, check_vias, check_keepouts):
        fn(rep, B, rules)
    rep.metrics = {"components": len(B.comps), "pads": len(B.pads), "tracks": len(B.tracks), "vias": len(B.vias),
                   "rules_by_id": dict(sorted({f.check: sum(1 for g in rep.findings if g.check == f.check)
                                               for f in rep.findings}.items()))}
    rep.limitations = [
        "pads are axis-aligned rectangles from their size and rotation; rounded and custom shapes are approximated",
        "pours/regions are not in the neutral board: plane necks, islands and return paths stay with pcb_layout_audit",
        "PW-*: load currents are declared, not simulated; poured copper is an ideal node (no spreading drop, no heat); "
        "capacity is IPC-2221 with no credit for short necks; plating thickness and layer spacing are assumptions "
        "until the fab confirms them",
        "DC-*: the electrically relevant pin is the nearest one on the same rail; confirm by inspection",
    ]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("board")
    ap.add_argument("--rules")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    rules = {}
    if a.rules:
        try:
            with open(a.rules, encoding="utf-8") as fh:
                rules = json.load(fh)
        except (OSError, json.JSONDecodeError) as exc:
            raise InputError(f"cannot read rules {a.rules}: {exc}")
    try:
        rep = analyze(geom.load_board(a.board), rules)
    except (KeyError, TypeError) as exc:
        raise InputError(f"malformed rule or board field: {exc}")
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
