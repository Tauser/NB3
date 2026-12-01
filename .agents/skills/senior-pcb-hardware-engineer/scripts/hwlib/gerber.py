"""Minimal Gerber (RS-274X) and Excellon readers for manufacturing checks.

Not a renderer: extracts units, aperture definitions, which apertures are used
for draws (D01) vs flashes (D03), X2 file function, and Excellon tools/hits.
"""
from __future__ import annotations

import os
import re

from .report import InputError

# Altium/Protel default extensions and common KiCad names -> role.
EXT_ROLES = {
    ".gtl": "copper_top", ".gbl": "copper_bottom", ".gto": "silk_top", ".gbo": "silk_bottom",
    ".gts": "mask_top", ".gbs": "mask_bottom", ".gtp": "paste_top", ".gbp": "paste_bottom",
    ".gko": "outline", ".gm1": "outline", ".gml": "outline", ".gm": "outline",
    ".g1": "copper_inner", ".g2": "copper_inner", ".g3": "copper_inner", ".g4": "copper_inner",
    ".gp1": "plane_inner", ".gp2": "plane_inner",
    ".drl": "drill", ".txt": "drill", ".xln": "drill", ".exc": "drill",
}
KICAD_SUFFIX = {
    "-f_cu.gbr": "copper_top", "-b_cu.gbr": "copper_bottom", "-f_silkscreen.gbr": "silk_top",
    "-b_silkscreen.gbr": "silk_bottom", "-f_mask.gbr": "mask_top", "-b_mask.gbr": "mask_bottom",
    "-f_paste.gbr": "paste_top", "-b_paste.gbr": "paste_bottom", "-edge_cuts.gbr": "outline",
    "-pth.drl": "drill", "-npth.drl": "drill",
}
X2_ROLES = {"Copper": None, "Legend": "silk", "Soldermask": "mask", "Paste": "paste", "Profile": "outline"}


def classify(path: str, text: str | None = None) -> str:
    name = os.path.basename(path).lower()
    if text:
        m = re.search(r"%TF\.FileFunction,([^*]+)\*%", text)
        if m:
            parts = m.group(1).split(",")
            kind = parts[0]
            if kind == "Copper":
                side = parts[2] if len(parts) > 2 else ""
                return {"Top": "copper_top", "Bot": "copper_bottom"}.get(side, "copper_inner")
            if kind in X2_ROLES and X2_ROLES[kind]:
                base = X2_ROLES[kind]
                if base == "outline":
                    return "outline"
                side = parts[1] if len(parts) > 1 else ""
                return f"{base}_{'top' if side == 'Top' else 'bottom'}"
    for suf, role in KICAD_SUFFIX.items():
        if name.endswith(suf):
            return role
    m = re.search(r"-in\d+_cu\.gbr$", name)
    if m:
        return "copper_inner"
    ext = os.path.splitext(name)[1]
    if re.fullmatch(r"\.g\d+", ext):
        return "copper_inner"
    return EXT_ROLES.get(ext, "unknown")


def read_gerber(path: str) -> dict:
    text = open(path, encoding="utf-8", errors="replace").read()
    if "%FS" not in text and "%MO" not in text:
        raise InputError(f"{path} does not look like RS-274X Gerber")
    unit = "mm" if "%MOMM*%" in text else ("in" if "%MOIN*%" in text else None)
    if unit is None:
        raise InputError(f"{path}: unit (%MO) not declared")
    scale = 1.0 if unit == "mm" else 25.4
    apertures: dict[str, dict] = {}
    for m in re.finditer(r"%ADD(\d+)([A-Za-z_][\w.]*),?([^*]*)\*%", text):
        code, shape, params = m.group(1), m.group(2), m.group(3)
        nums = [float(p) for p in params.split("X") if p.strip()] if params else []
        size = None
        if shape == "C" and nums:
            size = nums[0] * scale
        elif shape in ("R", "O") and len(nums) >= 2:
            size = min(nums[0], nums[1]) * scale
        apertures[code] = {"shape": shape, "min_dim_mm": size}
    draws, flashes = set(), set()
    current = None
    for tok in re.split(r"\*", text):
        tok = tok.replace("\r", "").replace("\n", "").strip().lstrip("%")
        m = re.fullmatch(r"(?:G54)?D(\d+)", tok)
        if m and int(m.group(1)) >= 10:
            current = m.group(1)
            continue
        if current and re.search(r"D0?1$", tok):
            draws.add(current)
        elif current and re.search(r"D0?3$", tok):
            flashes.add(current)
    return {"path": path, "role": classify(path, text), "unit": unit, "apertures": apertures,
            "draw_apertures": sorted(draws), "flash_apertures": sorted(flashes)}


def read_excellon(path: str) -> dict:
    text = open(path, encoding="utf-8", errors="replace").read()
    if "M48" not in text:
        raise InputError(f"{path} does not look like an Excellon drill file")
    header = text.split("%", 1)[0] if "%" in text else text
    unit = "in" if re.search(r"^\s*INCH", header, re.M) else "mm"
    scale = 25.4 if unit == "in" else 1.0
    tools: dict[str, float] = {}
    for m in re.finditer(r"^T(\d+)(?:F\d+)?(?:S\d+)?C([\d.]+)", header, re.M):
        tools[m.group(1).lstrip("0") or "0"] = float(m.group(2)) * scale
    hits: dict[str, int] = {}
    current = None
    body = text.split("%", 1)[1] if "%" in text else ""
    for line in body.splitlines():
        line = line.strip()
        m = re.fullmatch(r"T(\d+)", line)
        if m:
            current = m.group(1).lstrip("0") or "0"
            continue
        if current and line.startswith(("X", "Y")):
            hits[current] = hits.get(current, 0) + 1
    plated = None
    low = text.lower()
    if "non_plated" in low or "npth" in os.path.basename(path).lower() or "non-plated" in low:
        plated = False
    elif "plated" in low or "-pth" in os.path.basename(path).lower():
        plated = True
    return {"path": path, "unit": unit, "tools": tools, "hits": hits, "plated": plated}
