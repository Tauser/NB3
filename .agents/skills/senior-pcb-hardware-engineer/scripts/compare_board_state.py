#!/usr/bin/env python3
"""Is the board after a change/restore the same board as before? Read-only.

Inputs are two pcb_save_board_text(format="json") dumps and, optionally, the two
pcb_get_design_rules replies (rules are not in the dump). Compares every
component, pad, track, via, polygon, region, text, 3D body and the membership of
every net; reports what exists only on one side. Saved state on disk is checked
separately (file hash and app_edited_documents).

Usage: compare_board_state.py BEFORE.json AFTER.json
          [--rules-before R0.json --rules-after R1.json] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import boardtext  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

MAX_LISTED = 25


def compare_primitives(rep: Report, before: list[dict], after: list[dict]) -> dict:
    counts = {}
    for side, prims in (("before", before), ("after", after)):
        counts[side] = dict(sorted(Counter(p.get("TYPE", "?") for p in prims).items()))
    for kind in sorted(set(counts["before"]) | set(counts["after"])):
        if kind in boardtext.DERIVED_TYPES - {"Connection"}:
            continue
        sides = []
        for prims in (before, after):
            own = boardtext.owners(prims)
            sides.append(Counter((boardtext.canon(p), boardtext.label(p, own.get(str(p["ID"]), "")))
                                 for p in prims if p.get("TYPE") == kind))
        gone, new = sides[0] - sides[1], sides[1] - sides[0]
        if not gone and not new:
            continue
        # The ratsnest is derived; a different one still shows connectivity changed.
        sev = "warning" if kind == "Connection" else "error"
        rep.add("state_differs", sev,
                f"{kind}: {sum(gone.values())} only before, {sum(new.values())} only after", kind,
                only_before=sorted(lbl for _, lbl in gone)[:MAX_LISTED],
                only_after=sorted(lbl for _, lbl in new)[:MAX_LISTED])
    return counts


def compare_nets(rep: Report, before: list[dict], after: list[dict]) -> None:
    a, b = boardtext.nets(before), boardtext.nets(after)
    for name in sorted(set(a) | set(b)):
        if name not in a or name not in b:
            rep.add("net_set_differs", "error", f"net only {'before' if name in a else 'after'}", name)
        elif a[name] != b[name]:
            rep.add("net_members_differ", "error",
                    f"{len(a[name])} members before, {len(b[name])} after, or a member changed", name)


def load_rules(path: str) -> dict[str, str]:
    try:
        with open(path, encoding="utf-8-sig") as fh:
            data = json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read rules {path}: {exc}")
    data = data.get("result", data)
    rules = data.get("rules")
    if rules is None:
        raise InputError(f"{path}: not a pcb_get_design_rules reply")
    if data.get("count") not in (None, len(rules)):
        raise InputError(f"{path}: reply says {data['count']} rules but carries {len(rules)} (truncated)")
    return {r["name"]: json.dumps(r, sort_keys=True) for r in rules}


def compare_rules(rep: Report, before: dict, after: dict) -> None:
    for name in sorted(set(before) | set(after)):
        if name not in before or name not in after:
            rep.add("rule_set_differs", "error", f"rule only {'before' if name in before else 'after'}", name)
        elif before[name] != after[name]:
            rep.add("rule_changed", "error", "rule definition changed", name,
                    before=json.loads(before[name]), after=json.loads(after[name]))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("before")
    ap.add_argument("after")
    ap.add_argument("--rules-before")
    ap.add_argument("--rules-after")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    if bool(a.rules_before) != bool(a.rules_after):
        raise InputError("give both --rules-before and --rules-after, or neither")
    before, after = boardtext.load(a.before), boardtext.load(a.after)
    rep = Report("compare_board_state", {"before": a.before, "after": a.after})
    counts = compare_primitives(rep, before, after)
    compare_nets(rep, before, after)
    if a.rules_before:
        compare_rules(rep, load_rules(a.rules_before), load_rules(a.rules_after))
    rep.metrics = {"counts_before": counts["before"], "counts_after": counts["after"],
                   "rules_compared": bool(a.rules_before),
                   "identical": not any(f.severity == "error" for f in rep.findings)}
    rep.limitations = [
        "view/board-option record and session ids are ignored",
        "stackup, net classes and project options are not in the dump",
    ] + ([] if a.rules_before else ["design rules NOT compared (no rules replies given)"])
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
