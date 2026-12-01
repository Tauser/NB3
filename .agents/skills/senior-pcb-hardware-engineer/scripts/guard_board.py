#!/usr/bin/env python3
"""Gate in front of every write batch (and every restore) on an Altium board.

record: hash the board on disk, optionally copy it to a backup folder, and
write an identity record. Do it before the first batch and again after each
batch you save, so a save made by someone else shows up as a hash change.

verify: compare the live session with the record. Replies are the saved JSON of
eda-agent tools: app_get_active_document, proj_get_focused,
app_document_owners, app_edited_documents. All four are required; an unchecked
condition is not a passed one. Exit 0 = go, 1 = stop.

Usage:
  guard_board.py record BOARD.PcbDoc --project P.PrjPcb [--backup DIR] -o id.json
  guard_board.py verify id.json --active a.json --focused f.json
                 --owners o.json --edited e.json [-o out.json]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import InputError, Report, emit, run_main  # noqa: E402


def norm(path: str) -> str:
    return os.path.normcase(os.path.normpath(path or ""))


def sha256(path: str) -> str:
    try:
        with open(path, "rb") as fh:
            return hashlib.sha256(fh.read()).hexdigest()
    except OSError as exc:
        raise InputError(f"cannot read {path}: {exc}")


def reply(path: str, what: str) -> dict:
    try:
        with open(path, encoding="utf-8-sig") as fh:
            data = json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read {what} reply {path}: {exc}")
    data = data.get("result", data) if isinstance(data, dict) else data
    if not isinstance(data, dict) or "error" in data:
        raise InputError(f"{what}: the saved reply is an error or not an object")
    return data


def record(board: str, project: str, backup: str | None) -> dict:
    board, digest = os.path.abspath(board), sha256(board)
    rec = {"board": board, "project": os.path.abspath(project), "sha256": digest,
           "recorded": time.strftime("%Y-%m-%dT%H:%M:%S"), "backup": None}
    if backup:
        os.makedirs(backup, exist_ok=True)
        dest = os.path.join(backup, f"{os.path.basename(board)}.{digest[:12]}.bak")
        shutil.copyfile(board, dest)
        if sha256(dest) != digest:
            raise InputError(f"backup {dest} does not match the board")
        rec["backup"] = os.path.abspath(dest)
    return rec


def verify(rec: dict, active: dict, focused: dict, owners: dict, edited: dict) -> Report:
    rep = Report("guard_board", {"board": rec["board"], "recorded": rec["recorded"]})
    want = norm(rec["board"])
    if not os.path.isfile(rec["board"]):
        rep.add("board_missing", "error", "the recorded board file is gone", rec["board"])
    elif sha256(rec["board"]) != rec["sha256"]:
        rep.add("board_changed_on_disk", "error",
                "the file changed since the record: re-capture and re-record before writing", rec["board"])
    if norm(active.get("file_path", "")) != want:
        rep.add("wrong_active_document", "error", f"active document is {active.get('file_path') or 'none'}", rec["board"])
    # Restore and several writes act on the focused project, not on a path.
    if norm(focused.get("project_path", "")) != norm(rec["project"]):
        rep.add("wrong_focused_project", "error",
                f"focused project is {focused.get('project_path') or 'none'}", rec["project"])
    for d in owners.get("documents", []):
        if norm(d.get("document", "")).lower() in (want.lower(), norm(rec["project"]).lower()) \
                and d.get("held") and not d.get("yours"):
            rep.add("held_by_another_session", "error",
                    f"session {d.get('session')} holds it (last: {d.get('last_command')})", d.get("document", ""))
    if "documents" not in owners or "documents" not in edited:
        raise InputError("owners/edited replies have no 'documents' list")
    for d in edited["documents"]:
        if norm(d.get("file_path", "")) == want:
            rep.add("unsaved_edits", "warning",
                    f"unsaved edits since {d.get('last_edit')} ({d.get('last_command')}): "
                    "the disk hash and backup do not include them", rec["board"])
    for d in edited.get("lost", []):
        if norm(d.get("file_path", "")) == want:
            rep.add("edits_lost", "warning", f"edits were dropped: {d.get('note')}", rec["board"])
    if not rec.get("backup"):
        rep.add("no_backup", "warning", "no file backup in the record", rec["board"])
    rep.metrics = {"go": not any(f.severity == "error" for f in rep.findings)}
    rep.limitations = ["document ownership covers eda-agent sessions only, not edits made by hand in Altium"]
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="mode", required=True)
    r = sub.add_parser("record")
    r.add_argument("board")
    r.add_argument("--project", required=True)
    r.add_argument("--backup")
    r.add_argument("-o", "--out", required=True)
    v = sub.add_parser("verify")
    v.add_argument("record")
    for name in ("active", "focused", "owners", "edited"):
        v.add_argument(f"--{name}", required=True)
    v.add_argument("-o", "--out")
    a = ap.parse_args()
    if a.mode == "record":
        rec = record(a.board, a.project, a.backup)
        with open(a.out, "w", encoding="utf-8") as fh:
            json.dump(rec, fh, indent=1)
        print(json.dumps(rec, indent=1))
        return 0
    rec = reply(a.record, "record")
    return emit(verify(rec, *(reply(getattr(a, n), n) for n in ("active", "focused", "owners", "edited"))), a.out)


if __name__ == "__main__":
    run_main(main)
