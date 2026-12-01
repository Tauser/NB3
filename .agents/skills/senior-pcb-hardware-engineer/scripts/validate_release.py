#!/usr/bin/env python3
"""Validate a release package against its manifest. Read-only unless
--write-hashes is given (then only the manifest file is updated).

Checks: every required artifact exists (file or non-empty folder), recorded
sha256 hashes match, BOM designators == pick-and-place designators (minus DNP),
DNP list consistent with the BOM, no open P0/P1 issues, approvals present,
revision recorded.

Usage: validate_release.py MANIFEST.json [--root DIR] [--write-hashes] [-o out.json]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402
from hwlib.tables import read_bom, read_pnp  # noqa: E402


def sha256_of(path: str) -> str:
    h = hashlib.sha256()
    if os.path.isdir(path):
        for name in sorted(os.listdir(path)):
            p = os.path.join(path, name)
            if os.path.isfile(p):
                h.update(name.encode())
                h.update(open(p, "rb").read())
    else:
        h.update(open(path, "rb").read())
    return h.hexdigest()


def validate(manifest: dict, root: str, write_hashes: bool) -> Report:
    rep = Report("validate_release", {"root": root})
    for key in ("board", "revision", "artifacts"):
        if not manifest.get(key) or str(manifest.get(key)).startswith("<"):
            rep.add("manifest_field", "error", f"manifest field '{key}' missing or placeholder")
    paths = {}
    for art in manifest.get("artifacts", []):
        p = os.path.join(root, art["path"])
        role = art.get("role", art["path"])
        exists = os.path.isfile(p) or (os.path.isdir(p) and any(os.scandir(p)))
        if not exists:
            rep.add("missing_artifact", "error" if art.get("required", True) else "warning", f"{art['path']} not found", role)
            continue
        paths[role] = p
        digest = sha256_of(p)
        if write_hashes:
            art["sha256"] = digest
        elif art.get("sha256") and art["sha256"] != digest:
            rep.add("hash_mismatch", "error", "file changed after the manifest was written", role)
        elif not art.get("sha256"):
            rep.add("hash_missing", "warning", "no sha256 recorded (run with --write-hashes)", role)

    dnp = set(manifest.get("dnp", []))
    if "bom" in paths and "pnp" in paths and os.path.isfile(paths["bom"]) and os.path.isfile(paths["pnp"]):
        bom = read_bom(paths["bom"])
        fitted = {r for it in bom if not it["dnp"] for r in it["designators"]}
        bom_dnp = {r for it in bom if it["dnp"] for r in it["designators"]}
        placed = {p["designator"] for p in read_pnp(paths["pnp"])}
        for r in sorted(fitted - placed):
            rep.add("bom_not_in_pnp", "error", "fitted BOM part has no placement", r)
        for r in sorted(placed - fitted - bom_dnp - dnp):
            rep.add("pnp_not_in_bom", "error", "placement without a fitted BOM line", r)
        for r in sorted((placed & (bom_dnp | dnp))):
            rep.add("dnp_in_pnp", "warning", "DNP part present in pick-and-place (assembler may place it)", r)
        if dnp and dnp != bom_dnp:
            rep.add("dnp_mismatch", "error", f"manifest DNP {sorted(dnp ^ bom_dnp)} differs from BOM DNP")
        rep.metrics.update({"bom_fitted": len(fitted), "pnp_parts": len(placed), "dnp": len(bom_dnp | dnp)})
    else:
        rep.add("bom_pnp_check_skipped", "warning", "BOM or PnP artifact missing: consistency not checked")

    for issue in manifest.get("open_issues", []):
        if issue.get("severity") in ("P0", "P1") and issue.get("open", True):
            rep.add("blocking_issue", "error", f"{issue.get('severity')} open: {issue.get('title', issue.get('id'))}", issue.get("id", ""))
    if not manifest.get("approvals"):
        rep.add("no_approval", "warning", "no approval recorded in the manifest")
    rep.metrics["artifacts"] = len(manifest.get("artifacts", []))
    rep.limitations = ["does not re-run DRC/ERC; it checks that their reports are in the package"]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest")
    ap.add_argument("--root", help="package folder (default: manifest folder)")
    ap.add_argument("--write-hashes", action="store_true")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    try:
        manifest = json.load(open(a.manifest, encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read manifest: {exc}")
    root = a.root or os.path.dirname(os.path.abspath(a.manifest))
    rep = validate(manifest, root, a.write_hashes)
    rep.inputs["manifest"] = a.manifest
    if a.write_hashes:
        with open(a.manifest, "w", encoding="utf-8") as fh:
            json.dump(manifest, fh, indent=2)
            fh.write("\n")
    return emit(rep, a.out)


if __name__ == "__main__":
    run_main(main)
