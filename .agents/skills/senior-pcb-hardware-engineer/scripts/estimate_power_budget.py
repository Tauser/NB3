#!/usr/bin/env python3
"""Propagate a power tree and report rail currents, converter input currents,
dissipation and margins (CALC-class evidence). Read-only.

Input JSON (see templates/power-budget.example.json):
  sources: [{id, voltage, max_current}]
  rails:   [{id, from, type: buck|boost|ldo|switch, voltage, max_current,
             efficiency (switching), iq (ldo, A)}]
  loads:   [{id, rail, avg, peak}]   currents in A

Scenarios: "avg" uses avg currents; "peak" assumes all peaks simultaneously
(worst case). Margin = 1 - demand / limit; below --min-margin is a warning,
negative is an error.

Usage: estimate_power_budget.py budget.json [--min-margin 0.2] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.calc import ldo_dissipation_w  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402


def compute(data: dict, min_margin: float) -> Report:
    rep = Report("estimate_power_budget", {"min_margin": min_margin})
    sources = {s["id"]: s for s in data.get("sources", [])}
    rails = {r["id"]: r for r in data.get("rails", [])}
    loads = data.get("loads", [])
    if not sources or not rails:
        raise InputError("need at least one source and one rail")
    nodes = {**{k: {"kind": "source", **v} for k, v in sources.items()}, **{k: {"kind": "rail", **v} for k, v in rails.items()}}
    for r in rails.values():
        if r.get("from") not in nodes:
            raise InputError(f"rail {r['id']} fed from unknown '{r.get('from')}'")
        if r.get("type") not in ("buck", "boost", "ldo", "switch"):
            raise InputError(f"rail {r['id']}: type must be buck, boost, ldo or switch")
        if r["type"] in ("buck", "boost") and not (0 < r.get("efficiency", 0) <= 1):
            raise InputError(f"rail {r['id']}: switching converter needs 0 < efficiency <= 1")
    for ld in loads:
        if ld.get("rail") not in nodes:
            raise InputError(f"load {ld.get('id')} on unknown rail '{ld.get('rail')}'")

    # topological order: children before parents
    order, state = [], {}

    def visit(n: str) -> None:
        if state.get(n) == 1:
            raise InputError(f"cycle in power tree at {n}")
        if state.get(n) == 2:
            return
        state[n] = 1
        for child in [r["id"] for r in rails.values() if r["from"] == n]:
            visit(child)
        state[n] = 2
        order.append(n)

    for s in sources:
        visit(s)
    unreached = set(rails) - set(order)
    if unreached:
        raise InputError(f"rails not connected to a source: {sorted(unreached)}")

    result = {}
    for scenario in ("avg", "peak"):
        out_i = {n: 0.0 for n in nodes}
        diss = {}
        for ld in loads:
            out_i[ld["rail"]] += float(ld.get(scenario, ld.get("avg", 0.0)))
        for n in order:
            node = nodes[n]
            if node["kind"] != "rail":
                continue
            v_in = nodes[node["from"]]["voltage"]
            i_out = out_i[n]
            t = node["type"]
            if t == "ldo":
                if v_in < node["voltage"]:
                    rep.add("ldo_headroom", "error", f"input {v_in} V below output {node['voltage']} V", n)
                    i_in, p = i_out, 0.0
                else:
                    iq = float(node.get("iq", 0.0))
                    i_in = i_out + iq
                    p = ldo_dissipation_w(v_in, node["voltage"], i_out, iq)
            elif t == "switch":
                i_in, p = i_out, 0.0
            else:
                p_out = node["voltage"] * i_out
                p_in = p_out / node["efficiency"]
                i_in, p = p_in / v_in, p_in - p_out
            out_i[node["from"]] += i_in
            diss[n] = p
        rows = {}
        for n, node in nodes.items():
            limit = node.get("max_current")
            demand = out_i[n]
            margin = None if not limit else 1 - demand / limit
            rows[n] = {"current_a": round(demand, 4), "limit_a": limit,
                       "margin": None if margin is None else round(margin, 3),
                       "dissipation_w": round(diss.get(n, 0.0), 4)}
            if margin is not None and scenario == "peak":
                if margin < 0:
                    rep.add("over_limit", "error", f"peak demand {demand:.3f} A exceeds {limit} A", n)
                elif margin < min_margin:
                    rep.add("low_margin", "warning", f"peak margin {margin:.0%} below {min_margin:.0%}", n)
            if limit is None:
                rep.add("no_limit", "info", "no max_current given: margin not computed", n)
        result[scenario] = rows
    total_in = {s: {k: result[s][k]["current_a"] for k in sources} for s in result}
    rep.metrics = {"scenarios": result, "source_current_a": total_in}
    rep.limitations = [
        "efficiency is a single number per converter: use the datasheet curve at the actual load",
        "peak scenario assumes all peaks coincide (conservative); inrush and transients need separate analysis",
        "trace, via and connector drops are not included: see power-integrity review",
    ]
    # info findings are emitted for both scenarios; keep one copy
    seen, uniq = set(), []
    for f in rep.findings:
        key = (f.check, f.location, f.message)
        if key not in seen:
            seen.add(key)
            uniq.append(f)
    rep.findings = uniq
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("budget")
    ap.add_argument("--min-margin", type=float, default=0.2)
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    try:
        data = json.load(open(a.budget, encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read {a.budget}: {exc}")
    rep = compute(data, a.min_margin)
    rep.inputs["budget"] = a.budget
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
