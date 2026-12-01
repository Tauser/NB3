"""Closed-form PCB calculations.

IPC-2221 conductor current: I = k * dT^0.44 * A^0.725 (A in mil^2, k = 0.048
external, 0.024 internal). Legacy formula; cross-checked against the eda-agent
MCP pcb_calc_track_current_capacity (20 mil, 1 oz, external, 10 C -> 1.464 A).
Results are CALC-class evidence; prefer IPC-2152 data or measurement for
significant currents.
"""
from __future__ import annotations

import math

OZ_TO_MIL = 1.378          # 1 oz/ft^2 copper thickness in mil (35 um)
MM_PER_MIL = 0.0254
RHO_CU_20C = 1.724e-8      # ohm*m, annealed copper
ALPHA_CU = 0.00393         # 1/C


def _k(layer: str) -> float:
    if layer not in ("external", "internal"):
        raise ValueError("layer must be 'external' or 'internal'")
    return 0.048 if layer == "external" else 0.024


def ipc2221_current_a(width_mm: float, copper_oz: float = 1.0, delta_t_c: float = 10.0, layer: str = "external") -> float:
    if width_mm <= 0 or copper_oz <= 0 or delta_t_c <= 0:
        raise ValueError("width, copper and delta T must be positive")
    area_mil2 = (width_mm / MM_PER_MIL) * copper_oz * OZ_TO_MIL
    return _k(layer) * delta_t_c ** 0.44 * area_mil2 ** 0.725


def ipc2221_width_mm(current_a: float, copper_oz: float = 1.0, delta_t_c: float = 10.0, layer: str = "external") -> float:
    if current_a <= 0 or copper_oz <= 0 or delta_t_c <= 0:
        raise ValueError("current, copper and delta T must be positive")
    area_mil2 = (current_a / (_k(layer) * delta_t_c ** 0.44)) ** (1 / 0.725)
    return area_mil2 / (copper_oz * OZ_TO_MIL) * MM_PER_MIL


def copper_resistance_ohm(length_mm: float, width_mm: float, copper_oz: float = 1.0, temp_c: float = 20.0) -> float:
    if length_mm < 0 or width_mm <= 0 or copper_oz <= 0:
        raise ValueError("bad geometry")
    t_m = copper_oz * 35e-6
    rho = RHO_CU_20C * (1 + ALPHA_CU * (temp_c - 20.0))
    return rho * (length_mm / 1000) / ((width_mm / 1000) * t_m)


def via_resistance_ohm(drill_mm: float, board_mm: float = 1.6, plating_um: float = 20.0, temp_c: float = 20.0) -> float:
    """Barrel resistance of a plated via (annulus of plating thickness)."""
    if drill_mm <= 0 or board_mm <= 0 or plating_um <= 0:
        raise ValueError("bad via geometry")
    r_out = drill_mm / 2 / 1000
    r_in = r_out - plating_um * 1e-6
    if r_in <= 0:
        raise ValueError("plating thicker than the hole radius")
    area = math.pi * (r_out ** 2 - r_in ** 2)
    rho = RHO_CU_20C * (1 + ALPHA_CU * (temp_c - 20.0))
    return rho * (board_mm / 1000) / area


def ldo_dissipation_w(vin: float, vout: float, iout: float, iq: float = 0.0) -> float:
    if vin < vout:
        raise ValueError("LDO input below output")
    return (vin - vout) * iout + vin * iq
