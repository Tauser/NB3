#!/usr/bin/env python3
"""Build and check one consistent capture of a PCB. Read-only on the design.

The agent calls, in this order, with no write in between:
  pcb_save_board_text(path=DUMP, format="json")
  pcb_get_board_statistics                      -> --stats  (independent counter)
  rows_read(doc="pcb", kind="pad", fields="owner,name,x,y,testpoint_top,
            testpoint_bottom", limit=5000)      -> --pad-rows (optional)
  app_edited_documents                          -> --edited

build writes the neutral board with a "capture" record (board file hash, dump
hash, unsaved flag) and fails when the capture is incomplete or of another
board. fresh checks, before using a capture later, that the board file did not
change. compare takes a second, independent capture (final audit) and reports
what differs from the one the decisions were made on.

Usage:
  capture_board.py build DUMP --board B.PcbDoc --stats S.json --edited E.json
                   [--pad-rows R.json] -o board.json
  capture_board.py fresh board.json
  capture_board.py compare board_used.json board_new.json
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import altium_dump, boardtext  # noqa: E402
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402

# pcb_get_board_statistics field -> primitive type in the dump
COUNTS = {"component_count": "Comp", "pad_count": "Pad", "via_count": "Via",
          "track_count": "Track", "polygon_count": "SignalLayerPolygon"}


def sha256(path: str) -> str:
    try:
        with open(path, "rb") as fh:
            return hashlib.sha256(fh.read()).hexdigest()
    except OSError as exc:
        raise InputError(f"cannot read {path}: {exc}")


def load_reply(path: str, what: str) -> dict:
    try:
        with open(path, encoding="utf-8-sig") as fh:
            data = json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read {what} {path}: {exc}")
    data = data.get("result", data)
    if not isinstance(data, dict) or "error" in data:
        raise InputError(f"{what}: the saved reply is an error or not an object")
    return data


def same_file(a: str, b: str) -> bool:
    return os.path.normcase(os.path.normpath(a)) == os.path.normcase(os.path.normpath(b))


def add_testpoints(board: dict, rows_reply: dict) -> None:
    if rows_reply.get("more"):
        raise InputError("pad rows are incomplete (more=true): read every page")
    unit = rows_reply.get("length_units") or rows_reply.get("units")
    if unit not in ("mm", "mil"):
        raise InputError("pad rows reply has no length unit")
    k = 1.0 if unit == "mm" else boardtext.MM_PER_MIL
    fields = rows_reply.get("fields", [])
    need = {"name", "x", "y", "testpoint_top", "testpoint_bottom"}
    if not need <= set(fields):
        raise InputError(f"pad rows need the fields {sorted(need)}")
    rows = [dict(zip(fields, r)) for r in rows_reply.get("rows", [])]
    pads = [p for c in board["components"] for p in c["pads"]] + board["free_pads"]
    if len(rows) != len(pads):
        raise InputError(f"pad rows: {len(rows)} rows for {len(pads)} pads in the dump")
    index = {}
    for r in rows:
        index[(str(r["name"]), round(r["x"] * k, 2), round(r["y"] * k, 2))] = r
    for p in pads:
        r = index.get((p["number"], round(p["x"], 2), round(p["y"], 2)))
        if r is None:
            raise InputError(f"pad {p['number']} at ({p['x']:.3f},{p['y']:.3f}) has no row: reads disagree")
        p["testpoint"] = [bool(r["testpoint_top"]), bool(r["testpoint_bottom"])]


def build(dump: str, board_path: str, stats: dict, edited: dict, pad_rows: dict | None) -> tuple[dict, Report]:
    prims = boardtext.load(dump)
    rep = Report("capture_board", {"dump": dump, "board": board_path})
    named = altium_dump.board_file(prims)
    if not same_file(named, board_path):
        raise InputError(f"the dump is of {named or 'an unnamed board'}, not of {board_path}")
    kinds: dict[str, int] = {}
    for p in prims:
        kinds[p.get("TYPE", "?")] = kinds.get(p.get("TYPE", "?"), 0) + 1
    checked = 0
    for field, kind in COUNTS.items():
        if field not in stats:
            raise InputError(f"board statistics reply has no {field}")
        checked += 1
        if stats[field] != kinds.get(kind, 0):
            rep.add("count_mismatch", "error",
                    f"{kind}: dump has {kinds.get(kind, 0)}, Altium counts {stats[field]}", kind)
    if "documents" not in edited:
        raise InputError("edited reply has no 'documents' list")
    unsaved = any(same_file(d.get("file_path", ""), board_path) for d in edited["documents"])
    if unsaved:
        rep.add("unsaved_board", "warning",
                "the dump holds unsaved edits; the file hash does not identify this state", board_path)
    board = altium_dump.convert(prims)
    if pad_rows is not None:
        add_testpoints(board, pad_rows)
    else:
        rep.add("testpoints_not_captured", "info", "no pad rows given: test point flags are unknown", board_path)
    for poly in board["polygons"]:
        if not poly["pieces"]:
            rep.add("polygon_without_copper", "warning", "polygon has no poured copper (shelved or not repoured)",
                    poly["name"])
    board["capture"] = {"board": os.path.abspath(board_path), "board_sha256": sha256(board_path),
                        "dump_sha256": sha256(dump), "unsaved": unsaved,
                        "built": time.strftime("%Y-%m-%dT%H:%M:%S"), "counts": kinds}
    rep.metrics = {"counts_checked": checked, "free_pads": len(board["free_pads"]),
                   "polygons": len(board["polygons"]),
                   "locked_components": sorted(c["designator"] for c in board["components"] if c["locked"]),
                   "complete": not any(f.severity == "error" for f in rep.findings)}
    rep.limitations = [
        "component body boxes are not in the dump (placement checks use pad extents)",
        "design rules and stackup are separate replies",
    ]
    return board, rep


def freshness(board: dict) -> Report:
    cap = board.get("capture")
    if not cap:
        raise InputError("board.json has no capture record")
    rep = Report("capture_fresh", {"board": cap["board"], "built": cap["built"]})
    if sha256(cap["board"]) != cap["board_sha256"]:
        rep.add("stale_capture", "error", "the board file changed after this capture: capture again", cap["board"])
    if cap.get("unsaved"):
        rep.add("unsaved_capture", "warning", "captured with unsaved edits: freshness cannot be proven", cap["board"])
    return rep


def compare(used: dict, new: dict) -> Report:
    rep = Report("capture_compare", {})
    for key in ("components", "free_pads", "tracks", "arcs", "vias", "polygons", "outline"):
        a, b = used.get(key), new.get(key)
        if isinstance(a, list) and isinstance(b, list):
            a, b = (sorted(json.dumps(x, sort_keys=True) for x in v) for v in (a, b))
        if a != b:
            rep.add("capture_differs", "error",
                    f"{key}: the independent capture does not match the one used", key)
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="mode", required=True)
    b = sub.add_parser("build")
    b.add_argument("dump")
    b.add_argument("--board", required=True)
    b.add_argument("--stats", required=True)
    b.add_argument("--edited", required=True)
    b.add_argument("--pad-rows")
    b.add_argument("-o", "--out", required=True)
    f = sub.add_parser("fresh")
    f.add_argument("board_json")
    c = sub.add_parser("compare")
    c.add_argument("used")
    c.add_argument("new")
    a = ap.parse_args()
    if a.mode == "fresh":
        return emit(freshness(load_reply(a.board_json, "board.json")), None)
    if a.mode == "compare":
        return emit(compare(load_reply(a.used, "capture"), load_reply(a.new, "capture")), None)
    board, rep = build(a.dump, a.board, load_reply(a.stats, "stats"), load_reply(a.edited, "edited"),
                       load_reply(a.pad_rows, "pad rows") if a.pad_rows else None)
    if rep.metrics["complete"]:
        with open(a.out, "w", encoding="utf-8") as fh:
            json.dump(board, fh)
    return emit(rep, None)


if __name__ == "__main__":
    run_main(main)
