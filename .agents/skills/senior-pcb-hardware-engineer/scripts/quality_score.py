#!/usr/bin/env python3
"""Engineering Quality Score with separate verification coverage. Read-only.

Input JSON (templates/review-input.example.json):
  criteria: [{domain, name, score 0-5, status: verified|not_verified|not_applicable, evidence}]
  issues:   [{id, severity P0-P4, title, open}]
  weights:  optional {domain: weight} overriding the defaults below

Rules: not_verified criteria score 0 and lower coverage; not_applicable ones
are removed from the domain; any open P0/P1 makes the result BLOCKED
regardless of score. Internal comparison tool, not a certification.

Usage: quality_score.py review.json [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

DEFAULT_WEIGHTS = {
    "electrical": 20, "power": 15, "si_emc": 15, "components": 10, "placement_routing": 10,
    "dfm_dfa": 10, "mechanical_thermal": 8, "test_service": 7, "silkscreen_identity": 5,
}
STATUSES = ("verified", "not_verified", "not_applicable")


def score(data: dict) -> Report:
    rep = Report("quality_score", {})
    weights = {**DEFAULT_WEIGHTS, **data.get("weights", {})}
    by_domain: dict[str, list] = {d: [] for d in weights}
    for c in data.get("criteria", []):
        d, st = c.get("domain"), c.get("status")
        if d not in weights:
            raise InputError(f"unknown domain '{d}' (known: {sorted(weights)})")
        if st not in STATUSES:
            raise InputError(f"criterion '{c.get('name')}': status must be one of {STATUSES}")
        s = c.get("score", 0)
        if st == "verified" and not (0 <= s <= 5):
            raise InputError(f"criterion '{c.get('name')}': score must be 0-5")
        if st == "verified" and not c.get("evidence"):
            rep.add("no_evidence", "error", "criterion marked verified without evidence", c.get("name", ""))
        by_domain[d].append(c)

    total_w = applicable_w = verified_w = achieved = 0.0
    domains = {}
    for d, w in weights.items():
        crit = [c for c in by_domain[d] if c["status"] != "not_applicable"]
        if not by_domain[d]:
            domains[d] = {"weight": w, "score_pct": 0.0, "coverage": 0.0, "note": "no criteria evaluated"}
            total_w += w
            applicable_w += w
            continue
        if not crit:
            domains[d] = {"weight": w, "note": "not applicable"}
            continue
        total_w += w
        applicable_w += w
        ver = [c for c in crit if c["status"] == "verified"]
        cov = len(ver) / len(crit)
        pct = sum(c["score"] for c in ver) / (5 * len(crit))
        verified_w += w * cov
        achieved += w * pct
        domains[d] = {"weight": w, "score_pct": round(100 * pct, 1), "coverage": round(cov, 3)}
    blocking = [i for i in data.get("issues", []) if i.get("severity") in ("P0", "P1") and i.get("open", True)]
    for i in blocking:
        rep.add("blocking_issue", "error", f"{i['severity']} open: {i.get('title', '')}", i.get("id", ""))
    overall = 100 * achieved / applicable_w if applicable_w else 0.0
    coverage = verified_w / applicable_w if applicable_w else 0.0
    rep.metrics = {
        "score": round(overall, 1),
        "coverage": round(coverage, 3),
        "result": "BLOCKED" if blocking else ("INCOMPLETE" if coverage < 1 else "SCORED"),
        "domains": domains,
        "open_issues_by_severity": {s: sum(1 for i in data.get("issues", []) if i.get("severity") == s and i.get("open", True)) for s in ("P0", "P1", "P2", "P3", "P4")},
    }
    rep.limitations = ["the score summarises reviewer judgement; it does not replace the gate checklists"]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("review")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    try:
        data = json.load(open(a.review, encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read {a.review}: {exc}")
    rep = score(data)
    rep.inputs["review"] = a.review
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
