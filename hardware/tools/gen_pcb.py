"""Generate the NB3 PCBs (footprints, outline, rules, placement) from the schematics.

Run with KiCad's Python (it ships pcbnew):
    "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware/tools/gen_pcb.py
Routing is a separate step (route_pcb.py), so placement can be re-run without
losing a hand-tuned route only if route_pcb.py is run again afterwards.

Board coordinates: X = model X (width), Y = -model Z (front of the robot is -Y),
origin at the board centre. The page origin is offset by ORIGIN.
"""
import json
import os
import subprocess
import sys

import numpy as np
import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kicad_sym import find, first, parse, unq  # noqa: E402

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KICAD = r"C:\Program Files\KiCad\9.0"
KICAD_CLI = os.path.join(KICAD, "bin", "kicad-cli.exe")
KICAD_FP = os.path.join(KICAD, "share", "kicad", "footprints")
KICAD_3D = os.path.join(KICAD, "share", "kicad", "3dmodels")
NB3_PRETTY = os.path.join(HW, "lib", "NB3.pretty")
ORIGIN = (100.0, 100.0)

mm = pcbnew.FromMM


def pt(x, y):
    return pcbnew.VECTOR2I(mm(ORIGIN[0] + x), mm(ORIGIN[1] + y))


# ------------------------------------------------------------- NB3 footprints
def devkit_footprint():
    """Waveshare ESP32-S3-DEV-KIT on two 1x22 female headers, antenna end at -Y.

    Header rows 22.86 mm apart (DevKitC-1 pattern) and board 25.4 x 63.3 mm:
    both still to be measured on the real board before ordering.
    """
    left = ["3V3", "3V3", "RST", "IO4", "IO5", "IO6", "IO7", "IO15", "IO16", "IO17", "IO18", "IO8", "IO3",
            "IO46", "IO9", "IO10", "IO11", "IO12", "IO13", "IO14", "5V0", "GND"]
    right = ["GND", "IO43", "IO44", "IO1", "IO2", "IO42", "IO41", "IO40", "IO39", "IO38", "IO37", "IO36",
             "IO35", "IO0", "IO45", "IO48", "IO47", "IO21", "IO20", "IO19", "GND", "GND"]
    hx, y0, p = 11.43, -26.67, 2.54
    bw, bl = 12.7, 31.65
    lines = ['(footprint "Waveshare_ESP32-S3-DEV-KIT"', '  (version 20241229)', '  (generator "nb3_gen_pcb")',
             '  (layer "F.Cu")',
             '  (descr "Waveshare ESP32-S3-DEV-KIT N32R16V on 2x 1x22 2.54 mm female headers, antenna at -Y")',
             '  (attr through_hole)',
             f'  (property "Reference" "REF**" (at 0 {-bl - 1.5} 0) (layer "F.SilkS") '
             '(effects (font (size 1 1) (thickness 0.15))))',
             f'  (property "Value" "ESP32-S3-DEV-KIT" (at 0 {bl + 1.5} 0) (layer "F.Fab") '
             '(effects (font (size 1 1) (thickness 0.15))))']

    def rect(layer, x0, y0_, x1, y1, w):
        lines.append(f'  (fp_rect (start {x0} {y0_}) (end {x1} {y1}) (stroke (width {w}) (type solid)) '
                     f'(fill no) (layer "{layer}"))')

    def text(layer, s, x, y):
        lines.append(f'  (fp_text user "{s}" (at {x} {y} 0) (layer "{layer}") '
                     '(effects (font (size 1 1) (thickness 0.15))))')

    rect("F.Fab", -bw, -bl, bw, bl, 0.1)
    rect("F.SilkS", -bw - 0.15, -bl - 0.15, bw + 0.15, bl + 0.15, 0.12)
    # Courtyard only around the header rows: low parts may sit under the DevKit.
    for x in (-hx, hx):
        rect("F.CrtYd", x - 1.6, y0 - 1.6, x + 1.6, -y0 + 1.6, 0.05)
    rect("F.Fab", -6, bl - 1, 6, bl + 1.5, 0.1)  # USB-C end
    text("F.SilkS", "ANTENA", 0, -bl + 3)
    text("F.SilkS", "USB", 0, bl - 3)
    for side, names, x, first_num in (("L", left, -hx, 1), ("R", right, hx, 23)):
        for i, name in enumerate(names):
            shape = "rect" if i == 0 and side == "L" else "circle"
            lines.append(f'  (pad "{first_num + i}" thru_hole {shape} (at {x} {y0 + i * p:.2f}) (size 1.7 1.7) '
                         '(drill 1.0) (layers "*.Cu" "*.Mask"))')
    # Under the module antenna: no pour or vias on any layer and no tracks on the outer layers.
    # Thin slow signals may still cross on In2; the plane above them is cut out there too.
    ax, ay0, ay1 = hx - 1.6, -bl, -23.5
    poly = f'(polygon (pts (xy {-ax} {ay0}) (xy {ax} {ay0}) (xy {ax} {ay1}) (xy {-ax} {ay1})))'
    for layers, tracks in (('"*.Cu"', "allowed"), ('"F.Cu" "B.Cu"', "not_allowed")):
        lines.append(f'  (zone (net 0) (net_name "") (layers {layers}) (name "antena") (hatch edge 0.5) '
                     '(connect_pads (clearance 0)) (min_thickness 0.25) '
                     f'(keepout (tracks {tracks}) (vias not_allowed) (pads allowed) (copperpour not_allowed) '
                     '(footprints allowed)) (fill (thermal_gap 0.5) (thermal_bridge_width 0.5)) '
                     f'{poly})')
    lines.append(")")
    os.makedirs(NB3_PRETTY, exist_ok=True)
    with open(os.path.join(NB3_PRETTY, "Waveshare_ESP32-S3-DEV-KIT.kicad_mod"), "w", encoding="utf-8",
              newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def ltr553_footprint():
    """Lite-On LTR-553ALS-WA, 2.36 x 3.94 x 1.35 mm chip LED package, top view.

    Land pattern from the datasheet: 0.60 x 0.72 mm pads, columns 0.80 mm apart, rows 0.25 mm
    apart. Pins 4..1 run down the left side and 5..8 down the right; the emitter sits at the
    pin 4/5 end and the receiver at the pin 1/8 end, both facing up through the window.
    """
    lines = ['(footprint "LiteOn_LTR-553ALS-WA"', '  (version 20241229)', '  (generator "nb3_gen_pcb")',
             '  (layer "F.Cu")', '  (descr "Lite-On LTR-553ALS-WA ambient light and proximity sensor, 8-pin chip LED")',
             '  (attr smd)',
             '  (property "Reference" "REF**" (at 0 -3 0) (layer "F.SilkS") '
             '(effects (font (size 0.8 0.8) (thickness 0.12))))',
             '  (property "Value" "LTR-553ALS-WA" (at 0 3 0) (layer "F.Fab") '
             '(effects (font (size 0.8 0.8) (thickness 0.12))))']
    bw, bh = 1.18, 1.97
    lines.append(f'  (fp_rect (start {-bw} {-bh}) (end {bw} {bh}) (stroke (width 0.1) (type solid)) (fill no) '
                 '(layer "F.Fab"))')
    lines.append(f'  (fp_rect (start -1.43 -2.22) (end 1.43 2.22) (stroke (width 0.05) (type solid)) (fill no) '
                 '(layer "F.CrtYd"))')
    for x in (-bw - 0.12, bw + 0.12):
        lines.append(f'  (fp_line (start {x} -0.9) (end {x} 0.9) (stroke (width 0.12) (type solid)) '
                     '(layer "F.SilkS"))')
    lines.append(f'  (fp_circle (center {-bw - 0.35} {bh + 0.1}) (end {-bw - 0.25} {bh + 0.1}) '
                 '(stroke (width 0.2) (type solid)) (fill yes) (layer "F.SilkS"))')
    lines.append('  (fp_circle (center 0 -1.2) (end 0.49 -1.2) (stroke (width 0.1) (type solid)) (fill no) '
                 '(layer "F.Fab"))')
    lines.append('  (fp_circle (center 0 1.2) (end 0.5 1.2) (stroke (width 0.1) (type solid)) (fill no) '
                 '(layer "F.Fab"))')
    rows = (-1.455, -0.485, 0.485, 1.455)
    for i, y in enumerate(rows):
        for num, x in ((4 - i, -0.7), (5 + i, 0.7)):
            lines.append(f'  (pad "{num}" smd rect (at {x} {y}) (size 0.6 0.72) '
                         '(layers "F.Cu" "F.Paste" "F.Mask"))')
    lines.append(")")
    with open(os.path.join(NB3_PRETTY, "LiteOn_LTR-553ALS-WA.kicad_mod"), "w", encoding="utf-8",
              newline="\n") as f:
        f.write("\n".join(lines) + "\n")


# ------------------------------------------------------------------ netlist
def read_netlist(sch):
    out = sch[:-len(".kicad_sch")] + ".net"
    subprocess.run([KICAD_CLI, "sch", "export", "netlist", "--format", "kicadsexpr", "-o", out, sch],
                   check=True, capture_output=True)
    net = parse(open(out, encoding="utf-8").read())[0]
    os.remove(out)
    comps = {}
    for c in find(first(net, "components"), "comp"):
        comps[unq(first(c, "ref")[1])] = (unq(first(c, "value")[1]), unq(first(c, "footprint")[1]))
    pads = {}
    for n in find(first(net, "nets"), "net"):
        name = unq(first(n, "name")[1]).lstrip("/")
        for node in find(n, "node"):
            pads[(unq(first(node, "ref")[1]), unq(first(node, "pin")[1]))] = name
    return comps, pads


# ---------------------------------------------------------------- board spec
# Net classes: (name, track, clearance, via_dia, via_drill, nets). Freerouting cannot neck a track
# down, so a class stays narrow when any fine-pitch pin sits on one of its nets (INA226 on VM,
# BMM150 and the QFNs on +3V3 and GND); the servo current path gets copper pours by hand.
CLASSES_MB = [
    ("Corrente", 0.8, 0.2, 0.9, 0.5, ["VBUS_IN", "VM_SRC"]),
    ("Energia", 0.4, 0.15, 0.7, 0.35, ["VBUS", "BAT", "BOOST_SW", "BOOST_OUT", "SYS", "SPK_P", "SPK_N", "BB_L1", "BB_L2",
                                       "VM", "VM_SENSE", "VM_SW"]),
]
CLASSES_HEAD = [
    ("Energia", 0.4, 0.15, 0.7, 0.35, ["VSYS", "VIN_HEAD", "BB_L1", "BB_L2", "P5V_SW", "P5V_BOOST",
                                       "PORT_5V"]),
]
CLASSES_PORT = [("Corrente", 1.2, 0.2, 0.9, 0.5, ["VBUS_IN"]), ("Energia", 0.4, 0.15, 0.7, 0.35, ["GND"])]

# Fixed parts, ref: (x, y, rotation) of the courtyard centre in board coordinates (mm). The
# buck-boost inductor is fixed beside its IC with pin 1 by L1 and pin 2 by L2, or the two
# switch nodes cross. Edge
# connectors and ICs are fixed here; every other part is packed next to the copper it connects
# to (see pack_loose), and ANCHOR_* pins a part that only touches power nets to its IC.
PLACE_MB = {
    # front edge: distance sensors and servos
    "J13": (-29.0, -30.7, 0), "J12": (-14.5, -30.7, 0), "J14": (0.0, -30.7, 0),
    "J3": (13.0, -30.5, 0), "J4": (25.0, -30.5, 0),
    # right edge, between the mounting holes
    "J10": (33.2, -19.0, 90), "J5": (34.2, 16.0, 0),
    # left edge above the front-left hole: body touch areas and their controller
    "J11": (-33.2, -19.5, 90),
    # rear edge: port board, battery, neck, speaker, LEDs
    "J1": (-27.5, 27.1, 0), "J2": (-15.5, 27.1, 0), "J15": (2.0, 27.1, 0), "J7": (19.0, 27.4, 0),
    "J8": (28.5, 27.4, 0),
    # power: charger and gauge by the input, 3V3 buck-boost, servo boost in the middle
    "U1": (-26.0, 16.0, 0), "U2": (-12.0, 17.0, 0), "U3": (-26.0, -4.0, 0), "L1": (-30.3, -4.0, 90),
    "U4": (-9.0, 4.0, 0), "L2": (1.5, 4.0, 0),
    # servo power switch, current monitor, bus buffers, fault latch, watchdog
    "Q1": (10.0, -12.0, 0), "C22": (0.0, -18.5, 0), "U12": (19.0, -12.0, 0),
    "U5": (15.0, -22.5, 0), "U6": (21.0, -22.5, 0), "U13": (11.0, -3.0, 0), "U14": (17.0, -3.0, 0),
    # base MCU, body touch, amplifier, LED buffer
    "U8": (19.0, 7.0, 0), "U9": (-24.0, -19.0, 0), "U10": (17.0, 19.0, 0), "U11": (27.5, 19.5, 0),
}
ANCHOR_MB = {
    "C1": "F1", "C2": "U1", "C3": "U1", "C4": "U1", "C5": "U1", "C6": "U2", "C7": "U3", "C8": "U3",
    "C9": "U3", "C10": "U3", "C16": "L2", "C17": "L2", "C18": "U4", "C19": "U4", "C20": "U4",
    "C21": "U4", "C23": "Q1", "C24": "U12", "C25": "U5", "C26": "U6", "C27": "U8", "C28": "U9",
    "C30": "U8", "C32": "U10", "C33": "U10", "C34": "U11", "C35": "U12", "C36": "U13", "C37": "U14",
    "TP2": "U1", "TP3": "J2", "TP4": "U3", "TP6": "C22", "TP10": "U2", "D1": "F1", "F1": "J1",
    "TP1": "F1",
}
HOLES_MB = [(-33.5, -9.0), (33.5, -9.0), (-33.5, 7.5), (33.5, 7.5)]
EP_VIAS_MB = {"U3": [(0, 0)], "U1": [(0, 0)], "U10": [(0, 0)], "U4": [(0, 0), (0, -1.3), (0, 1.3)],
              "U2": [(0, 0)]}

# Head: the module antenna hangs past the top edge (Espressif's preferred placement), so U3 is
# placed by its origin and blocks only its body. Board size waits for the head shell and screen.
PLACE_HEAD = {
    "U3": (-19.0, -20.25, 0),
    # top edge: camera flex, light/proximity sensor; screen header below them
    "J3": (2.0, -22.5, 0), "U9": (17.0, -24.5, 0), "J4": (18.5, -15.5, 90),
    # left edge: USB-C, left mic; right edge: right mic, microSD
    "J2": (-29.0, -1.0, 270), "J6": (-30.7, 11.0, 90), "J7": (30.7, -14.0, 90), "J5": (27.0, -0.5, 90),
    # bottom edge: ports C, B, neck, A
    "J10": (-23.6, 23.7, 0), "J9": (-12.0, 23.7, 0), "J1": (5.75, 23.65, 0), "J8": (23.5, 23.7, 0),
    # buttons under the module, ESD by the USB-C
    "SW1": (-16.5, -1.0, 90), "SW2": (-9.9, -1.0, 90), "U1": (-21.5, 5.5, 0),
    # power: buck-boost above the neck, port 5 V boost and switch above the ports
    "U2": (6.0, 13.0, 0), "L1": (1.3, 13.0, 90), "U11": (-16.0, 13.0, 0), "U12": (-6.0, 15.5, 0),
    "U13": (-12.0, 18.5, 0), "U14": (-24.0, 18.5, 0),
    # expander, camera clock and LDOs, sensors, RTC
    "U4": (2.0, -9.0, 0), "X1": (-6.0, -15.0, 0), "U5": (7.0, -15.5, 0), "U6": (7.0, -12.0, 0),
    "U7": (13.0, 3.0, 0), "U8": (18.0, 6.5, 0), "U10": (1.0, 4.0, 0), "Y1": (1.0, 8.5, 0),
}
ANCHOR_HEAD = {
    "C1": "U1", "C2": "U2", "C3": "U2", "C4": "U2", "C5": "U2", "C6": "U3", "C7": "U3", "C9": "U4",
    "C10": "U5", "C13": "U6", "C16": "J3", "C17": "J4", "C18": "J5", "C19": "X1", "C20": "U7",
    "C21": "U8", "C22": "U9", "C23": "U9", "C24": "U10", "C25": "U11", "C26": "U12", "C27": "U12",
    "TP2": "U2", "TP3": "U2", "TP1": "U2", "R1": "U4", "R2": "U4", "D1": "U2", "D2": "U2",
    "R6": "SW1", "C8": "SW1", "R7": "SW2", "TP4": "SW1", "TP5": "SW2", "R10": "J4", "R12": "J4",
    "R13": "J5", "R14": "J5", "R15": "J5", "R16": "J5", "R8": "J3", "R9": "J3", "R20": "U9", "R21": "U10",
    "R24": "U12", "TP6": "U12", "TP7": "U12",
}
HOLES_HEAD = [(-31.8, -24.3), (31.8, -24.3), (-31.8, 24.3), (31.8, 24.3)]  # M2: the M2.5 ring hits the ports
EP_VIAS_HEAD = {"U2": [(0, 0)], "U4": [(0, 0)]}
BLOCK_HEAD = {"U3": (-9.75, -6.75, 9.75, 13.45)}  # module body relative to its origin
# The BMM150 (0.4 mm pitch WLCSP) escapes with 0.1 mm tracks and 0.45/0.2 mm vias, inside JLCPCB's
# multilayer limits (0.09 mm track/space) but below the board-wide rules, so only there.
FINE_HEAD = [("bmm150", "U8", 2.5)]
DRU_FINE = """(version 1)
(rule "escape fino"
  (condition "{cond}")
  (constraint track_width (min 0.1mm))
  (constraint clearance (min 0.1mm))
  (constraint annular_width (min 0.1mm))
  (constraint hole_to_hole (min 0.2mm))
  (constraint hole_clearance (min 0.15mm)))
"""

PLACE_PORT = {"J1": (0.0, 5.0, 0), "J4": (0.0, -6.0, 0)}
ANCHOR_PORT = {"R1": "J1", "R2": "J1"}
HOLES_PORT = [(-12.0, -6.0), (12.0, -6.0)]

BOARDS = {
    # 4 layers: F.Cu / In1 GND plane / In2 routing / B.Cu.
    "placa-mae": dict(layers=4, ep_vias=EP_VIAS_MB, outline=(-36.5, -34.0, 36.5, 31.0), radius=2.0,
                      place=PLACE_MB, anchor=ANCHOR_MB, holes=HOLES_MB, classes=CLASSES_MB,
                      extra={("J15", "MP"): "GND"},
                      label="NoiseBot v3 base v0.3", label_at=(-20.0, -24.0)),
    "placa-cabeca": dict(layers=4, ep_vias=EP_VIAS_HEAD, outline=(-34.0, -27.0, 34.0, 27.0), radius=2.0,
                         place=PLACE_HEAD, anchor=ANCHOR_HEAD, block=BLOCK_HEAD, holes=HOLES_HEAD,
                         hole="MountingHole:MountingHole_2.2mm_M2", fine=FINE_HEAD, classes=CLASSES_HEAD, extra={("J1", "MP"): "GND", ("J3", "MP"): "GND", ("J5", "11"): "GND"}, label="NoiseBot v3 cabeca v0.2",
                         label_at=(20.0, 12.0)),
    "placa-portas": dict(layers=2, outline=(-15.0, -10.5, 15.0, 10.5), radius=1.5, place=PLACE_PORT,
                         anchor=ANCHOR_PORT, holes=HOLES_PORT, classes=CLASSES_PORT, extra={},
                         label="NB3 portas v0.2", label_at=(0.0, -1.0)),
}


# ------------------------------------------------------------------ builders
def load_fp(fpid):
    lib, name = fpid.split(":")
    path = NB3_PRETTY if lib == "NB3" else os.path.join(KICAD_FP, lib + ".pretty")
    fp = pcbnew.FootprintLoad(path, name)
    if fp is None:
        raise SystemExit(f"footprint not found: {fpid}")
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    point_box_model(fp)
    return fp


def point_box_model(fp):
    """Use the envelope box from box_models.py when the KiCad library has no 3D model."""
    models = list(fp.Models())
    fn = os.path.basename(models[0].m_Filename) if models else fp.GetFPID().GetLibItemName().wx_str() + ".step"
    if not os.path.exists(os.path.join(HW, "lib", "3dshapes", fn)):
        return
    if models and os.path.exists(models[0].m_Filename.replace("${KICAD9_3DMODEL_DIR}", KICAD_3D)):
        return
    m = models[0] if models else pcbnew.FP_3DMODEL()
    m.m_Filename = "${KIPRJMOD}/../lib/3dshapes/" + fn
    if models:
        fp.Models().clear()
    fp.Models().push_back(m)


def place_centered(fp, x, y, rot):
    fp.SetPosition(pt(0, 0))
    fp.SetOrientationDegrees(rot)
    crt = fp.GetCourtyard(pcbnew.F_CrtYd)
    bb = crt.BBox() if crt.OutlineCount() else fp.GetBoundingBox(False)
    c = bb.GetCenter()
    target = pt(x, y)
    fp.SetPosition(pcbnew.VECTOR2I(target.x - (c.x - pt(0, 0).x), target.y - (c.y - pt(0, 0).y)))


def add_outline(board, x0, y0, x1, y1, r):
    def seg(a, b):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pt(*a))
        s.SetEnd(pt(*b))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)

    def arc(c, start, mid, end):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_ARC)
        s.SetArcGeometry(pt(*start), pt(*mid), pt(*end))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)

    k = r * (1 - 0.70710678)
    seg((x0 + r, y0), (x1 - r, y0))
    seg((x1, y0 + r), (x1, y1 - r))
    seg((x1 - r, y1), (x0 + r, y1))
    seg((x0, y1 - r), (x0, y0 + r))
    arc(None, (x1 - r, y0), (x1 - k, y0 + k), (x1, y0 + r))
    arc(None, (x1, y1 - r), (x1 - k, y1 - k), (x1 - r, y1))
    arc(None, (x0 + r, y1), (x0 + k, y1 - k), (x0, y1 - r))
    arc(None, (x0, y0 + r), (x0 + k, y0 + k), (x0 + r, y0))


def add_gnd_zones(board, gnd, x0, y0, x1, y1, layers=2):
    # On 4 layers the top stays for SMD routing only (a pour there breaks into islands);
    # ground is the inner plane plus the bottom pour.
    copper = [pcbnew.B_Cu, pcbnew.In1_Cu] if layers == 4 else [pcbnew.F_Cu, pcbnew.B_Cu]
    for layer in copper:
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetZoneName("GND")
        z.SetLocalClearance(mm(0.3))
        z.SetMinThickness(mm(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)  # thermal spokes starved between dense pins
        z.SetThermalReliefGap(mm(0.4))
        z.SetThermalReliefSpokeWidth(mm(0.5))
        z.SetAssignedPriority(0)
        ol = z.Outline()
        ol.NewOutline()
        for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
            ol.Append(pt(x, y))
        board.Add(z)


def silk_tidy(fp, ref):
    """Connectors keep reference + name on the silk; everything else only on F.Fab."""
    for t in (fp.Reference(), fp.Value()):
        t.SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
        t.SetTextThickness(mm(0.12))
    if ref.startswith("J"):
        fp.Value().SetLayer(pcbnew.F_SilkS)
    else:
        fp.Reference().SetLayer(pcbnew.F_Fab)


def add_edge_keepout(board, x0, y0, x1, y1, w=0.6):
    """Strips along the edge: Freerouting ignores the copper-to-edge clearance otherwise."""
    for a, b, c, d in ((x0, y0, x1, y0 + w), (x0, y1 - w, x1, y1), (x0, y0, x0 + w, y1), (x1 - w, y0, x1, y1)):
        z = pcbnew.ZONE(board)
        z.SetIsRuleArea(True)
        z.SetDoNotAllowTracks(True)
        z.SetDoNotAllowVias(True)
        z.SetDoNotAllowPads(False)
        z.SetDoNotAllowCopperPour(False)
        z.SetDoNotAllowFootprints(False)
        z.SetLayerSet(pcbnew.LSET.AllCuMask())
        z.SetZoneName("borda")
        ol = z.Outline()
        ol.NewOutline()
        for x, y in ((a, b), (c, b), (c, d), (a, d)):
            ol.Append(pt(x, y))
        board.Add(z)


def write_project(folder, name, classes, layers=2):
    pro_path = os.path.join(folder, f"{name}.kicad_pro")
    pro = json.load(open(pro_path, encoding="utf-8")) if os.path.exists(pro_path) else {}
    pro.setdefault("meta", {"filename": f"{name}.kicad_pro", "version": 3})
    # JLCPCB capabilities with margin; 4-layer boards take the module's 0.2 mm thermal vias.
    pro["board"] = {"design_settings": {
        "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.2},
        "rules": {"min_clearance": 0.15, "min_track_width": 0.15, "min_via_annular_width": 0.13,
                  "min_via_diameter": 0.45,
                  "min_through_hole_diameter": 0.2 if layers == 4 else 0.3, "min_hole_to_hole": 0.25,
                  "min_hole_clearance": 0.25, "min_copper_edge_clearance": 0.3, "min_silk_clearance": 0.0,
                  "min_text_height": 0.8, "min_text_thickness": 0.12},
        "track_widths": [0.0, 0.2, 0.3, 0.5, 0.8, 1.2, 2.0],
        "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.6, "drill": 0.3},
                           {"diameter": 0.9, "drill": 0.5}]}}
    cls = [{"name": "Default", "track_width": 0.2, "clearance": 0.15, "via_diameter": 0.6, "via_drill": 0.3,
            "diff_pair_width": 0.2, "diff_pair_gap": 0.25, "microvia_diameter": 0.3, "microvia_drill": 0.1,
            "wire_width": 6, "bus_width": 12, "line_style": 0, "pcb_color": "rgba(0, 0, 0, 0.000)",
            "schematic_color": "rgba(0, 0, 0, 0.000)", "priority": 2147483647}]
    patterns = []
    for i, (cname, tw, cl, vd, vdr, nets) in enumerate(classes):
        cls.append({"name": cname, "track_width": tw, "clearance": cl, "via_diameter": vd, "via_drill": vdr,
                    "diff_pair_width": 0.2, "diff_pair_gap": 0.25, "microvia_diameter": 0.3, "microvia_drill": 0.1,
                    "wire_width": 6, "bus_width": 12, "line_style": 0, "pcb_color": "rgba(0, 0, 0, 0.000)",
                    "schematic_color": "rgba(0, 0, 0, 0.000)", "priority": i})
        patterns += [{"netclass": cname, "pattern": n} for n in nets]
    pro["net_settings"] = {"classes": cls, "meta": {"version": 4}, "netclass_patterns": patterns,
                           "netclass_assignments": None}
    with open(pro_path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(pro, f, indent=2)
    with open(os.path.join(folder, "fp-lib-table"), "w", encoding="utf-8", newline="\n") as f:
        f.write('(fp_lib_table\n  (version 7)\n  (lib (name "NB3")(type "KiCad")(uri "${KIPRJMOD}/../lib/NB3.pretty")'
                '(options "")(descr "NB3"))\n)\n')


def pad_center(fp, num):
    pads = [p for p in fp.Pads() if p.GetNumber() == num]
    if num and len(pads) > 1:  # exposed pad split into paste windows: use the footprint centre of them
        xs = [p.GetPosition().x for p in pads]
        ys = [p.GetPosition().y for p in pads]
        return pcbnew.VECTOR2I((min(xs) + max(xs)) // 2, (min(ys) + max(ys)) // 2), pads[0]
    return pads[0].GetPosition(), pads[0]


def add_fixed_copper(board, spec):
    for ref, pins, ep in spec.get("stubs", []):
        fp = board.FindFootprintByReference(ref)
        end, ep_pad = pad_center(fp, ep)
        for num in pins:
            start, pad = pad_center(fp, num)
            t = pcbnew.PCB_TRACK(board)
            t.SetStart(start)
            t.SetEnd(pcbnew.VECTOR2I(end.x if start.y == end.y or abs(start.y - end.y) < abs(start.x - end.x)
                                     else start.x, end.y if abs(start.y - end.y) >= abs(start.x - end.x) else start.y))
            t.SetWidth(mm(0.25))
            t.SetLayer(pcbnew.F_Cu)
            t.SetNet(pad.GetNet())
            t.SetLocked(True)
            board.Add(t)
    for (r0, p0), mids, (r1, p1) in spec.get("paths", []):
        a, pad = pad_center(board.FindFootprintByReference(r0), p0)
        b, _ = pad_center(board.FindFootprintByReference(r1), p1)
        pts = [a] + [pt(x, y) for x, y in mids] + [b]
        for u, v in zip(pts, pts[1:]):
            t = pcbnew.PCB_TRACK(board)
            t.SetStart(u)
            t.SetEnd(v)
            t.SetWidth(mm(0.25))
            t.SetLayer(pcbnew.F_Cu)
            t.SetNet(pad.GetNet())
            t.SetLocked(True)
            board.Add(t)
    for (ref, num), (x, y) in spec.get("pad_vias", []):
        a, pad = pad_center(board.FindFootprintByReference(ref), num)
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(a)
        t.SetEnd(pt(x, y))
        t.SetWidth(mm(0.3))
        t.SetLayer(pcbnew.F_Cu)
        t.SetNet(pad.GetNet())
        t.SetLocked(True)
        board.Add(t)
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(pt(x, y))
        v.SetWidth(mm(0.6))
        v.SetDrill(mm(0.3))
        v.SetNet(pad.GetNet())
        v.SetLocked(True)
        board.Add(v)
    for ref, offsets in spec.get("ep_vias", {}).items():
        fp = board.FindFootprintByReference(ref)
        ep = max((p for p in fp.Pads() if p.GetNetname() == "GND"), key=lambda p: p.GetSize().x * p.GetSize().y)
        c = fp.GetPosition()
        for dx, dy in offsets:
            v = pcbnew.PCB_VIA(board)
            v.SetPosition(pcbnew.VECTOR2I(c.x + mm(dx), c.y + mm(dy)))
            v.SetWidth(mm(0.6))
            v.SetDrill(mm(0.3))
            v.SetNet(ep.GetNet())
            v.SetLocked(True)
            board.Add(v)


# ------------------------------------------------------------------ packing
# Supply rails pull a part only weakly: a decoupling cap would otherwise drift to the middle of
# every IC on its rail. Such parts get an explicit ANCHOR instead.
POWER_NETS = {"GND", "+3V3", "SYS", "VSYS", "VBUS", "VBUS_IN", "BAT", "VM", "BOOST_OUT", "VIN_HEAD", "PORT_5V",
              "P5V_BOOST"}
GRID, GAP = 0.25, 0.25


class Packer:
    """Occupancy grid of the board; finds the free spot nearest a target for a courtyard box."""

    def __init__(self, outline, margin=0.8):
        x0, y0, x1, y1 = outline
        self.x0, self.y0 = x0 + margin, y0 + margin
        self.nx, self.ny = int((x1 - x0 - 2 * margin) / GRID), int((y1 - y0 - 2 * margin) / GRID)
        self.occ = np.zeros((self.nx, self.ny), bool)

    def mark(self, l, t, r, b):
        i0, j0 = int(np.floor((l - GAP - self.x0) / GRID)), int(np.floor((t - GAP - self.y0) / GRID))
        i1, j1 = int(np.ceil((r + GAP - self.x0) / GRID)), int(np.ceil((b + GAP - self.y0) / GRID))
        self.occ[max(0, i0):max(0, i1), max(0, j0):max(0, j1)] = True

    def find(self, tx, ty, w, h):
        """Top-left corner (mm) of the free w x h box closest to centre (tx, ty), or None."""
        wi, hj = int(np.ceil(w / GRID)), int(np.ceil(h / GRID))
        if wi > self.nx or hj > self.ny:
            return None
        sat = np.zeros((self.nx + 1, self.ny + 1), np.int32)
        sat[1:, 1:] = self.occ.cumsum(0).cumsum(1)
        win = sat[wi:, hj:] - sat[:-wi, hj:] - sat[wi:, :-hj] + sat[:-wi, :-hj]
        free = np.argwhere(win == 0)
        if not len(free):
            return None
        cx = self.x0 + free[:, 0] * GRID + w / 2
        cy = self.y0 + free[:, 1] * GRID + h / 2
        k = int(np.argmin((cx - tx) ** 2 + (cy - ty) ** 2))
        return (float(self.x0 + free[k, 0] * GRID), float(self.y0 + free[k, 1] * GRID),
                float((cx[k] - tx) ** 2 + (cy[k] - ty) ** 2))


def crt_box(fp):
    crt = fp.GetCourtyard(pcbnew.F_CrtYd)
    bb = crt.BBox() if crt.OutlineCount() else fp.GetBoundingBox(False)
    o = pt(0, 0)
    T = pcbnew.ToMM
    return (T(bb.GetLeft() - o.x), T(bb.GetTop() - o.y), T(bb.GetRight() - o.x), T(bb.GetBottom() - o.y))


def pack_loose(board, spec, loose, pads):
    """Place every part without a fixed spot next to the copper it connects to."""
    packer = Packer(spec["outline"])
    placed = {}
    skip = {f.GetReference() for f in loose}
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        if ref in skip:
            continue
        if ref in spec.get("block", {}):
            l, t, r, b = spec["block"][ref]
            o = fp.GetPosition()
            ox, oy = pcbnew.ToMM(o.x) - ORIGIN[0], pcbnew.ToMM(o.y) - ORIGIN[1]
            packer.mark(ox + l, oy + t, ox + r, oy + b)
        else:
            l, t, r, b = crt_box(fp)
            packer.mark(l, t, r, b)
        placed[ref] = fp

    def pad_xy(p):
        q = p.GetPosition()
        return pcbnew.ToMM(q.x) - ORIGIN[0], pcbnew.ToMM(q.y) - ORIGIN[1]

    def target(ref):
        my = {n for (r, _), n in pads.items() if r == ref and n != "GND"}
        anchor = spec["anchor"].get(ref)
        if anchor in placed:
            pts = [pad_xy(p) for p in placed[anchor].Pads() if p.GetNetname() in my]
            if not pts:
                c = placed[anchor].GetPosition()
                return pcbnew.ToMM(c.x) - ORIGIN[0], pcbnew.ToMM(c.y) - ORIGIN[1]
            return sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)
        sx = sy = sw = 0.0
        for fp in placed.values():
            for p in fp.Pads():
                if p.GetNetname() in my:
                    wgt = 0.1 if p.GetNetname() in POWER_NETS else 1.0
                    x, y = pad_xy(p)
                    sx, sy, sw = sx + wgt * x, sy + wgt * y, sw + wgt
        return (sx / sw, sy / sw) if sw else (0.0, 0.0)

    anchored = [f for f in loose if f.GetReference() in spec["anchor"]]
    order = anchored + sorted((f for f in loose if f not in anchored),
                              key=lambda f: -(lambda b: (b[2] - b[0]) * (b[3] - b[1]))(crt_box(f)))
    # anchors that are themselves loose (F1 on the base) must go before the parts that lean on them
    order.sort(key=lambda f: 0 if any(a == f.GetReference() for a in spec["anchor"].values()) else 1)
    for fp in order:
        ref = fp.GetReference()
        tx, ty = target(ref)
        best = None
        for rot in (0, 90):
            fp.SetOrientationDegrees(rot)
            fp.SetPosition(pt(0, 0))
            l, t, r, b = crt_box(fp)
            hit = packer.find(tx, ty, r - l, b - t)
            if hit and (best is None or hit[2] < best[0] - 0.5):
                best = (hit[2], rot, hit[0] - l, hit[1] - t, r - l, b - t)
        if best is None:
            raise SystemExit(f"no room for {ref}")
        _, rot, x, y, w, h = best
        fp.SetOrientationDegrees(rot)
        fp.SetPosition(pt(x, y))
        l, t, r, b = crt_box(fp)
        packer.mark(l, t, r, b)
        placed[ref] = fp


def add_fine_areas(board, folder, name, fine):
    """Rule areas (no keepout) around fine-pitch parts, and the .kicad_dru that relaxes rules inside."""
    dru = os.path.join(folder, f"{name}.kicad_dru")
    if not fine:
        if os.path.exists(dru):
            os.remove(dru)
        return
    for area, ref, grow in fine:
        l, t, r, b = crt_box(board.FindFootprintByReference(ref))
        z = pcbnew.ZONE(board)
        z.SetIsRuleArea(True)
        for setter in (z.SetDoNotAllowTracks, z.SetDoNotAllowVias, z.SetDoNotAllowPads, z.SetDoNotAllowCopperPour,
                       z.SetDoNotAllowFootprints):
            setter(False)
        z.SetLayerSet(pcbnew.LSET.AllCuMask())
        z.SetZoneName(area)
        ol = z.Outline()
        ol.NewOutline()
        for x, y in ((l - grow, t - grow), (r + grow, t - grow), (r + grow, b + grow), (l - grow, b + grow)):
            ol.Append(pt(x, y))
        board.Add(z)
    with open(dru, "w", encoding="utf-8", newline="\n") as f:
        f.write(DRU_FINE.format(cond=" || ".join(f"A.intersectsArea('{a}')" for a, _, _ in fine)))


def build(name, spec):
    folder = os.path.join(HW, name)
    comps, pads = read_netlist(os.path.join(folder, f"{name}.kicad_sch"))
    pads.update(spec["extra"])
    write_project(folder, name, spec["classes"], spec["layers"])
    path = os.path.join(folder, f"{name}.kicad_pcb")
    board = pcbnew.NewBoard(path)
    board.SetCopperLayerCount(spec["layers"])
    if spec["layers"] == 4:
        board.SetLayerName(pcbnew.In1_Cu, "In1.Cu")
        board.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER)  # GND plane, Freerouting keeps signals off it
        board.SetLayerType(pcbnew.In2_Cu, pcbnew.LT_SIGNAL)
    nets = {}
    for n in sorted(set(pads.values())):
        ni = pcbnew.NETINFO_ITEM(board, n)
        board.Add(ni)
        nets[n] = ni
    loose = []
    for ref, (value, fpid) in sorted(comps.items()):
        fp = load_fp(fpid)
        fp.SetReference(ref)
        fp.SetValue(value)
        if ref in spec.get("block", {}):
            x, y, rot = spec["place"][ref]
            fp.SetOrientationDegrees(rot)
            fp.SetPosition(pt(x, y))
        elif ref in spec["place"]:
            place_centered(fp, *spec["place"][ref])
        else:
            loose.append(fp)
        for pad in fp.Pads():
            n = pads.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(nets[n])
            elif pad.GetNumber() and pad.GetAttribute() != pcbnew.PAD_ATTRIB_NPTH:
                print(f"  {ref} pad {pad.GetNumber()} left without net")
        silk_tidy(fp, ref)
        board.Add(fp)
    for i, (x, y) in enumerate(spec["holes"], 1):
        fp = load_fp(spec.get("hole", "MountingHole:MountingHole_2.7mm_M2.5"))
        fp.SetReference(f"H{i}")
        fp.Value().SetVisible(False)
        fp.Reference().SetLayer(pcbnew.F_Fab)
        fp.SetPosition(pt(x, y))
        board.Add(fp)
    pack_loose(board, spec, loose, pads)
    x0, y0, x1, y1 = spec["outline"]
    add_outline(board, x0, y0, x1, y1, spec["radius"])
    board.GetDesignSettings().SetAuxOrigin(pt(x0, y1))  # fab files measured from the lower-left corner
    add_gnd_zones(board, nets["GND"], x0, y0, x1, y1, spec["layers"])
    add_edge_keepout(board, x0, y0, x1, y1)
    add_fixed_copper(board, spec)
    add_fine_areas(board, folder, name, spec.get("fine", []))
    t = pcbnew.PCB_TEXT(board)
    t.SetText(spec["label"])
    t.SetLayer(pcbnew.F_SilkS)
    t.SetPosition(pt(*spec["label_at"]))
    t.SetTextSize(pcbnew.VECTOR2I(mm(1.0), mm(1.0)))
    t.SetTextThickness(mm(0.15))
    board.Add(t)
    board.Save(path)
    print(f"{name}: {len(comps)} footprints + {len(spec['holes'])} holes, {len(nets)} nets -> {path}")


def main():
    devkit_footprint()
    ltr553_footprint()
    only = sys.argv[1:] or list(BOARDS)
    for name in only:
        build(name, BOARDS[name])


if __name__ == "__main__":
    main()
