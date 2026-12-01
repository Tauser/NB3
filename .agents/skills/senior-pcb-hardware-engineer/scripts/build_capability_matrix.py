#!/usr/bin/env python3
"""Turn an eda-agent `tool_catalog` JSON dump into a capability table
(markdown or JSON), grouped by category, with maturity and interaction.
Read-only. Use it to refresh references/altium-automation.md after an
eda-agent update.

Usage: build_capability_matrix.py CATALOG.json [--format md|json] [--category pcb]
"""
from __future__ import annotations

import argparse
import json
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import InputError, run_main  # noqa: E402

WRITE_INTERACTIONS = ("silent", "modal", "partial")


def build(catalog: dict, category: str | None) -> dict:
    tools = catalog.get("tools")
    if not isinstance(tools, list):
        raise InputError("catalog has no 'tools' list (dump tool_catalog without filters)")
    rows = []
    for t in tools:
        if category and t.get("category") != category:
            continue
        for k in ("name", "category", "maturity", "interaction"):
            if k not in t:
                raise InputError(f"tool entry without '{k}': {t}")
        rows.append({
            "name": t["name"], "category": t["category"], "maturity": t["maturity"],
            "interaction": t["interaction"],
            "may_modify": t["interaction"] in WRITE_INTERACTIONS,
            "needs_altium": t["maturity"] != "offline",
            "description": t.get("description", ""),
        })
    rows.sort(key=lambda r: (r["category"], r["name"]))
    return {
        "count": len(rows),
        "by_category": dict(Counter(r["category"] for r in rows)),
        "by_maturity": dict(Counter(r["maturity"] for r in rows)),
        "by_interaction": dict(Counter(r["interaction"] for r in rows)),
        "tools": rows,
    }


def to_markdown(m: dict) -> str:
    out = [f"# Catálogo de ferramentas ({m['count']})", "",
           f"Maturidade: {m['by_maturity']}  ", f"Interação: {m['by_interaction']}", ""]
    cat = None
    for r in m["tools"]:
        if r["category"] != cat:
            cat = r["category"]
            out += ["", f"## {cat}", "", "| Ferramenta | Maturidade | Interação | Pode modificar | Precisa do Altium |", "|---|---|---|---|---|"]
        out.append(f"| `{r['name']}` | {r['maturity']} | {r['interaction']} | {'sim' if r['may_modify'] else 'não'} | {'sim' if r['needs_altium'] else 'não'} |")
    return "\n".join(out) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("catalog")
    ap.add_argument("--format", choices=["md", "json"], default="md")
    ap.add_argument("--category")
    a = ap.parse_args()
    try:
        catalog = json.load(open(a.catalog, encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read catalog: {exc}")
    m = build(catalog, a.category)
    sys.stdout.reconfigure(encoding="utf-8")
    print(to_markdown(m) if a.format == "md" else json.dumps(m, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    run_main(main)
