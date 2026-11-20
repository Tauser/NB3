"""Box STEP models for the footprints the KiCad 3D library has no model for.

Run with KiCad's Python:
    "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware/tools/box_models.py

Each box is the footprint's F.Fab body outline extruded to the datasheet height, in the
footprint's own coordinates, so the board STEP shows the right envelope for the enclosure. They
are envelopes, not part models: pins, latches and cable entries are not drawn.
"""
import os

import pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(HW, "lib", "3dshapes")
KICAD_FP = r"C:\Program Files\KiCad\9.0\share\kicad\footprints"

# footprint (lib:name) -> body height above the board (mm), from the part datasheets
HEIGHTS = {
    "Connector_Card:microSD_HC_Molex_104031-0811": 1.42,
    "Connector_JST:JST_GH_BM15B-GHS-TBT_1x15-1MP_P1.25mm_Vertical": 4.25,
    "Connector_Molex:Molex_SPOX_5267-03A_1x03_P2.50mm_Vertical": 6.6,
    "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12": 3.16,
    "Fuse:Fuse_1812_4532Metric": 1.5,
    "Inductor_SMD:L_7.3x7.3_H4.5": 4.5,
    "Inductor_SMD:L_Taiyo-Yuden_NR-30xx": 1.5,
    "Inductor_SMD:L_Taiyo-Yuden_NR-40xx": 1.8,
    "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm": 1.1,
    "Package_CSP:WLCSP-12_1.56x1.56mm_P0.4mm": 0.6,
    "Package_DFN_QFN:TDFN-8-1EP_2x2mm_P0.5mm_EP0.8x1.2mm": 0.8,
    "Package_DFN_QFN:TQFN-16-1EP_3x3mm_P0.5mm_EP1.23x1.23mm": 0.8,
    "Package_DFN_QFN:Texas_VQFN-RHL-20": 1.0,
    "Package_DFN_QFN:VQFN-16-1EP_3x3mm_P0.5mm_EP1.6x1.6mm": 1.0,
    "Package_SON:Texas_DRC0010J": 1.0,
    "NB3:LiteOn_LTR-553ALS-WA": 1.35,
}


def model_name(fp):
    """File name the footprint's own 3D model entry points to (KiCad keeps it even when missing)."""
    models = list(fp.Models())
    if models:
        return os.path.basename(models[0].m_Filename)
    return fp.GetFPID().GetLibItemName().wx_str() + ".step"


def fab_box(fp):
    """Body outline (x0, y0, x1, y1) in footprint coordinates, from the F.Fab drawings."""
    xs, ys = [], []
    for g in fp.GraphicalItems():
        if g.GetLayer() == pcbnew.F_Fab and isinstance(g, pcbnew.PCB_SHAPE):
            bb = g.GetBoundingBox()
            xs += [bb.GetLeft(), bb.GetRight()]
            ys += [bb.GetTop(), bb.GetBottom()]
    if not xs:
        bb = fp.GetBoundingBox(False)
        xs, ys = [bb.GetLeft(), bb.GetRight()], [bb.GetTop(), bb.GetBottom()]
    T = pcbnew.ToMM
    return T(min(xs)), T(min(ys)), T(max(xs)), T(max(ys))


def step_box(path, name, x0, y0, x1, y1, h):
    """Write a single-solid AP214 STEP of the box [x0,x1] x [y0,y1] x [0,h] (KiCad 3D: +Y up)."""
    ents = []

    def e(s):
        ents.append(s)
        return len(ents)

    P = [(x, y, z) for z in (0.0, h) for (x, y) in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    cp = [e(f"CARTESIAN_POINT('',({x:.4f},{y:.4f},{z:.4f}))") for x, y, z in P]
    vp = [e(f"VERTEX_POINT('',#{c})") for c in cp]
    edges = {}

    def edge(a, b):
        if (a, b) in edges:
            return edges[(a, b)], True
        if (b, a) in edges:
            return edges[(b, a)], False
        pa, pb = P[a], P[b]
        d = [pb[k] - pa[k] for k in range(3)]
        n = sum(v * v for v in d) ** 0.5
        di = e(f"DIRECTION('',({d[0] / n:.6f},{d[1] / n:.6f},{d[2] / n:.6f}))")
        ve = e(f"VECTOR('',#{di},{n:.4f})")
        ln = e(f"LINE('',#{cp[a]},#{ve})")
        ec = e(f"EDGE_CURVE('',#{vp[a]},#{vp[b]},#{ln},.T.)")
        edges[(a, b)] = ec
        return ec, True

    # vertex loops counter-clockwise seen from outside, with the outward normal
    faces = [((0, 3, 2, 1), (0, 0, -1)), ((4, 5, 6, 7), (0, 0, 1)), ((0, 1, 5, 4), (0, -1, 0)),
             ((1, 2, 6, 5), (1, 0, 0)), ((2, 3, 7, 6), (0, 1, 0)), ((3, 0, 4, 7), (-1, 0, 0))]
    fids = []
    for loop, nrm in faces:
        oes = []
        for i in range(4):
            ec, same = edge(loop[i], loop[(i + 1) % 4])
            oes.append(e(f"ORIENTED_EDGE('',*,*,#{ec},{'.T.' if same else '.F.'})"))
        el = e("EDGE_LOOP('',(" + ",".join(f"#{o}" for o in oes) + "))")
        fb = e(f"FACE_OUTER_BOUND('',#{el},.T.)")
        org = e(f"CARTESIAN_POINT('',({P[loop[0]][0]:.4f},{P[loop[0]][1]:.4f},{P[loop[0]][2]:.4f}))")
        nd = e(f"DIRECTION('',({nrm[0]}.,{nrm[1]}.,{nrm[2]}.))")
        ref = (1, 0, 0) if nrm[0] == 0 else (0, 1, 0)
        rd = e(f"DIRECTION('',({ref[0]}.,{ref[1]}.,{ref[2]}.))")
        ax = e(f"AXIS2_PLACEMENT_3D('',#{org},#{nd},#{rd})")
        pl = e(f"PLANE('',#{ax})")
        fids.append(e(f"ADVANCED_FACE('',(#{fb}),#{pl},.T.)"))
    sh = e("CLOSED_SHELL('',(" + ",".join(f"#{f}" for f in fids) + "))")
    so = e(f"MANIFOLD_SOLID_BREP('{name}',#{sh})")
    o = e("CARTESIAN_POINT('',(0.,0.,0.))")
    z = e("DIRECTION('',(0.,0.,1.))")
    x = e("DIRECTION('',(1.,0.,0.))")
    ax = e(f"AXIS2_PLACEMENT_3D('',#{o},#{z},#{x})")
    lu = e("( LENGTH_UNIT() NAMED_UNIT(*) SI_UNIT(.MILLI.,.METRE.) )")
    au = e("( NAMED_UNIT(*) PLANE_ANGLE_UNIT() SI_UNIT($,.RADIAN.) )")
    su = e("( NAMED_UNIT(*) SI_UNIT($,.STERADIAN.) SOLID_ANGLE_UNIT() )")
    un = e(f"UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-07),#{lu},'distance_accuracy_value','')")
    ctx = e(f"( GEOMETRIC_REPRESENTATION_CONTEXT(3) GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((#{un})) "
            f"GLOBAL_UNIT_ASSIGNED_CONTEXT((#{lu},#{au},#{su})) REPRESENTATION_CONTEXT('',''))")
    rep = e(f"ADVANCED_BREP_SHAPE_REPRESENTATION('',(#{so},#{ax}),#{ctx})")
    ac = e("APPLICATION_CONTEXT('automotive_design')")
    e(f"APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,#{ac})")
    pc = e(f"PRODUCT_CONTEXT('',#{ac},'mechanical')")
    pr = e(f"PRODUCT('{name}','{name}','',(#{pc}))")
    e(f"PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,(#{pr}))")
    pf = e(f"PRODUCT_DEFINITION_FORMATION('','',#{pr})")
    pdc = e(f"PRODUCT_DEFINITION_CONTEXT('part definition',#{ac},'design')")
    pd = e(f"PRODUCT_DEFINITION('design','',#{pf},#{pdc})")
    ps = e(f"PRODUCT_DEFINITION_SHAPE('','',#{pd})")
    e(f"SHAPE_DEFINITION_REPRESENTATION(#{ps},#{rep})")
    body = "\n".join(f"#{i}={s};" for i, s in enumerate(ents, 1))
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write("ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('NB3 envelope box'),'2;1');\n"
                f"FILE_NAME('{name}.step','',(''),(''),'nb3 box_models','','');\n"
                "FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\nENDSEC;\nDATA;\n"
                f"{body}\nENDSEC;\nEND-ISO-10303-21;\n")


def main():
    os.makedirs(OUT, exist_ok=True)
    for fpid, h in HEIGHTS.items():
        lib, name = fpid.split(":")
        path = os.path.join(HW, "lib", "NB3.pretty") if lib == "NB3" else os.path.join(KICAD_FP, lib + ".pretty")
        fp = pcbnew.FootprintLoad(path, name)
        x0, y0, x1, y1 = fab_box(fp)
        fn = model_name(fp)
        # footprint Y grows down, the 3D model's Y grows up
        step_box(os.path.join(OUT, fn), name, x0, -y1, x1, -y0, h)
        print(f"{fn}: {x1 - x0:.2f} x {y1 - y0:.2f} x {h} mm")


if __name__ == "__main__":
    main()
