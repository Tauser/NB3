"""pcb_save_board_text(format="json") -> primitives with stable keys.

The dump is one file written in one call, so it is a consistent picture of the
board: every primitive, with lengths carrying their unit ("12mil") and net
membership on the Net object (GROUPOBJECTS). Primitive IDs are session handles
and change when the board is reopened, so they are replaced by content keys.
Design rules are not part of the dump; compare pcb_get_design_rules replies.
"""
from __future__ import annotations

import json
import re

from .report import InputError

MM_PER_MIL = 0.0254
# Session or save artefacts that say nothing about the design.
VOLATILE = {"ID", "SELECTION", "DATE", "TIME", "FILENAME", "DESIGNATORID", "COMMENTID", "GROUPOBJECTS", "NETID",
            "UNIONINDEX", "MANHATTANLENGTH", "SOURCEFOOTPRINTLIBRARY", "SOURCECOMPONENTLIBRARY"}
# Derived by Altium from the other objects: the ratsnest and the view setup.
DERIVED_TYPES = {"Connection", "Board"}
_LENGTH = re.compile(r"^\s*(-?\d+(?:\.\d+)?)(mil|mm)\s*$")


def load(path: str) -> list[dict]:
    try:
        with open(path, encoding="utf-8-sig") as fh:
            data = json.load(fh)
    except (OSError, json.JSONDecodeError) as exc:
        raise InputError(f"cannot read board text {path}: {exc}")
    prims = data.get("Primitives") if isinstance(data, dict) else None
    if not prims:
        raise InputError(f"{path}: no Primitives; expected pcb_save_board_text(format='json')")
    return prims


def length_mm(value: str, key: str = "length") -> float:
    """A dump length. The unit is part of the value; a bare number is an error."""
    m = _LENGTH.match(str(value))
    if not m:
        raise InputError(f"{key}: length without an explicit unit: {value!r}")
    return float(m.group(1)) * (MM_PER_MIL if m.group(2) == "mil" else 1.0)


def canon(prim: dict) -> str:
    return json.dumps({k: v for k, v in prim.items() if k not in VOLATILE}, sort_keys=True,
                      separators=(",", ":"), default=str)


def label(prim: dict, owner: str = "") -> str:
    """Short human name for one primitive."""
    t = prim.get("TYPE", "?")
    if t == "Comp":
        return f"Comp {prim.get('SOURCEDESIGNATOR', '?')} @ {prim.get('X')},{prim.get('Y')}"
    if t == "Pad":
        return f"Pad {owner + '.' if owner else ''}{prim.get('NAME', '?')} @ {prim.get('X')},{prim.get('Y')}"
    if t == "Track":
        return f"Track {prim.get('LAYER')} {prim.get('X1')},{prim.get('Y1')} -> {prim.get('X2')},{prim.get('Y2')}"
    if "X" in prim:
        return f"{t} {prim.get('LAYER')} @ {prim.get('X')},{prim.get('Y')}"
    return f"{t} {prim.get('NAME', '')} {prim.get('LAYER', '')}".strip()


def designator(comp: dict, by_id: dict[str, dict]) -> str:
    """The designator shown on the board. Parts placed by hand (mounting holes)
    have no SOURCEDESIGNATOR, only the designator text."""
    text = by_id.get(str(comp.get("DESIGNATORID")), {}).get("TEXT", "")
    return text or comp.get("SOURCEDESIGNATOR", "")


def owners(prims: list[dict]) -> dict[str, str]:
    """primitive id -> designator of the component that owns it."""
    by_id = {str(p["ID"]): p for p in prims}
    out = {}
    for c in prims:
        if c.get("TYPE") == "Comp":
            ref = designator(c, by_id) or "?"
            for m in c.get("GROUPOBJECTS") or []:
                out[str(m["ID"])] = ref
    return out


def nets(prims: list[dict]) -> dict[str, list[str]]:
    """net name -> sorted content keys of every member (pads, tracks, vias, pours)."""
    by_id = {str(p["ID"]): p for p in prims}
    out = {}
    for n in prims:
        if n.get("TYPE") != "Net":
            continue
        members = []
        for m in n.get("GROUPOBJECTS") or []:
            p = by_id.get(str(m["ID"]))
            if p is None:
                raise InputError(f"net {n.get('NAME')}: member {m['ID']} is not in the dump (incomplete capture)")
            if p.get("TYPE") not in DERIVED_TYPES:
                members.append(canon(p))
        out[n.get("NAME", "?")] = sorted(members)
    return out
