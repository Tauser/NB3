#!/usr/bin/env python3
"""Audit a BOM CSV (Altium, JLC, KiCad or generic export). Read-only.

Checks: missing MPN/manufacturer on fitted lines, duplicate designators,
quantity vs designator count, NRND/EOL/obsolete lifecycle, value/package
diversity, sub-0603 passives (need justification), DNP lines.

Usage: audit_bom.py BOM.csv [--small-ok R12,C7] [-o out.json]
"""
from __future__ import annotations

import argparse
import os
import re
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import Report, emit, run_main  # noqa: E402
from hwlib.tables import read_bom  # noqa: E402

PASSIVE = re.compile(r"^(R|C|L|FB)\d+$", re.I)
SMALL = re.compile(r"(?<!\d)(0402|0201|01005|1005metric|0603metric)(?!\d)", re.I)
BAD_LIFECYCLE = ("nrnd", "not recommended", "eol", "end of life", "obsolete", "last time buy", "discontinued")


def audit(path: str, small_ok: set[str]) -> Report:
    rep = Report("audit_bom", {"bom": path})
    items = read_bom(path)
    seen: dict[str, int] = {}
    fitted_parts = 0
    values_by_prefix: dict[str, set] = defaultdict(set)
    packages = Counter()
    for it in items:
        refs = it["designators"]
        loc = f"line {it['line']}: {','.join(refs[:4])}{'...' if len(refs) > 4 else ''}"
        for r in refs:
            if r in seen:
                rep.add("duplicate_designator", "error", f"{r} appears on lines {seen[r]} and {it['line']}", r)
            seen[r] = it["line"]
        if it["quantity"] is not None and it["quantity"] != len(refs):
            rep.add("quantity_mismatch", "error", f"quantity {it['quantity']} but {len(refs)} designators", loc)
        if it["dnp"]:
            rep.add("dnp", "info", "line marked DNP", loc)
            continue
        fitted_parts += len(refs)
        if not it["mpn"]:
            rep.add("missing_mpn", "error", "fitted line without manufacturer part number", loc, comment=it["comment"])
        if not it["manufacturer"]:
            rep.add("missing_manufacturer", "warning", "fitted line without manufacturer", loc)
        lc = it["lifecycle"].lower()
        if lc and any(b in lc for b in BAD_LIFECYCLE):
            rep.add("lifecycle", "error", f"lifecycle '{it['lifecycle']}' needs a documented justification or replacement", loc, mpn=it["mpn"])
        if not lc:
            rep.add("lifecycle_unknown", "info", "no lifecycle column/value: check at the distributor and record the date", loc)
        if it["footprint"]:
            packages[it["footprint"]] += len(refs)
        prefix = re.match(r"[A-Za-z]+", refs[0]).group(0).upper() if re.match(r"[A-Za-z]+", refs[0]) else "?"
        if it["comment"]:
            values_by_prefix[prefix].add(it["comment"])
        if PASSIVE.match(refs[0]) and SMALL.search(it["footprint"] or ""):
            unjustified = [r for r in refs if r not in small_ok]
            if unjustified:
                rep.add("small_passive", "warning", f"{it['footprint']} passive without recorded justification (prefer 0603/0805)", loc, refs=unjustified)
    rep.metrics = {
        "lines": len(items),
        "fitted_parts": fitted_parts,
        "unique_designators": len(seen),
        "distinct_packages": len(packages),
        "distinct_values_by_prefix": {k: len(v) for k, v in sorted(values_by_prefix.items())},
        "packages": dict(packages.most_common()),
    }
    rep.limitations = [
        "availability, price and lead time are not checked (need distributor data with date)",
        "MPN validity is not checked against a manufacturer database",
    ]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("bom")
    ap.add_argument("--small-ok", default="", help="comma list of designators whose 0402/0201 size is justified")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    small_ok = {s.strip() for s in a.small_ok.split(",") if s.strip()}
    return emit(audit(a.bom, small_ok), a.out)


if __name__ == "__main__":
    run_main(main)
