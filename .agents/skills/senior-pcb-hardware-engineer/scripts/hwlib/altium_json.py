"""eda-agent (Altium MCP) replies -> neutral board schema (mm).

Input: one JSON "capture bundle" holding the saved replies of
  components  <- pcb_get_components
  pads        <- pcb_get_pad_properties   (every pad, with component and net)
  copper      <- pcb_get_copper(kinds="track,arc,via")   (all pages merged)
  outline     <- pcb_get_board_outline     (optional)
Each value may be the full tool envelope ({"tool":..,"result":{..}}) or just
its "result". Units are read from each reply: components, pads and outline
use the reply's "length_units" (mil or mm); copper uses internal coords
divided by "coord_per_mil" / "coord_per_mm". Never assume the session unit:
the same session answered positions in mm and took inputs in mil
(see references/altium-automation.md, "Armadilhas de unidade").

Extra neutral keys (optional, ignored by older scripts):
  component: "bbox" {min_x,min_y,max_x,max_y} without designator/comment text
  pad: "w","h" (top copper size), "layer", "smd", "hole", "shape"
"""
from __future__ import annotations

import math

from .report import InputError

MM_PER_MIL = 0.0254
COPPER_LAYER_PREFIXES = ("TopLayer", "BottomLayer", "MidLayer", "MultiLayer")


def _result(obj, key: str):
    if obj is None:
        return None
    if not isinstance(obj, dict):
        raise InputError(f"{key}: expected an object")
    if "result" in obj and isinstance(obj["result"], dict):
        obj = obj["result"]
    if "error" in obj and len(obj) <= 2:
        raise InputError(f"{key}: the saved reply is an error: {obj['error']}")
    return obj


def _scale(reply: dict, key: str) -> float:
    # Some replies come without length_units even in an mm session, so there is
    # no safe default: the caller states the unit after checking the magnitude.
    unit = str(reply.get("length_units") or "").lower()
    if not unit:
        raise InputError(f"{key}: the reply has no length_units; check the magnitude and add it "
                         "to the saved reply, or capture with capture_board.py")
    if unit == "mil":
        return MM_PER_MIL
    if unit == "mm":
        return 1.0
    raise InputError(f"{key}: unknown length_units {unit!r}")


def _copper_scale(reply: dict) -> float:
    if reply.get("coord_per_mm"):
        return 1.0 / float(reply["coord_per_mm"])
    if reply.get("coord_per_mil"):
        return MM_PER_MIL / float(reply["coord_per_mil"])
    raise InputError("copper: reply has neither coord_per_mil nor coord_per_mm")


def side_of(layer: str) -> str:
    return "bottom" if (layer or "").lower().startswith("bottom") else "top"


def is_copper_layer(layer: str) -> bool:
    return any((layer or "").startswith(p) for p in COPPER_LAYER_PREFIXES)


def convert(bundle: dict) -> dict:
    if not isinstance(bundle, dict):
        raise InputError("bundle must be a JSON object")
    comps_r = _result(bundle.get("components"), "components")
    pads_r = _result(bundle.get("pads"), "pads")
    if comps_r is None or pads_r is None:
        raise InputError("bundle needs at least 'components' and 'pads'")
    cs, ps = _scale(comps_r, "components"), _scale(pads_r, "pads")
    if pads_r.get("more"):
        raise InputError("pads: the reply is one page of several (more=true)")
    if len(pads_r.get("pads", [])) == 500:
        raise InputError("pads: exactly 500 pads, the silent cap of pcb_get_pad_properties; "
                         "capture with capture_board.py or rows_read")

    components: dict[str, dict] = {}
    for c in comps_r.get("components", []):
        ref = c.get("designator")
        if not ref:
            continue
        bb = c.get("bbox_no_name_comment") or c.get("bbox")
        components[ref] = {
            "designator": ref,
            "x": float(c["x"]) * cs, "y": float(c["y"]) * cs,
            "rotation": float(c.get("rotation", 0)) % 360,
            "side": side_of(c.get("layer", "")),
            "footprint": c.get("footprint", ""),
            "value": c.get("comment", ""),
            "pads": [],
        }
        if bb:
            components[ref]["bbox"] = {"min_x": bb["x1"] * cs, "min_y": bb["y1"] * cs,
                                       "max_x": bb["x2"] * cs, "max_y": bb["y2"] * cs}
    for p in pads_r.get("pads", []):
        ref = p.get("component", "")
        if ref not in components:
            continue  # free pads (fiducials, test pads without component) are skipped
        components[ref]["pads"].append({
            "number": str(p.get("name", "")), "net": p.get("net", "") or "",
            "x": float(p["x"]) * ps, "y": float(p["y"]) * ps,
            "w": float(p.get("top_x_size", 0)) * ps, "h": float(p.get("top_y_size", 0)) * ps,
            "rotation": float(p.get("rotation", 0)),
            "layer": p.get("layer", ""), "smd": bool(p.get("is_smd", p.get("hole_size", 0) == 0)),
            "hole": float(p.get("hole_size", 0)) * ps, "shape": p.get("shape", ""),
        })

    tracks, arcs, vias = [], [], []
    cop_r = _result(bundle.get("copper"), "copper")
    if cop_r is not None and cop_r.get("more"):
        raise InputError("copper: not every page was merged (more=true)")
    if cop_r is not None:
        k = _copper_scale(cop_r)
        for o in cop_r.get("copper", []):
            kind, v, layer = o.get("k"), o.get("v", []), o.get("layer", "")
            if o.get("comp") or o.get("keepout"):
                continue  # footprint primitives and keep-outs are not routed copper
            if kind == "track" and is_copper_layer(layer):
                tracks.append({"net": o.get("net", ""), "layer": layer,
                               "x1": v[0] * k, "y1": v[1] * k, "x2": v[2] * k, "y2": v[3] * k,
                               "width": v[4] * k, "in_polygon": bool(o.get("in_polygon"))})
            elif kind == "arc" and is_copper_layer(layer):
                cx, cy, r, a1, a2, w = (x * k if i < 3 or i == 5 else x for i, x in enumerate(v))
                pt = lambda a: [cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))]  # noqa: E731
                span = (a2 - a1) % 360 or 360
                arcs.append({"net": o.get("net", ""), "layer": layer, "start": pt(a1),
                             "mid": pt(a1 + span / 2), "end": pt(a1 + span), "width": w})
            elif kind == "via":
                vias.append({"net": o.get("net", ""), "x": v[0] * k, "y": v[1] * k,
                             "diameter": v[2] * k, "drill": v[3] * k,
                             "layers": [o.get("low", "TopLayer"), o.get("high", "BottomLayer")],
                             "tented": list(o.get("tent", [])) if o.get("tent") is not None else None})

    outline = None
    out_r = _result(bundle.get("outline"), "outline")
    if out_r is not None:
        s = _scale(out_r, "outline")
        br = out_r.get("bounding_rect")
        if br:
            outline = {"min_x": br["left"] * s, "min_y": br["bottom"] * s,
                       "max_x": br["right"] * s, "max_y": br["top"] * s}
        pts = [(p["x"] * s, p["y"] * s) for p in out_r.get("vertices", [])]
        if pts and outline is not None:
            outline["polygon"] = pts

    return {"units": "mm", "source": "eda-agent", "outline": outline,
            "components": list(components.values()), "tracks": tracks, "arcs": arcs, "vias": vias}
