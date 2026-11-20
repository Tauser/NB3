"""Autoroute an NB3 board with Freerouting, close what it leaves open and pour GND.

Run with KiCad's Python after gen_pcb.py:
    "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware/tools/route_pcb.py placa-mae --jar <freerouting.jar>
    ... --patch-only   (no Freerouting: only close gaps, fan out GND and refill)

Flow: the outer GND pours come out (Freerouting would treat them as obstacles),
a GND plane on an inner power layer stays (Freerouting drops vias into it),
Freerouting runs a few rounds, the leftovers get straight / L / via-hop tracks,
every ground pad cluster without a via gets one, then pours go back and fill.
"""
import argparse
import math
import os
import subprocess
import sys

import pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VIA, DRILL, CLEAR = 0.6, 0.3, 0.2
mm = pcbnew.FromMM


# ------------------------------------------------------------ connectivity
def _net_items(board, code):
    """(item, [(point, layers)]) for the copper of one net; layers None = every copper layer."""
    out = []
    for f in board.GetFootprints():
        for p in f.Pads():
            if p.GetNetCode() == code:
                th = p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH
                out.append((p, [(p.GetPosition(), None if th else {p.GetLayer()})]))
    for t in board.GetTracks():
        if t.GetNetCode() != code:
            continue
        if t.GetClass() == "PCB_VIA":
            out.append((t, [(t.GetPosition(), None)]))
        else:
            out.append((t, [(t.GetStart(), {t.GetLayer()}), (t.GetEnd(), {t.GetLayer()})]))
    return out


def _touch(a, b):
    """True when two items of the same net are joined by copper (zones not considered)."""
    ka, kb = a.GetClass(), b.GetClass()
    if ka == "PCB_TRACK" and kb == "PCB_TRACK":
        if a.GetLayer() != b.GetLayer():
            return False
        return any(a.HitTest(pt, b.GetWidth() // 2) for pt in (b.GetStart(), b.GetEnd())) or \
            any(b.HitTest(pt, a.GetWidth() // 2) for pt in (a.GetStart(), a.GetEnd()))
    if kb == "PCB_TRACK":
        a, b, ka, kb = b, a, kb, ka
    if ka == "PCB_TRACK":
        ends = (a.GetStart(), a.GetEnd())
        if kb == "PCB_VIA":
            return any(b.HitTest(pt, 0) for pt in ends)
        return b.IsOnLayer(a.GetLayer()) and any(b.HitTest(pt, 0) for pt in ends)
    if ka == "PCB_VIA" and kb == "PCB_VIA":
        return a.GetPosition() == b.GetPosition()
    if kb == "PCB_VIA":
        a, b = b, a
    return b.HitTest(a.GetPosition(), 0)


def _clusters(items):
    parent = list(range(len(items)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for i in range(len(items)):
        for j in range(i + 1, len(items)):
            if find(i) != find(j) and _touch(items[i][0], items[j][0]):
                parent[find(i)] = find(j)
    groups = {}
    for i in range(len(items)):
        groups.setdefault(find(i), []).append(i)
    return list(groups.values())


# ------------------------------------------------------------- geometry
class Space:
    """Clearance checks against copper of other nets, the board edge and no-track areas."""

    def __init__(self, board, code):
        self.board, self.code = board, code
        self.foreign = [t for t in board.GetTracks() if t.GetNetCode() != code]
        self.foreign += [p for f in board.GetFootprints() for p in f.Pads() if p.GetNetCode() != code]
        # Rule areas that forbid tracks or vias; treated as blocked on every layer to stay simple.
        rules = list(board.Zones()) + [z for f in board.GetFootprints() for z in f.Zones()]
        self.keep = [z for z in rules if z.GetIsRuleArea() and (z.GetDoNotAllowTracks() or z.GetDoNotAllowVias())]
        self.edge = board.GetBoardEdgesBoundingBox()
        self.edge.Inflate(-mm(0.6))  # the edge keepout strip; point() adds the copper radius

    def point(self, pt, r, layer=None):
        e = self.edge
        inside = e.GetLeft() + r <= pt.x <= e.GetRight() - r and e.GetTop() + r <= pt.y <= e.GetBottom() - r
        if not inside or any(z.Outline().Contains(pt) for z in self.keep):
            return False
        return not any((layer is None or o.IsOnLayer(layer)) and o.HitTest(pt, r) for o in self.foreign)

    def seg(self, a, b, layer, width):
        r = width // 2 + mm(CLEAR)
        n = max(2, int(math.hypot(b.x - a.x, b.y - a.y) // mm(0.1)))
        return all(self.point(pcbnew.VECTOR2I(a.x + (b.x - a.x) * k // n, a.y + (b.y - a.y) * k // n), r, layer)
                   for k in range(n + 1))

    def via(self, pt):
        return self.point(pt, mm(VIA / 2 + CLEAR))

    def escapes(self, pt, layer, width, limit=6, fine=False):
        """Via positions reachable from pt by one straight track on `layer`."""
        out = []
        radii = (0.7, 0.8, 0.9, 1.0, 1.2, 1.4, 1.6, 1.8, 2.0, 2.5, 3.0, 3.5, 4.0) if fine else (0.9, 1.2, 1.6, 2.0, 2.5, 3.0)
        steps = 48 if fine else 16
        for rad in radii:
            for k in range(steps):
                ang = 2 * math.pi * k / steps
                v = pcbnew.VECTOR2I(pt.x + int(mm(rad) * math.cos(ang)), pt.y + int(mm(rad) * math.sin(ang)))
                if self.via(v) and self.seg(pt, v, layer, width):
                    out.append(v)
                    if len(out) >= limit:
                        return out
        return out

    def claim(self, item):
        self.foreign.append(item)  # new copper of this net must not be crossed by later nets' checks


def _track(board, a, b, layer, width, code):
    t = pcbnew.PCB_TRACK(board)
    t.SetStart(a)
    t.SetEnd(b)
    t.SetWidth(width)
    t.SetLayer(layer)
    t.SetNetCode(code)
    board.Add(t)


def _via(board, pos, code):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(pos)
    v.SetWidth(mm(VIA))
    v.SetDrill(mm(DRILL))
    v.SetNetCode(code)
    board.Add(v)
    return v


def _paths(a, b):
    return ([a, b], [a, pcbnew.VECTOR2I(b.x, a.y), b], [a, pcbnew.VECTOR2I(a.x, b.y), b])


def _connect(board, sp, code, width, pa, la, pb, lb, layers):
    """Join two points: same-layer straight/L first, then via hops onto any signal layer."""
    for layer in layers:
        if (la and layer not in la) or (lb and layer not in lb):
            continue
        for pts in _paths(pa, pb):
            if all(sp.seg(u, v, layer, width) for u, v in zip(pts, pts[1:])):
                for u, v in zip(pts, pts[1:]):
                    _track(board, u, v, layer, width, code)
                return True
    ea = [(pa, None)] if la is None else [(v, next(iter(la))) for v in sp.escapes(pa, next(iter(la)), width)]
    eb = [(pb, None)] if lb is None else [(v, next(iter(lb))) for v in sp.escapes(pb, next(iter(lb)), width)]
    for va, sa in ea:
        for vb, sb in eb:
            for layer in layers:
                for pts in _paths(va, vb):
                    if all(sp.seg(u, v, layer, width) for u, v in zip(pts, pts[1:])):
                        for u, v in zip(pts, pts[1:]):
                            _track(board, u, v, layer, width, code)
                        if sa is not None:
                            _track(board, pa, va, sa, width, code)
                            sp.claim(_via(board, va, code))
                        if sb is not None:
                            _track(board, pb, vb, sb, width, code)
                            sp.claim(_via(board, vb, code))
                        return True
    return False


def patch_unrouted(board):
    """Close what Freerouting left open. Ground is handled by fanout_gnd()."""
    layers = [l for l in board.GetEnabledLayers().CuStack() if board.GetLayerType(l) != pcbnew.LT_POWER]
    gnd = board.GetNetInfo().GetNetItem("GND").GetNetCode()
    fixed = 0
    for code in range(1, board.GetNetCount()):
        if code == gnd:
            continue
        items = _net_items(board, code)
        groups = _clusters(items) if len(items) > 1 else []
        if len(groups) < 2:
            continue
        widths = [it.GetWidth() for it, _ in items if it.GetClass() == "PCB_TRACK"]
        width = max(widths) if widths else mm(0.25)
        sp = Space(board, code)
        main = groups[0]
        for other in groups[1:]:
            pairs = list(((pa.x - pb.x) ** 2 + (pa.y - pb.y) ** 2, pa, la, pb, lb)
                           for i in main for pa, la in items[i][1] for j in other for pb, lb in items[j][1])
            pairs.sort(key=lambda t: t[0])
            ok = any(_connect(board, sp, code, width, pa, la, pb, lb, layers) for _, pa, la, pb, lb in pairs[:10])
            if ok:
                fixed += 1
            else:
                net = board.GetNetInfo().GetNetItem(code).GetNetname()
                p = pairs[0][1]
                print(f"  still open: {net} near ({pcbnew.ToMM(p.x) - 100:.2f}, {pcbnew.ToMM(p.y) - 100:.2f})")
            main = main + other
    return fixed


def _reaches_plane(o):
    return o.GetClass() == "PCB_VIA" or (o.GetClass() == "PAD" and o.GetAttribute() == pcbnew.PAD_ATTRIB_PTH)


def _join_grounded(board, sp, code, width, group, items, grounded):
    """Tie a floating ground cluster to the nearest ground copper that already reaches the plane."""
    layers = [l for l in board.GetEnabledLayers().CuStack() if board.GetLayerType(l) != pcbnew.LT_POWER]
    pairs = [((pa.x - pb.x) ** 2 + (pa.y - pb.y) ** 2, pa, la, pb, lb)
             for i in group for pa, la in items[i][1] for j in grounded for pb, lb in items[j][1]]
    pairs.sort(key=lambda t: t[0])
    return any(_connect(board, sp, code, width, pa, la, pb, lb, layers) for _, pa, la, pb, lb in pairs[:20])


def _fine_escape(board, code, pads):
    """Denser search with a thinner track and the 0.15 mm board clearance (plus margin)."""
    global CLEAR
    saved, CLEAR = CLEAR, 0.17
    try:
        sp = Space(board, code)
        width = mm(0.25)
        for pad in pads:
            esc = sp.escapes(pad.GetPosition(), pad.GetLayer(), width, limit=1, fine=True)
            if esc:
                _track(board, pad.GetPosition(), esc[0], pad.GetLayer(), width, code)
                _via(board, esc[0], code)
                return True
        return False
    finally:
        CLEAR = saved


def fanout_gnd(board):
    """Every cluster of ground copper without a via or through-hole pad gets a via escape from one of
    its SMD pads, so it reaches the inner GND plane."""
    code = board.GetNetInfo().GetNetItem("GND").GetNetCode()
    items = _net_items(board, code)
    sp = Space(board, code)
    width = mm(0.3)
    added, failed = 0, []
    groups = _clusters(items)
    grounded = [i for g in groups if any(_reaches_plane(items[i][0]) for i in g) for i in g]
    for g in groups:
        objs = [items[i][0] for i in g]
        if any(_reaches_plane(o) for o in objs):
            continue
        pads = [o for o in objs if o.GetClass() == "PAD"]
        for pad in pads:
            esc = sp.escapes(pad.GetPosition(), pad.GetLayer(), width, limit=1)
            if esc:
                _track(board, pad.GetPosition(), esc[0], pad.GetLayer(), width, code)
                sp.claim(_via(board, esc[0], code))
                added += 1
                break
        else:
            if pads and _join_grounded(board, sp, code, width, g, items, grounded):
                added += 1
            elif pads and _fine_escape(board, code, pads):
                added += 1
            elif pads:
                f = pads[0].GetParentFootprint()
                failed.append(f"{f.GetReference()}:{pads[0].GetNumber()}")
    for f in failed:
        print(f"  ground pad without a via: {f}")
    return added


def stitch_gnd(board, pitch=3.0):
    """Grid of GND vias wherever the outer GND pour is filled and the spot is clear."""
    code = board.GetNetInfo().GetNetItem("GND").GetNetCode()
    fills = [z.GetFilledPolysList(l) for z in board.Zones() if z.GetNetname() == "GND" and not z.GetIsRuleArea()
             for l in z.GetLayerSet().Seq() if l in (pcbnew.F_Cu, pcbnew.B_Cu)]
    sp = Space(board, code)
    gnd_pads = [p for f in board.GetFootprints() for p in f.Pads() if p.GetNetCode() == code]
    gnd_pads += [t for t in board.GetTracks() if t.GetNetCode() == code and t.GetClass() == "PCB_VIA"]
    r = mm(VIA / 2 + CLEAR)
    gap = mm(VIA + 0.3)  # keeps hole-to-hole spacing to vias already there (a rerun must not double them)
    bb = board.GetBoardEdgesBoundingBox()
    n = 0
    for y in range(bb.GetTop() + mm(pitch), bb.GetBottom(), mm(pitch)):
        for x in range(bb.GetLeft() + mm(pitch), bb.GetRight(), mm(pitch)):
            pos = pcbnew.VECTOR2I(x, y)
            if any(f.Contains(pos, -1, r) for f in fills) and sp.via(pos) and \
                    not any(p.HitTest(pos, gap) for p in gnd_pads):
                sp.claim(_via(board, pos, code))
                n += 1
    return n


# ---------------------------------------------------------------- routing
def route_once(board, a, dsn, ses):
    if not pcbnew.ExportSpecctraDSN(board, dsn):
        sys.exit("DSN export failed")
    if os.path.exists(ses):
        os.remove(ses)
    subprocess.run([a.java, "-jar", a.jar, "-de", dsn, "-do", ses, "-mp", str(a.passes), "-l", "en"], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not os.path.exists(ses) or not pcbnew.ImportSpecctraSES(board, ses):
        sys.exit("Freerouting/SES import failed")


def finish(board, name):
    print(f"{name}: {patch_unrouted(board)} gaps closed by hand-laid tracks")
    k = fanout_gnd(board)
    print(f"{name}: {k} ground fan-out vias")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("board")
    ap.add_argument("--jar")
    ap.add_argument("--passes", type=int, default=100)
    ap.add_argument("--rounds", type=int, default=3, help="later rounds keep the copper and finish what is left")
    ap.add_argument("--java", default="java")
    ap.add_argument("--patch-only", action="store_true", help="skip Freerouting, only close gaps and refill")
    a = ap.parse_args()

    folder = os.path.join(HW, a.board)
    path = os.path.join(folder, f"{a.board}.kicad_pcb")
    work = os.path.join(folder, "route")
    os.makedirs(work, exist_ok=True)
    dsn, ses = os.path.join(work, f"{a.board}.dsn"), os.path.join(work, f"{a.board}.ses")

    board = pcbnew.LoadBoard(path)
    power = {l for l in board.GetEnabledLayers().CuStack() if board.GetLayerType(l) == pcbnew.LT_POWER}
    zones = [z for z in board.Zones() if not z.GetIsRuleArea() and z.GetLayer() not in power]
    for z in zones:
        board.Remove(z)
    if not a.patch_only:
        if not a.jar:
            sys.exit("--jar is required unless --patch-only")
        for t in list(board.GetTracks()):
            if not t.IsLocked():  # locked copper comes from gen_pcb and is kept
                board.Remove(t)
        for i in range(a.rounds):
            route_once(board, a, dsn, ses)
            print(f"{a.board}: round {i + 1} done")
        # Repeated SES imports leave the SWIG wrappers in a broken state, so the finishing pass runs
        # in a fresh interpreter on the saved board.
        for z in zones:
            board.Add(z)
        board.Save(path)
        subprocess.run([sys.executable, os.path.abspath(__file__), a.board, "--patch-only"], check=True)
        return
    finish(board, a.board)
    for z in zones:
        board.Add(z)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    print(f"{a.board}: {stitch_gnd(board)} GND stitching vias")
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(path)


if __name__ == "__main__":
    main()
