"""Label-based KiCad 9 schematic writer.

Every pin gets a net label at its end (or a no-connect flag), so connectivity
lives in the net names declared by the board scripts, not in drawn wires.
Components are flowed into titled blocks on one sheet.
"""
import datetime
import uuid

from kicad_sym import SymbolLibs, dump, find, first, pins, q, unq

GRID = 1.27
CHAR_W = 1.05  # approximate label character width at 1.27 mm font


def snap(v):
    return round(v / GRID) * GRID


def uid():
    return str(uuid.uuid4())


def _bbox(sym):
    xs, ys = [], []
    for sub in find(sym, "symbol"):
        for key in ("rectangle",):
            for r in find(sub, key):
                s, e = first(r, "start"), first(r, "end")
                xs += [float(s[1]), float(e[1])]
                ys += [float(s[2]), float(e[2])]
        for pl in find(sub, "polyline"):
            for xy in find(first(pl, "pts"), "xy"):
                xs.append(float(xy[1]))
                ys.append(float(xy[2]))
        for c in find(sub, "circle"):
            cx, cy = first(c, "center"), first(c, "radius")
            r = float(cy[1])
            xs += [float(cx[1]) - r, float(cx[1]) + r]
            ys += [float(cx[2]) - r, float(cx[2]) + r]
    for _, _, _, _, x, y, _ in pins(sym):
        xs.append(x)
        ys.append(y)
    return min(xs), max(xs), min(ys), max(ys)


class Part:
    def __init__(self, sch, lib_id, ref, value, nets, footprint=None, dnp=False, note=None):
        self.sym = sch.libs.get(lib_id)
        self.lib_id, self.ref, self.value = lib_id, ref, value
        self.nets = {str(k): v for k, v in nets.items()}
        self.footprint = footprint
        self.dnp = dnp
        self.note = note
        self.pins = list(pins(self.sym))
        known = {p[1] for p in self.pins}
        unknown = set(self.nets) - known
        if unknown:
            raise ValueError(f"{ref}: unknown pins {sorted(unknown)}")
        for _, num, name, ptype, *_ in self.pins:
            if num not in self.nets and ptype != "no_connect":
                raise ValueError(f"{ref}: pin {num} ({name}) has no net; use None for no-connect")
        x0, x1, y0, y1 = _bbox(self.sym)
        self.box = (x0, x1, y0, y1)
        side = {"L": 0, "R": 0, "T": 0, "B": 0}
        for _, num, _, _, _, _, ang in self.pins:
            net = self.nets.get(num)
            n = len(net) if net else 1
            s = {0: "L", 180: "R", 90: "B", 270: "T"}[int(ang) % 360]
            side[s] = max(side[s], n)
        self.margin = {k: (v * CHAR_W + 3 if v else 2) for k, v in side.items()}
        self.w = (x1 - x0) + self.margin["L"] + self.margin["R"]
        self.h = (y1 - y0) + self.margin["T"] + self.margin["B"] + 7


class Schematic:
    def __init__(self, project, title, rev, comments=(), libs=None, paper="A2", width=560):
        self.project, self.title, self.rev = project, title, rev
        self.comments = list(comments)
        self.libs = libs or SymbolLibs()
        self.paper, self.width = paper, width
        self.blocks = []
        self.root = uid()

    def block(self, title, note=None):
        self.blocks.append({"title": title, "note": note, "parts": []})

    def add(self, *a, **k):
        part = Part(self, *a, **k)
        self.blocks[-1]["parts"].append(part)
        return part

    # -- layout ------------------------------------------------------------
    def _flow_block(self, b, bw):
        """Lay out one block in local coordinates; return (width, height, parts, texts)."""
        x, y, row_h, used_w = 0.0, 0.0, 0.0, 0.0
        parts, texts = [], [(b["title"], 0.0, 0.0, 3.0, True)]
        y += 3.0
        if b["note"]:
            words, line, lines = b["note"].split(), "", []
            limit = int(bw / 1.6)
            for w in words:
                if len(line) + len(w) + 1 > limit:
                    lines.append(line)
                    line = w
                else:
                    line = (line + " " + w).strip()
            lines.append(line)
            for ln in lines:
                y += 3.2
                texts.append((ln, 0.0, y, 1.8, False))
        y += 4.0
        for p in b["parts"]:
            if x > 0 and x + p.w > bw:
                x, y, row_h = 0.0, y + row_h, 0.0
            x0, x1, y0, y1 = p.box
            parts.append((p, x + p.margin["L"] - x0, y + p.margin["T"] + 3 + y1))
            x += p.w + 4
            used_w = max(used_w, x)
            row_h = max(row_h, p.h)
        title_w = len(b["title"]) * 2.3
        return max(used_w, title_w, bw if b["note"] else 0.0, 60.0), y + row_h, parts, texts

    def _layout(self):
        placed, texts = [], []
        x, y, shelf_h = 15.0, 15.0, 0.0
        for b in self.blocks:
            bw = min(self.width - 30, max(150.0, sum(p.w + 4 for p in b["parts"]) / 2.2))
            w, h, parts, tx = self._flow_block(b, bw)
            if x > 15.0 and x + w > self.width:
                x, y, shelf_h = 15.0, y + shelf_h + 12, 0.0
            for p, px, py in parts:
                placed.append((p, snap(x + px), snap(y + py)))
            for t, tx_, ty, size, bold in tx:
                texts.append((t, x + tx_, y + ty, size, bold))
            x += w + 14
            shelf_h = max(shelf_h, h)
        self.height = y + shelf_h + 10
        return placed, texts

    # -- output ------------------------------------------------------------
    def save(self, path):
        placed, texts = self._layout()
        out = [["kicad_sch", ["version", "20250114"], ["generator", q("eeschema")],
                ["generator_version", q("9.0")], ["uuid", q(self.root)], ["paper", q(self.paper)]]]
        doc = out[0]
        tb = ["title_block", ["title", q(self.title)],
              ["date", q(datetime.date.today().isoformat())], ["rev", q(self.rev)]]
        for i, c in enumerate(self.comments[:9], 1):
            tb.append(["comment", str(i), q(c)])
        doc.append(tb)
        lib = ["lib_symbols"]
        seen = set()
        for p, _, _ in placed:
            if p.lib_id not in seen:
                seen.add(p.lib_id)
                lib.append(p.sym)
        doc.append(lib)
        f = lambda v: f"{v:.4f}".rstrip("0").rstrip(".")
        for p, px, py in placed:
            x0, x1, y0, y1 = p.box
            fp = p.footprint
            if fp is None:
                prop = [c for c in find(p.sym, "property") if unq(c[1]) == "Footprint"]
                fp = unq(prop[0][2]) if prop else ""
            s = ["symbol", ["lib_id", q(p.lib_id)], ["at", f(px), f(py), "0"], ["unit", "1"],
                 ["exclude_from_sim", "no"], ["in_bom", "yes"], ["on_board", "yes"],
                 ["dnp", "yes" if p.dnp else "no"], ["uuid", q(uid())]]

            def prop(name, val, dx, dy, hide=False, size=1.27):
                e = ["effects", ["font", ["size", f(size), f(size)]], ["justify", "left"]]
                if hide:
                    e.append(["hide", "yes"])
                return ["property", q(name), q(val), ["at", f(px + dx), f(py + dy), "0"], e]

            s.append(prop("Reference", p.ref, x0, -y1 - 2.5, size=1.5))
            s.append(prop("Value", p.value, x0, -y0 + 3.5))
            s.append(prop("Footprint", fp, x0, -y0 + 6, hide=True))
            s.append(prop("Datasheet", "", x0, -y0 + 8, hide=True))
            if p.note:
                s.append(prop("Nota", p.note, x0, -y0 + 6.2, size=1.1))
            for _, num, *_ in p.pins:
                s.append(["pin", q(num), ["uuid", q(uid())]])
            s.append(["instances", ["project", q(self.project),
                                    ["path", q("/" + self.root), ["reference", q(p.ref)], ["unit", "1"]]]])
            doc.append(s)
            for _, num, name, ptype, x, y, ang in p.pins:
                ax, ay = px + x, py - y
                net = p.nets.get(num)
                if net is None:
                    doc.append(["no_connect", ["at", f(ax), f(ay)], ["uuid", q(uid())]])
                    continue
                rot = (int(ang) + 180) % 360
                just = "left" if rot in (0, 90) else "right"
                doc.append(["label", q(net), ["at", f(ax), f(ay), str(rot)],
                            ["effects", ["font", ["size", "1.27", "1.27"]], ["justify", just, "bottom"]],
                            ["uuid", q(uid())]])
        for t, tx, ty, size, bold in texts:
            font = ["font", ["size", f(size), f(size)]]
            if bold:
                font.append(["bold", "yes"])
            doc.append(["text", q(t), ["exclude_from_sim", "no"], ["at", f(tx), f(ty), "0"],
                        ["effects", font, ["justify", "left", "bottom"]], ["uuid", q(uid())]])
        doc.append(["sheet_instances", ["path", q("/"), ["page", q("1")]]])
        with open(path, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(dump(doc) + "\n")
        return self.height


def box_symbol(name, ref, left, right, footprint="", description="", width=12.7):
    """Rectangular symbol; left/right are lists of (number, name, type) or None for a gap."""
    n = max(len(left), len(right))
    top = (n - 1) * 2.54 / 2
    h = top + 2.54
    f = lambda v: f"{v:.3f}".rstrip("0").rstrip(".")
    body = ["symbol", q(f"{name}_0_1"),
            ["rectangle", ["start", f(-width / 2), f(h)], ["end", f(width / 2), f(-h)],
             ["stroke", ["width", "0.254"], ["type", "default"]], ["fill", ["type", "background"]]]]
    pinsym = ["symbol", q(f"{name}_1_1")]
    for side, lst in (("L", left), ("R", right)):
        for i, pdef in enumerate(lst):
            if pdef is None:
                continue
            num, pname, ptype = pdef
            y = top - i * 2.54
            x = -width / 2 - 2.54 if side == "L" else width / 2 + 2.54
            ang = "0" if side == "L" else "180"
            pinsym.append(["pin", ptype, "line", ["at", f(x), f(y), ang], ["length", "2.54"],
                           ["name", q(pname), ["effects", ["font", ["size", "1.27", "1.27"]]]],
                           ["number", q(num), ["effects", ["font", ["size", "1.27", "1.27"]]]]])

    def prop(k, v, y, hide=False):
        e = ["effects", ["font", ["size", "1.27", "1.27"]]]
        if hide:
            e.append(["hide", "yes"])
        return ["property", q(k), q(v), ["at", "0", f(y), "0"], e]

    return ["symbol", q(name), ["pin_names", ["offset", "1.016"]], ["exclude_from_sim", "no"],
            ["in_bom", "yes"], ["on_board", "yes"],
            prop("Reference", ref, h + 1.5), prop("Value", name, -h - 1.5),
            prop("Footprint", footprint, -h - 3.5, True), prop("Datasheet", "", -h - 5.5, True),
            prop("Description", description, -h - 7.5, True), body, pinsym]


def write_symbol_lib(path, symbols):
    doc = ["kicad_symbol_lib", ["version", "20241209"], ["generator", q("nb3_schgen")],
           ["generator_version", q("9.0")]] + symbols
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(dump(doc) + "\n")
