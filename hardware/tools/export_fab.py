"""Export JLCPCB manufacturing files for an NB3 board.

Run with KiCad's Python after routing:
    "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware/tools/export_fab.py placa-mae

Writes hardware/<board>/fab/: gerbers + drill zipped, BOM (Comment, Designator,
Footprint, LCSC) and CPL (Designator, Mid X, Mid Y, Layer, Rotation).
LCSC numbers are only filled where the part is certain; the rest is picked on
the JLCPCB site and added to LCSC below.
"""
import csv
import os
import shutil
import subprocess
import sys
import zipfile

import pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KICAD_CLI = r"C:\Program Files\KiCad\9.0\bin\kicad-cli.exe"
LAYERS = "F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"

# (value, footprint name) -> LCSC part number
LCSC = {
    ("10k", "R_0603_1608Metric"): "C25804",
    ("100k", "R_0603_1608Metric"): "C25803",
    ("1k", "R_0603_1608Metric"): "C21190",
    ("5.1k 1%", "R_0603_1608Metric"): "C23186",
    ("4.7k", "R_0603_1608Metric"): "C23162",
    ("100n", "C_0603_1608Metric"): "C14663",
    ("1u 16V", "C_0603_1608Metric"): "C15849",
    ("1u 10V", "C_0603_1608Metric"): "C15849",
    ("10u 10V", "C_0805_2012Metric"): "C15850",
    ("2N7002", "SOT-23"): "C8545",
    ("AO3401A", "SOT-23"): "C15127",
    ("MMBT3906", "SOT-23"): "C2940",
}
# Bare pads and holes; through-hole parts (connectors, DevKit headers) are hand-soldered.
NOT_ASSEMBLED = ("TP", "H")


def run(*args):
    subprocess.run([KICAD_CLI, *args], check=True, capture_output=True)


def main():
    name = sys.argv[1]
    folder = os.path.join(HW, name)
    pcb = os.path.join(folder, f"{name}.kicad_pcb")
    fab = os.path.join(folder, "fab")
    gerb = os.path.join(fab, "gerbers")
    shutil.rmtree(fab, ignore_errors=True)
    os.makedirs(gerb)
    board = pcbnew.LoadBoard(pcb)
    inner = ",".join(f"In{i}.Cu" for i in range(1, board.GetCopperLayerCount() - 1))
    layers = ",".join(filter(None, (LAYERS, inner)))
    run("pcb", "export", "gerbers", "--layers", layers, "--subtract-soldermask", "--use-drill-file-origin",
        "-o", gerb + os.sep, pcb)
    run("pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "--drill-origin", "plot",
        "--excellon-units", "mm", "-o", gerb + os.sep, pcb)
    with zipfile.ZipFile(os.path.join(fab, f"{name}-gerbers.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(os.listdir(gerb)):
            z.write(os.path.join(gerb, f), f)

    origin = board.GetDesignSettings().GetAuxOrigin()
    groups, cpl, todo = {}, [], set()
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        if ref.startswith(NOT_ASSEMBLED) or fp.GetAttributes() & pcbnew.FP_THROUGH_HOLE:
            continue
        val, fpname = fp.GetValue(), fp.GetFPID().GetLibItemName().wx_str()
        key = (val, fpname)
        groups.setdefault(key, []).append(ref)
        if key not in LCSC:
            todo.add(key)
        pos = fp.GetPosition()
        cpl.append([ref, f"{pcbnew.ToMM(pos.x - origin.x):.3f}", f"{-pcbnew.ToMM(pos.y - origin.y):.3f}", "top",
                    f"{fp.GetOrientationDegrees() % 360:.1f}"])

    def natural(r):
        i = len(r.rstrip("0123456789"))
        return r[:i], int(r[i:] or 0)

    with open(os.path.join(fab, f"{name}-bom.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC"])
        for (val, fpname), refs in sorted(groups.items(), key=lambda kv: natural(sorted(kv[1], key=natural)[0])):
            w.writerow([val, ",".join(sorted(refs, key=natural)), fpname, LCSC.get((val, fpname), "")])
    with open(os.path.join(fab, f"{name}-cpl.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        w.writerows(sorted(cpl, key=lambda r: natural(r[0])))
    print(f"{name}: {len(cpl)} SMD placements, {len(groups)} BOM lines, {len(todo)} without LCSC")
    for val, fpname in sorted(todo):
        print(f"  sem LCSC: {val} / {fpname}")


if __name__ == "__main__":
    main()
