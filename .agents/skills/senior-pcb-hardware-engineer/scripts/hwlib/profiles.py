"""Load fabricator and design-class profiles and compute effective targets."""
from __future__ import annotations

import json
import os

from .report import InputError

PROFILE_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "profiles")

LENGTH_KEYS = (
    "min_track_mm", "min_space_mm", "min_via_drill_mm", "min_via_pad_mm", "min_pth_drill_mm",
    "min_npth_drill_mm", "min_annular_ring_mm", "hole_to_hole_mm", "copper_to_edge_routed_mm",
    "copper_to_edge_vcut_mm", "min_mask_dam_mm", "min_silk_line_mm", "min_silk_height_mm",
)


def load(name_or_path: str) -> dict:
    path = name_or_path if name_or_path.endswith(".json") else os.path.join(PROFILE_DIR, name_or_path + ".json")
    if not os.path.isfile(path):
        raise InputError(f"profile not found: {name_or_path}")
    try:
        with open(path, encoding="utf-8") as fh:
            return json.load(fh)
    except json.JSONDecodeError as exc:
        raise InputError(f"profile {path} is not valid JSON: {exc}")


def fab_limits(profile: dict, layers: int) -> dict:
    limits = dict(profile.get("fab_limits", {}).get("default", {}))
    if layers >= 4:
        limits.update(profile.get("fab_limits", {}).get("multilayer", {}))
    return limits


def effective(fab: dict, design_class: dict | None, layers: int) -> tuple[dict, dict, list[str]]:
    """Return (limits, targets, problems). Class targets override fab targets;
    a target below the fab limit is a configuration problem."""
    if fab.get("kind") != "fabricator":
        raise InputError(f"profile {fab.get('id')} is not a fabricator profile")
    limits = fab_limits(fab, layers)
    targets = dict(fab.get("design_targets", {}))
    if design_class:
        if design_class.get("kind") != "design-class":
            raise InputError(f"profile {design_class.get('id')} is not a design-class profile")
        targets.update(design_class.get("design_targets", {}))
    problems = []
    for key, target in targets.items():
        lim = limits.get(key)
        if lim is not None and target is not None and target < lim:
            problems.append(f"{key}: target {target} below fab limit {lim}")
    return limits, targets, problems
