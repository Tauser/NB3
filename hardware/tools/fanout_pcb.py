"""Fan out pads to vias before autorouting, so Freerouting routes around them.

Run with KiCad's Python on a fresh gen_pcb.py output, before route_pcb.py:
    "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware/tools/fanout_pcb.py placa-cabeca

Every SMD ground pad gets a short track to a via into the In1 plane, and the pads listed in
FINE get an escape via: Freerouting cannot leave a 0.4 mm pitch WLCSP on its own and, routed
first, it boxes ground pads in so tightly that no via fits next to them afterwards. The copper
laid here is locked, so route_pcb.py keeps it.
"""
import heapq
import math
import os
import sys

import numpy as np
import pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
mm = pcbnew.FromMM
STEP = 0.05
EDGE = 0.6

# ref: (track, clearance, via_dia, via_drill) for fine-pitch parts escaped pad by pad
FINE = {
    "placa-cabeca": {"U8": (0.1, 0.1, 0.45, 0.2)},
    "placa-mae": {},
}
GND_ESCAPE = (0.25, 0.15, 0.6, 0.3)


def escape(board, pad, width, clear, vd, vr, reach=2.5):
    """Shortest F.Cu path from the pad to a spot where a via fits; adds locked copper. True on success."""
    code = pad.GetNetCode()
    c = pad.GetPosition()
    s = mm(STEP)
    n = int(2 * reach / STEP) + 1
    x0, y0 = c.x - mm(reach), c.y - mm(reach)
    X = lambda i: x0 + i * s
    Y = lambda j: y0 + j * s
    region = pcbnew.BOX2I(pcbnew.VECTOR2I(x0, y0), pcbnew.VECTOR2I(n * s, n * s))
    edge = board.GetBoardEdgesBoundingBox()
    foreign = [t for t in board.GetTracks() if t.GetNetCode() != code]
    foreign += [p for f in board.GetFootprints() for p in f.Pads() if p.GetNetCode() != code]
    same_smd = [p for f in board.GetFootprints() for p in f.Pads()
                if p.GetNetCode() == code and p.GetAttribute() != pcbnew.PAD_ATTRIB_PTH]
    same_smd += [t for t in board.GetTracks() if t.GetNetCode() == code and t.GetClass() == "PCB_VIA"]
    keep = [z for z in list(board.Zones()) + [z for f in board.GetFootprints() for z in f.Zones()]
            if z.GetIsRuleArea()]

    def raster(r, objs, vias):
        g = np.zeros((n, n), bool)
        for o in objs:
            if not vias and not o.IsOnLayer(pcbnew.F_Cu):
                continue
            bb = o.GetBoundingBox()
            bb.Inflate(r)
            if not bb.Intersects(region):
                continue
            i0, i1 = max(0, (bb.GetLeft() - x0) // s), min(n - 1, (bb.GetRight() - x0) // s + 1)
            j0, j1 = max(0, (bb.GetTop() - y0) // s), min(n - 1, (bb.GetBottom() - y0) // s + 1)
            for i in range(i0, i1 + 1):
                for j in range(j0, j1 + 1):
                    if not g[i, j] and o.HitTest(pcbnew.VECTOR2I(X(i), Y(j)), r):
                        g[i, j] = True
        em = mm(EDGE) + r
        for i in range(n):
            for j in range(n):
                x, y = X(i), Y(j)
                if not (edge.GetLeft() + em <= x <= edge.GetRight() - em and
                        edge.GetTop() + em <= y <= edge.GetBottom() - em):
                    g[i, j] = True
                    continue
                pt = pcbnew.VECTOR2I(x, y)
                for z in keep:
                    if z.Outline().Collide(pt, r) and (z.GetDoNotAllowVias() if vias else
                                                       (z.GetDoNotAllowTracks() and z.IsOnLayer(pcbnew.F_Cu))):
                        g[i, j] = True
                        break
        return g

    margin = mm(0.02)
    block = raster(mm(width / 2 + clear) + margin, foreign, False)
    # a via needs clearance on every layer, never sits in an SMD pad of its own net (solder wicking)
    # and keeps its drill clear of the vias already laid
    vblock = raster(mm(vd / 2 + clear) + margin, foreign + same_smd, True)
    start = (n // 2, n // 2)
    for i in range(n):
        for j in range(n):
            if pad.HitTest(pcbnew.VECTOR2I(X(i), Y(j)), 0):
                block[i, j] = False
    dist, prev, pq, end = {start: 0.0}, {}, [(0.0, start)], None
    nb = [(1, 0, 1), (-1, 0, 1), (0, 1, 1), (0, -1, 1), (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414),
          (-1, -1, 1.414)]
    while pq:
        d, (i, j) = heapq.heappop(pq)
        if d > dist[(i, j)]:
            continue
        if not vblock[i, j]:
            end = (i, j)
            break
        for di, dj, w in nb:
            a, b = i + di, j + dj
            if 0 <= a < n and 0 <= b < n and not block[a, b] and not (di and dj and (block[a, j] or block[i, b])):
                nd = d + w
                if nd < dist.get((a, b), 1e18):
                    dist[(a, b)] = nd
                    prev[(a, b)] = (i, j)
                    heapq.heappush(pq, (nd, (a, b)))
    if end is None:
        return False
    path = [end]
    while path[-1] in prev:
        path.append(prev[path[-1]])
    path.reverse()

    def straight(a, b):
        k = max(1, int(math.hypot(b[0] - a[0], b[1] - a[1]) * 2))
        return all(not block[int(round(a[0] + (b[0] - a[0]) * t / k)), int(round(a[1] + (b[1] - a[1]) * t / k))]
                   for t in range(k + 1))

    pts, idx = [c], 0
    while idx < len(path) - 1:
        nxt = next(k for k in range(len(path) - 1, idx, -1) if straight(path[idx], path[k]) or k == idx + 1)
        pts.append(pcbnew.VECTOR2I(X(path[nxt][0]), Y(path[nxt][1])))
        idx = nxt
    via_at = pcbnew.VECTOR2I(X(end[0]), Y(end[1]))
    for a, b in zip(pts, pts[1:]):
        if a == b:
            continue
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(a)
        t.SetEnd(b)
        t.SetWidth(mm(width))
        t.SetLayer(pcbnew.F_Cu)
        t.SetNetCode(code)
        t.SetLocked(True)
        board.Add(t)
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(via_at)
    v.SetWidth(mm(vd))
    v.SetDrill(mm(vr))
    v.SetNetCode(code)
    v.SetLocked(True)
    board.Add(v)
    return True


def tie_to_ep(board, pad):
    """Ground pin of a part with a ground exposed pad: straight track inward onto the pad.

    The exposed pad already has its vias; a via per pin would wall in the signal pins between them.
    """
    fp = pad.GetParentFootprint()
    area = pad.GetSize().x * pad.GetSize().y
    eps = [p for p in fp.Pads() if p.GetNetCode() == pad.GetNetCode() and p.GetSize().x * p.GetSize().y > 4 * area]
    if not eps:
        return False
    ep = max(eps, key=lambda p: p.GetSize().x * p.GetSize().y)
    a, c = pad.GetPosition(), ep.GetPosition()
    bb = pad.GetBoundingBox()
    end = pcbnew.VECTOR2I(c.x, a.y) if bb.GetWidth() >= bb.GetHeight() else pcbnew.VECTOR2I(a.x, c.y)
    if not ep.HitTest(end, 0):
        return False
    t = pcbnew.PCB_TRACK(board)
    t.SetStart(a)
    t.SetEnd(end)
    t.SetWidth(mm(min(0.25, min(pad.GetSize().x, pad.GetSize().y))))
    t.SetLayer(pcbnew.F_Cu)
    t.SetNetCode(pad.GetNetCode())
    t.SetLocked(True)
    # a corner pin's inward track runs past the first pin of the next side
    shape = t.GetEffectiveShape(pcbnew.F_Cu)
    for p in fp.Pads():
        if p.GetNetCode() != pad.GetNetCode() and p.IsOnLayer(pcbnew.F_Cu) and \
                p.GetEffectiveShape(pcbnew.F_Cu).Collide(shape, mm(GND_ESCAPE[1])):
            return False
    board.Add(t)
    return True


def has_via(board, pad):
    """True when a via of the pad's net already sits on the pad or on locked copper leaving it."""
    for t in board.GetTracks():
        if t.GetNetCode() != pad.GetNetCode():
            continue
        if t.GetClass() == "PCB_VIA" and pad.HitTest(t.GetPosition(), 0):
            return True
        if t.GetClass() == "PCB_TRACK" and t.IsLocked() and (pad.HitTest(t.GetStart(), 0) or pad.HitTest(t.GetEnd(), 0)):
            return True
    return False


def main():
    name = sys.argv[1]
    path = os.path.join(HW, name, f"{name}.kicad_pcb")
    board = pcbnew.LoadBoard(path)
    todo = []
    fine = FINE.get(name, {})
    for f in board.GetFootprints():
        ref = f.GetReference()
        for p in f.Pads():
            if not p.GetNetname() or p.GetNetname().startswith("unconnected") or p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
                continue
            if ref in fine:
                todo.append((0, p, fine[ref]))
            elif p.GetNetname() == "GND" and p.IsOnLayer(pcbnew.F_Cu):
                todo.append((1, p, GND_ESCAPE))
    todo.sort(key=lambda e: (e[0], e[1].GetSize().x * e[1].GetSize().y))  # fine parts and small pads first
    done, failed = 0, []
    for _, p, (w, cl, vd, vr) in todo:
        if has_via(board, p):
            continue
        if p.GetNetname() == "GND" and tie_to_ep(board, p):
            done += 1
            continue
        if escape(board, p, w, cl, vd, vr):
            done += 1
        else:
            failed.append(f"{p.GetParentFootprint().GetReference()}:{p.GetNumber()}")
    board.Save(path)
    print(f"{name}: {done} pads fanned out" + (f", no room for {failed}" if failed else ""))


if __name__ == "__main__":
    main()
