"""CSV readers for BOM and pick-and-place exports (Altium, JLC, KiCad, generic)."""
from __future__ import annotations

import csv
import io
import os
import re

from .report import InputError

# Normalised column -> accepted header spellings (lower-case, stripped).
BOM_COLUMNS = {
    "designator": ["designator", "designators", "reference", "references", "ref", "refdes"],
    "comment": ["comment", "value", "val"],
    "footprint": ["footprint", "package", "pattern", "case/package"],
    "quantity": ["quantity", "qty", "count"],
    "mpn": ["manufacturer part number", "manufacturer part number 1", "mpn", "mfr part number", "part number", "mfr. part #"],
    "manufacturer": ["manufacturer", "manufacturer 1", "mfr", "manufacturer name"],
    "supplier_pn": ["supplier part number", "supplier part number 1", "lcsc part #", "lcsc", "lcsc part number", "jlcpcb part #"],
    "lifecycle": ["lifecycle", "lifecycle status", "part status", "life cycle"],
    "dnp": ["dnp", "do not populate", "fitted", "not fitted", "populate"],
}

PNP_COLUMNS = {
    "designator": ["designator", "ref", "reference"],
    "x": ["mid x", "center-x(mm)", "posx", "x", "center x", "ref x"],
    "y": ["mid y", "center-y(mm)", "posy", "y", "center y", "ref y"],
    "layer": ["layer", "side", "tb"],
    "rotation": ["rotation", "rot"],
    "footprint": ["footprint", "package"],
    "comment": ["comment", "value", "val"],
}


def _read_text(path: str) -> str:
    if not os.path.isfile(path):
        raise InputError(f"file not found: {path}")
    raw = open(path, "rb").read()
    for enc in ("utf-8-sig", "cp1252", "latin-1"):
        try:
            return raw.decode(enc)
        except UnicodeDecodeError:
            continue
    raise InputError(f"cannot decode {path}")


def _rows(path: str, must_have: str) -> list[list[str]]:
    text = _read_text(path)
    sample = text[:4096]
    try:
        dialect = csv.Sniffer().sniff(sample, delimiters=",;\t")
    except csv.Error:
        dialect = csv.excel
    rows = [r for r in csv.reader(io.StringIO(text), dialect)]
    # Altium reports put a preamble before the header row: find it.
    for i, row in enumerate(rows):
        if any(c.strip().lower() in must_have for c in row):
            return rows[i:]
    raise InputError(f"no header row with one of {sorted(must_have)} in {path}")


def _map_header(header: list[str], spec: dict[str, list[str]]) -> dict[str, int]:
    norm = [h.strip().lower() for h in header]
    mapping: dict[str, int] = {}
    for key, names in spec.items():
        for name in names:
            if name in norm:
                mapping[key] = norm.index(name)
                break
    return mapping


def expand_designators(text: str) -> list[str]:
    """'R1, R2 R5-R7' -> ['R1','R2','R5','R6','R7']."""
    out: list[str] = []
    for tok in re.split(r"[,\s;]+", text.strip()):
        if not tok:
            continue
        m = re.fullmatch(r"([A-Za-z_]+)(\d+)-(?:\1)?(\d+)", tok)
        if m:
            pre, a, b = m.group(1), int(m.group(2)), int(m.group(3))
            if b < a or b - a > 10000:
                raise InputError(f"bad designator range {tok}")
            out.extend(f"{pre}{n}" for n in range(a, b + 1))
        else:
            out.append(tok)
    return out


def _truthy_dnp(header_name: str, value: str) -> bool:
    v = value.strip().lower()
    if header_name in ("fitted", "populate"):
        return v in ("no", "n", "false", "0", "not fitted", "dnp")
    return v in ("yes", "y", "true", "1", "dnp", "x", "not fitted")


def read_bom(path: str) -> list[dict]:
    rows = _rows(path, set(BOM_COLUMNS["designator"]))
    header, body = rows[0], rows[1:]
    col = _map_header(header, BOM_COLUMNS)
    if "designator" not in col:
        raise InputError("BOM has no designator column")
    dnp_header = header[col["dnp"]].strip().lower() if "dnp" in col else ""
    items = []
    for line_no, row in enumerate(body, start=2):
        if not any(c.strip() for c in row):
            continue
        get = lambda k: row[col[k]].strip() if k in col and col[k] < len(row) else ""  # noqa: E731
        refs = expand_designators(get("designator"))
        if not refs:
            continue
        qty_text = get("quantity")
        try:
            qty = int(float(qty_text)) if qty_text else None
        except ValueError:
            qty = None
        comment = get("comment")
        items.append({
            "line": line_no,
            "designators": refs,
            "comment": comment,
            "footprint": get("footprint"),
            "quantity": qty,
            "mpn": get("mpn"),
            "manufacturer": get("manufacturer"),
            "supplier_pn": get("supplier_pn"),
            "lifecycle": get("lifecycle"),
            "dnp": _truthy_dnp(dnp_header, get("dnp")) if "dnp" in col else comment.strip().upper() in ("DNP", "NC", "DNF"),
        })
    return items


_NUM = re.compile(r"^\s*(-?[\d.]+)\s*(mm|mil)?\s*$", re.I)


def _length_mm(text: str, default_unit: str) -> float:
    m = _NUM.match(text)
    if not m:
        raise InputError(f"bad coordinate '{text}'")
    value = float(m.group(1))
    unit = (m.group(2) or default_unit).lower()
    return value * 0.0254 if unit == "mil" else value


def read_pnp(path: str, default_unit: str = "mm") -> list[dict]:
    rows = _rows(path, set(PNP_COLUMNS["designator"]))
    header, body = rows[0], rows[1:]
    col = _map_header(header, PNP_COLUMNS)
    for need in ("designator", "x", "y"):
        if need not in col:
            raise InputError(f"pick-and-place has no {need} column")
    parts = []
    for row in body:
        if not any(c.strip() for c in row):
            continue
        get = lambda k: row[col[k]].strip() if k in col and col[k] < len(row) else ""  # noqa: E731
        layer = get("layer").lower()
        side = "bottom" if layer.startswith("b") else "top"
        rot = get("rotation") or "0"
        try:
            rotation = float(rot) % 360.0
        except ValueError:
            raise InputError(f"bad rotation '{rot}' for {get('designator')}")
        parts.append({
            "designator": get("designator"),
            "x": _length_mm(get("x"), default_unit),
            "y": _length_mm(get("y"), default_unit),
            "side": side,
            "rotation": rotation,
            "footprint": get("footprint"),
            "comment": get("comment"),
        })
    return parts
