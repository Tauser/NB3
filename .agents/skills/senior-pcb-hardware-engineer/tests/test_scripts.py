"""Tests for the harness scripts. Run from the skill folder:
    python -m unittest discover -s tests -v
"""
from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SCRIPTS = os.path.join(ROOT, "scripts")
FIX = os.path.join(HERE, "fixtures")
sys.path.insert(0, SCRIPTS)

from hwlib import calc, gerber, kicad, netlist, profiles, sexpr, tables  # noqa: E402
from hwlib.report import InputError  # noqa: E402


def run(script: str, *args: str) -> tuple[int, dict]:
    proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, script), *args], capture_output=True, text=True, encoding="utf-8")
    try:
        data = json.loads(proc.stdout) if proc.stdout.strip().startswith("{") else {"stdout": proc.stdout, "stderr": proc.stderr}
    except json.JSONDecodeError:
        data = {"stdout": proc.stdout, "stderr": proc.stderr}
    return proc.returncode, data


def checks(report: dict, severity: str | None = None) -> set[str]:
    return {f["check"] for f in report.get("findings", []) if severity is None or f["severity"] == severity}


class TestCalc(unittest.TestCase):
    def test_ipc2221_matches_mcp_reference(self):
        # eda-agent pcb_calc_track_current_capacity: 20 mil, 1 oz, external, 10 C -> 1.464 A
        self.assertAlmostEqual(calc.ipc2221_current_a(20 * 0.0254, 1, 10, "external"), 1.464, places=2)

    def test_width_is_inverse_of_current(self):
        w = calc.ipc2221_width_mm(2.0, 1, 10, "internal")
        self.assertAlmostEqual(calc.ipc2221_current_a(w, 1, 10, "internal"), 2.0, places=6)

    def test_resistance_and_via(self):
        # 100 mm x 1 mm, 1 oz at 20 C: rho*L/(w*t) = 1.724e-8*0.1/(1e-3*35e-6) = 49.3 mOhm
        self.assertAlmostEqual(calc.copper_resistance_ohm(100, 1.0, 1.0), 0.04926, places=4)
        self.assertGreater(calc.via_resistance_ohm(0.3), 0)
        with self.assertRaises(ValueError):
            calc.via_resistance_ohm(0.01, plating_um=20)
        self.assertAlmostEqual(calc.ldo_dissipation_w(5.0, 3.3, 0.2, 0.001), 0.345, places=6)
        with self.assertRaises(ValueError):
            calc.ldo_dissipation_w(3.0, 3.3, 0.1)


class TestParsers(unittest.TestCase):
    def test_designator_ranges(self):
        self.assertEqual(tables.expand_designators("R1, R2 C3-C5"), ["R1", "R2", "C3", "C4", "C5"])
        self.assertEqual(tables.expand_designators("C3-5"), ["C3", "C4", "C5"])

    def test_altium_bom_with_preamble(self):
        items = tables.read_bom(os.path.join(FIX, "bom_altium.csv"))
        self.assertEqual(items[1]["designators"], ["C1", "C2", "C3"])
        self.assertEqual(items[0]["mpn"], "RC0603FR-0710KL")
        self.assertTrue(items[4]["dnp"])

    def test_pnp_units(self):
        parts = tables.read_pnp(os.path.join(FIX, "pnp_old.csv"))
        self.assertEqual(parts[0]["x"], 10.0)
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "p.csv")
            open(p, "w").write("Designator,Mid X,Mid Y,Layer,Rotation\nR1,100mil,200,B,270\n")
            r = tables.read_pnp(p, "mil")[0]
            self.assertAlmostEqual(r["x"], 2.54)
            self.assertAlmostEqual(r["y"], 5.08)
            self.assertEqual(r["side"], "bottom")

    def test_sexpr_errors(self):
        with self.assertRaises(InputError):
            sexpr.parse("(a (b)")
        with self.assertRaises(InputError):
            sexpr.parse('(a "unterminated)')

    def test_kicad_board(self):
        b = kicad.read_board(os.path.join(FIX, "board.kicad_pcb"))
        self.assertEqual(len(b["components"]), 3)
        r1 = next(c for c in b["components"] if c["designator"] == "R1")
        pad1 = next(p for p in r1["pads"] if p["number"] == "1")
        # R1 rotated 90 deg at (10,10): local (-0.8, 0) -> (10, 10.8) in KiCad's Y-down frame
        self.assertAlmostEqual(pad1["x"], 10.0, places=6)
        self.assertAlmostEqual(pad1["y"], 10.8, places=6)
        self.assertEqual(b["outline"], {"min_x": 0.0, "min_y": 0.0, "max_x": 40.0, "max_y": 20.0})
        self.assertEqual(b["tracks"][0]["net"], "+3V3")

    def test_netlist_formats(self):
        n = netlist.read(os.path.join(FIX, "ref.net"))
        self.assertEqual(n["nets"]["EN"], {"U1.3", "R1.1"})
        self.assertEqual(n["components"]["R1"]["value"], "10k")
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "k.net")
            open(p, "w").write('(export (version "E") (components (comp (ref "R1") (value "1k"))) '
                               '(nets (net (code "1") (name "A") (node (ref "R1") (pin "1")))))')
            k = netlist.read(p)
            self.assertEqual(k["nets"]["A"], {"R1.1"})

    def test_gerber_and_excellon(self):
        g = gerber.read_gerber(os.path.join(FIX, "gerber_ok", "b-F_Cu.gbr"))
        self.assertEqual(g["role"], "copper_top")
        self.assertEqual(g["draw_apertures"], ["10"])
        self.assertEqual(g["flash_apertures"], ["11"])
        self.assertAlmostEqual(g["apertures"]["10"]["min_dim_mm"], 0.2)
        d = gerber.read_excellon(os.path.join(FIX, "gerber_ok", "b-PTH.drl"))
        self.assertEqual(d["tools"], {"1": 0.3, "2": 1.0})
        self.assertEqual(d["hits"], {"1": 2, "2": 1})
        self.assertTrue(d["plated"])
        self.assertEqual(gerber.classify("x.GTL"), "copper_top")
        self.assertEqual(gerber.classify("x.G2"), "copper_inner")

    def test_profiles(self):
        jlc = profiles.load("jlcpcb")
        lim2, _, p2 = profiles.effective(jlc, None, 2)
        lim4, _, _ = profiles.effective(jlc, None, 4)
        self.assertEqual(lim2["min_track_mm"], 0.10)
        self.assertEqual(lim4["min_track_mm"], 0.09)
        self.assertEqual(p2, [])
        bad = {"kind": "design-class", "design_targets": {"min_track_mm": 0.05}}
        _, _, problems = profiles.effective(jlc, bad, 2)
        self.assertTrue(problems)
        with self.assertRaises(InputError):
            profiles.effective(profiles.load("rf-design"), None, 2)


class TestAuditBom(unittest.TestCase):
    def test_findings(self):
        code, r = run("audit_bom.py", os.path.join(FIX, "bom_altium.csv"))
        self.assertEqual(code, 1)
        errs = checks(r, "error")
        self.assertIn("duplicate_designator", errs)   # R2 twice
        self.assertIn("quantity_mismatch", errs)      # D1 qty 2
        self.assertIn("missing_mpn", errs)            # D1
        self.assertIn("lifecycle", errs)              # NRND
        self.assertIn("small_passive", checks(r, "warning"))  # C0402
        self.assertIn("dnp", checks(r, "info"))

    def test_small_ok_and_clean(self):
        code, r = run("audit_bom.py", os.path.join(FIX, "bom_jlc.csv"))
        self.assertEqual(code, 0, r)
        self.assertEqual(r["metrics"]["fitted_parts"], 6)

    def test_missing_file(self):
        code, _ = run("audit_bom.py", os.path.join(FIX, "nope.csv"))
        self.assertEqual(code, 2)


class TestPlacement(unittest.TestCase):
    def test_pnp(self):
        code, r = run("analyze_placement.py", os.path.join(FIX, "pnp_old.csv"), "--outline", "0,0,50,30")
        self.assertEqual(code, 1)
        self.assertIn("duplicate_position", checks(r, "error"))
        self.assertIn("non_orthogonal_rotation", checks(r, "warning"))
        near = [f for f in r["findings"] if f["check"] == "near_edge"]
        self.assertEqual([f["location"] for f in near], ["C3"])  # J1 is a connector: exempt

    def test_kicad_decoupling_and_hpwl(self):
        code, r = run("analyze_placement.py", os.path.join(FIX, "board.kicad_pcb"))
        self.assertEqual(code, 0, r)
        self.assertIsNotNone(r["metrics"]["hpwl_total_mm"])
        d = r["metrics"]["decoupling_distance"]
        self.assertTrue(any(x["cap_pad"] == "C1.1" and x["nearest_ic_pin"] == "U1.1" for x in d))

    def test_bad_outline(self):
        code, _ = run("analyze_placement.py", os.path.join(FIX, "pnp_old.csv"), "--outline", "1,2")
        self.assertEqual(code, 2)


class TestRouting(unittest.TestCase):
    def test_geometry_and_profile(self):
        code, r = run("analyze_routing.py", os.path.join(FIX, "board.kicad_pcb"), "--profile", "jlcpcb", "--layers", "2")
        self.assertEqual(code, 1)
        errs, warns, infos = checks(r, "error"), checks(r, "warning"), checks(r, "info")
        self.assertIn("track_width", errs)            # 0.08 mm < 0.10 fab limit
        self.assertNotIn("track_width", warns)        # 0.20/0.25 mm meet the 0.15 mm target
        self.assertIn("via_pad", warns)               # 0.4 mm pad < 0.6 mm target, >= 0.25 limit
        self.assertIn("acute_angle", warns)           # SIG hairpin
        self.assertIn("dangling_end", warns)          # SIG branch to (21,14)
        self.assertIn("via_without_track", warns)     # SIG via at (35,15)
        self.assertIn("via_drill", warns)             # 0.2 < 0.3 target
        self.assertIn("any_angle_segment", infos)
        self.assertIn("short_segment", infos)
        self.assertIn("width_transition", infos)
        self.assertGreater(r["metrics"]["total_length_mm"], 0)

    def test_classes(self):
        with tempfile.TemporaryDirectory() as d:
            c = os.path.join(d, "c.json")
            json.dump({"classes": {"POWER": {"patterns": ["^\\+3V3$"], "min_width_mm": 0.3}}}, open(c, "w"))
            code, r = run("analyze_routing.py", os.path.join(FIX, "board.kicad_pcb"), "--classes", c)
            self.assertIn("class_width", checks(r, "error"))
            self.assertIn("POWER", r["metrics"]["length_by_class_mm"])


class TestAuditPcb(unittest.TestCase):
    def test_combined(self):
        code, r = run("audit_pcb.py", os.path.join(FIX, "board.kicad_pcb"), "--profile", "jlcpcb",
                      "--reference-netlist", os.path.join(FIX, "board.kicad_pcb"))
        self.assertEqual(code, 1)
        self.assertTrue(r["metrics"]["netlist"]["electrically_identical"])
        self.assertTrue(any(c.startswith("routing.") for c in checks(r)))

    def test_rejects_altium_binary(self):
        code, _ = run("audit_pcb.py", "board.PcbDoc")
        self.assertEqual(code, 2)


class TestNetlistCompare(unittest.TestCase):
    def test_identical(self):
        code, r = run("compare_netlists.py", os.path.join(FIX, "ref.net"), os.path.join(FIX, "ref.net"))
        self.assertEqual(code, 0)
        self.assertTrue(r["metrics"]["electrically_identical"])

    def test_rename_and_change(self):
        code, r = run("compare_netlists.py", os.path.join(FIX, "ref.net"), os.path.join(FIX, "cand.net"))
        self.assertEqual(code, 1)
        self.assertIn("net_renamed", checks(r, "warning"))   # EN -> ENABLE
        self.assertIn("net_changed", checks(r, "error"))     # VIN lost C1.1
        self.assertIn("net_added", checks(r, "error"))       # VCAP


class TestPowerBudget(unittest.TestCase):
    def test_example(self):
        code, r = run("estimate_power_budget.py", os.path.join(ROOT, "templates", "power-budget.example.json"))
        peak = r["metrics"]["scenarios"]["peak"]
        # 1V8 LDO: 0.08 A out + 0.1 mA Iq; dissipation (3.3-1.8)*0.08 + 3.3*1e-4
        self.assertAlmostEqual(peak["1V8"]["dissipation_w"], 0.1203, places=4)
        # 3V3 buck: (0.5 + 0.0801 A) * 3.3 / 0.88 / 5.0
        self.assertAlmostEqual(peak["3V3"]["current_a"], 0.5801, places=4)
        exp_vsys = 1.8 + 0.5801 * 3.3 / 0.88 / 5.0
        self.assertAlmostEqual(peak["VSYS"]["current_a"], exp_vsys, places=3)
        self.assertIn(code, (0, 1))

    def test_overload_and_cycle(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "b.json")
            json.dump({"sources": [{"id": "S", "voltage": 5, "max_current": 0.5}],
                       "rails": [{"id": "A", "from": "S", "type": "ldo", "voltage": 3.3, "max_current": 1}],
                       "loads": [{"id": "L", "rail": "A", "avg": 0.2, "peak": 0.6}]}, open(p, "w"))
            code, r = run("estimate_power_budget.py", p)
            self.assertEqual(code, 1)
            self.assertIn("over_limit", checks(r, "error"))
            json.dump({"sources": [{"id": "S", "voltage": 5}],
                       "rails": [{"id": "A", "from": "B", "type": "switch", "voltage": 5}, {"id": "B", "from": "A", "type": "switch", "voltage": 5}],
                       "loads": []}, open(p, "w"))
            code, _ = run("estimate_power_budget.py", p)
            self.assertEqual(code, 2)


class TestManufacturing(unittest.TestCase):
    def test_ok_set(self):
        code, r = run("validate_manufacturing.py", os.path.join(FIX, "gerber_ok"), "--profile", "jlcpcb")
        self.assertEqual(code, 0, r)
        self.assertEqual(r["metrics"]["min_drawn_copper_mm"], 0.2)

    def test_thin_set(self):
        code, r = run("validate_manufacturing.py", os.path.join(FIX, "gerber_thin"), "--profile", "jlcpcb")
        self.assertEqual(code, 1)
        errs = checks(r, "error")
        self.assertIn("min_drawn_copper", errs)   # 0.08 < 0.10
        self.assertIn("min_plated_drill", errs)   # 0.12 < 0.15
        self.assertIn("min_silk_line", errs)      # 0.10 < 0.15

    def test_missing_layers_for_4l(self):
        code, r = run("validate_manufacturing.py", os.path.join(FIX, "gerber_ok"), "--profile", "jlcpcb", "--layers", "4")
        self.assertIn("inner_layer_count", checks(r, "error"))

    def test_unknown_limits_reported(self):
        code, r = run("validate_manufacturing.py", os.path.join(FIX, "gerber_ok"), "--profile", "eurocircuits")
        self.assertIn("min_drawn_copper_limit_unknown", checks(r, "info"))


class TestRelease(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        shutil.copytree(os.path.join(FIX, "release"), self.tmp, dirs_exist_ok=True)
        shutil.copytree(os.path.join(FIX, "gerber_ok"), os.path.join(self.tmp, "gerber"), dirs_exist_ok=True)
        self.manifest = os.path.join(self.tmp, "manifest.json")
        json.dump({"board": "DEMO", "revision": "A", "artifacts": [
            {"role": "gerber", "path": "gerber/", "required": True},
            {"role": "bom", "path": "bom.csv", "required": True},
            {"role": "pnp", "path": "pnp.csv", "required": True}],
            "dnp": ["C9"], "open_issues": [], "approvals": [{"by": "lead", "date": "2026-12-01"}]}, open(self.manifest, "w"))

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def test_hash_cycle(self):
        code, r = run("validate_release.py", self.manifest, "--write-hashes")
        self.assertEqual(code, 0, r)
        code, r = run("validate_release.py", self.manifest)
        self.assertEqual(code, 0, r)
        open(os.path.join(self.tmp, "bom.csv"), "a").write("\n")
        code, r = run("validate_release.py", self.manifest)
        self.assertIn("hash_mismatch", checks(r, "error"))

    def test_consistency_and_blockers(self):
        m = json.load(open(self.manifest))
        m["open_issues"] = [{"id": "X", "severity": "P1", "title": "short", "open": True}]
        json.dump(m, open(self.manifest, "w"))
        with open(os.path.join(self.tmp, "pnp.csv"), "a") as fh:
            fh.write("R99,1,1,T,0\n")
        code, r = run("validate_release.py", self.manifest)
        errs = checks(r, "error")
        self.assertIn("pnp_not_in_bom", errs)
        self.assertIn("blocking_issue", errs)
        self.assertEqual(code, 1)


class TestRevisions(unittest.TestCase):
    def test_pnp_and_bom_diff(self):
        code, r = run("compare_revisions.py", "--pnp", os.path.join(FIX, "pnp_old.csv"), os.path.join(FIX, "pnp_new.csv"),
                      "--bom", os.path.join(FIX, "bom_jlc.csv"), os.path.join(FIX, "release", "bom.csv"))
        self.assertEqual(code, 0)
        p = r["metrics"]["pnp"]
        self.assertEqual((p["moved"], p["rotated"], p["side_changed"], p["added"]), (1, 1, 1, 1))
        self.assertIn("bom_added", checks(r))

    def test_needs_input(self):
        code, _ = run("compare_revisions.py")
        self.assertEqual(code, 2)


class TestQualityScore(unittest.TestCase):
    def test_example_blocked_and_coverage(self):
        code, r = run("quality_score.py", os.path.join(ROOT, "templates", "review-input.example.json"))
        self.assertEqual(r["metrics"]["result"], "INCOMPLETE")
        self.assertLess(r["metrics"]["coverage"], 1)
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "q.json")
            json.dump({"criteria": [{"domain": "electrical", "name": "x", "score": 5, "status": "verified", "evidence": "INSP"}],
                       "issues": [{"id": "1", "severity": "P0", "title": "fire", "open": True}]}, open(p, "w"))
            code, r = run("quality_score.py", p)
            self.assertEqual(r["metrics"]["result"], "BLOCKED")
            self.assertEqual(code, 1)

    def test_unverified_scores_zero(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "q.json")
            crit = [{"domain": dom, "name": dom, "score": 5, "status": "verified", "evidence": "INSP"}
                    for dom in ("electrical", "power", "si_emc", "components", "placement_routing", "dfm_dfa",
                                "mechanical_thermal", "test_service", "silkscreen_identity")]
            json.dump({"criteria": crit}, open(p, "w"))
            _, r = run("quality_score.py", p)
            self.assertEqual((r["metrics"]["score"], r["metrics"]["coverage"], r["metrics"]["result"]), (100.0, 1.0, "SCORED"))
            crit[0]["status"] = "not_verified"
            json.dump({"criteria": crit}, open(p, "w"))
            _, r = run("quality_score.py", p)
            self.assertEqual(r["metrics"]["score"], 80.0)
            crit[1]["evidence"] = ""
            json.dump({"criteria": crit}, open(p, "w"))
            code, r = run("quality_score.py", p)
            self.assertIn("no_evidence", checks(r, "error"))


class TestFootprints(unittest.TestCase):
    def test_spec_mismatch(self):
        code, r = run("validate_footprints.py", os.path.join(FIX, "fp_sot23.kicad_mod"), "--spec", os.path.join(FIX, "spec_sot23.json"))
        self.assertEqual(code, 1)
        sizes = [f for f in r["findings"] if f["check"] == "pad_size"]
        self.assertEqual(len(sizes), 1)  # pad 3 h=1.0 vs 1.2

    def test_structural(self):
        code, r = run("validate_footprints.py", os.path.join(FIX, "fp_bad.kicad_mod"))
        errs = checks(r, "error")
        self.assertIn("no_courtyard", errs)
        self.assertIn("tht_without_drill", errs)
        self.assertIn("no_pin1", checks(r, "warning"))


class TestCapabilityMatrix(unittest.TestCase):
    def test_snapshot(self):
        proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, "build_capability_matrix.py"),
                               os.path.join(ROOT, "references", "data", "altium-tool-catalog.json"), "--format", "json"],
                              capture_output=True, text=True, encoding="utf-8")
        self.assertEqual(proc.returncode, 0, proc.stderr)
        m = json.loads(proc.stdout)
        self.assertEqual(m["count"], 732)
        self.assertEqual(m["by_maturity"]["offline"], 82)

    def test_bad_catalog(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "c.json")
            json.dump({"x": 1}, open(p, "w"))
            proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, "build_capability_matrix.py"), p], capture_output=True, text=True)
            self.assertEqual(proc.returncode, 2)


class TestInstallSkill(unittest.TestCase):
    def test_dry_run_and_apply(self):
        with tempfile.TemporaryDirectory() as repo:
            proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, "install_skill.py"), "claude-project", "--repo", repo],
                                  capture_output=True, text=True)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertIn("dry run", proc.stdout)
            self.assertFalse(os.path.exists(os.path.join(repo, ".claude")))
            proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, "install_skill.py"), "claude-project", "--repo", repo, "--apply"],
                                  capture_output=True, text=True)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            dst = os.path.join(repo, ".claude", "skills", "senior-pcb-hardware-engineer", "SKILL.md")
            self.assertTrue(os.path.isfile(dst))
            self.assertTrue(os.path.isfile(os.path.join(repo, ".claude", "agents", "hardware-qa-reviewer.md")))
            proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, "install_skill.py"), "claude-project", "--repo", repo],
                                  capture_output=True, text=True)
            self.assertIn("up to date", proc.stdout)
            open(dst, "a").write("local edit\n")
            proc = subprocess.run([sys.executable, os.path.join(SCRIPTS, "install_skill.py"), "claude-project", "--repo", repo, "--apply"],
                                  capture_output=True, text=True)
            self.assertEqual(proc.returncode, 1)
            self.assertIn("DIFFERS", proc.stdout)

    def test_stub_points_to_canonical(self):
        inst = os.path.join(SCRIPTS, "install_skill.py")
        with tempfile.TemporaryDirectory() as repo:
            proc = subprocess.run([sys.executable, inst, "claude-project", "--repo", repo, "--stub", "--apply"],
                                  capture_output=True, text=True)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            skill = os.path.join(repo, ".claude", "skills", "senior-pcb-hardware-engineer")
            self.assertEqual(os.listdir(skill), ["SKILL.md"])
            text = open(os.path.join(skill, "SKILL.md"), encoding="utf-8").read()
            self.assertTrue(text.startswith("---\nname: senior-pcb-hardware-engineer\n"))
            self.assertIn("Canonical definition:", text)
            agent = open(os.path.join(repo, ".claude", "agents", "pcb-layout-engineer.md"), encoding="utf-8").read()
            self.assertIn("name: pcb-layout-engineer", agent)
            proc = subprocess.run([sys.executable, inst, "claude-project", "--repo", repo, "--stub"],
                                  capture_output=True, text=True)
            self.assertNotIn("would stub", proc.stdout)
            proc = subprocess.run([sys.executable, inst, "codex-user", "--stub"], capture_output=True, text=True)
            self.assertEqual(proc.returncode, 2)


class TestAltiumLayout(unittest.TestCase):
    """eda-agent replies saved from a disposable Altium board -> neutral board -> v2 checks."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        cls.board = os.path.join(cls.tmp, "board.json")
        code, r = run("altium_to_neutral.py", os.path.join(FIX, "altium_sandbox_bundle.json"), "-o", cls.board)
        assert code == 0, r
        cls.conv = r
        cls.data = json.load(open(cls.board, encoding="utf-8"))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def write(self, name: str, obj) -> str:
        p = os.path.join(self.tmp, name)
        json.dump(obj, open(p, "w", encoding="utf-8"))
        return p

    def moved(self, name: str, ref: str, x: float, y: float) -> str:
        b = json.loads(json.dumps(self.data))
        for c in b["components"]:
            if c["designator"] == ref:
                dx, dy = x - c["x"], y - c["y"]
                c["x"], c["y"] = x, y
                for p in c["pads"]:
                    p["x"] += dx
                    p["y"] += dy
                c.pop("bbox", None)
        return self.write(name, b)

    def test_conversion_units_and_filtering(self):
        self.assertEqual(self.conv["metrics"], {"components": 11, "pads": 36, "tracks": 24, "arcs": 0, "vias": 5, "outline": True})
        u1 = next(c for c in self.data["components"] if c["designator"] == "U1")
        self.assertAlmostEqual(u1["x"], 866.14 * 0.0254, places=4)
        self.assertIn("bbox", u1)
        self.assertNotIn("TopOverlay", {t["layer"] for t in self.data["tracks"]})  # footprint silk dropped
        v = self.data["vias"][0]
        self.assertAlmostEqual(v["diameter"], 24 * 0.0254, places=4)
        self.assertAlmostEqual(self.data["outline"]["max_x"], 50.0, places=2)

    def test_bad_bundle_is_input_error(self):
        code, _ = run("altium_to_neutral.py", self.write("bad.json", {"components": {"error": "no board"}}), "-o", os.path.join(self.tmp, "x.json"))
        self.assertEqual(code, 2)

    def test_layout_rules_find_seeded_defects(self):
        rules = {"power_paths": [{"net": "VIN", "source": ["J1.1"], "loads": {"U1.5": 1.0}},
                                 {"net": "V3V3", "source": ["U2.1"], "loads": {"C2.1": 0.2, "U1.1": 0.1}}],
                 "blocks": [{"id": "BR-01", "kind": "near", "a": "C3", "b": "U2.5", "max_mm": 2}],
                 "thermal_pads": {"pads": ["U1.11"]},
                 "keepouts": [{"id": "KO-test", "rect": [13, 14, 17, 17], "forbid": ["via", "track"]}],
                 "net_roles": {"noisy": ["SW2"], "sensitive": ["V3V3"], "min_gap_mm": 0.5}}
        code, r = run("check_layout_rules.py", self.board, "--rules", self.write("rules.json", rules))
        self.assertEqual(code, 1)
        by = {}
        for f in r["findings"]:
            by.setdefault(f["check"], []).append(f)
        pw = {(f["check"], f["severity"]) for f in by["PW-001"] if f["location"].startswith("track")}
        self.assertIn(("PW-001", "error"), pw)                          # 6 mil carries ~0.6 A, 1 A flows
        v3 = [f for f in by["PW-005"] if f["location"] == "U1.1"]
        self.assertEqual(v3[0]["severity"], "error")                    # U1.1 has no copper to the V3V3 source
        self.assertEqual(by["BR-01"][0]["severity"], "error")
        self.assertIn("C3", {f["location"] for f in by["DC-001"]})
        self.assertEqual([f["location"] for f in by["DC-002"]], ["U2"])  # V1V8 pin has no cap near
        self.assertEqual(by["TP-001"][0]["data"]["vias"], 1)
        self.assertEqual(by["VP-001"][0]["data"]["pad"], "C4.2")        # GND via inside a 0603 pad
        self.assertTrue(by["KO-001"])
        self.assertIn("NS-001", by)                                        # SW2 track crosses the V3V3 stub

    def test_layout_rules_unknown_pin_is_input_error(self):
        code, _ = run("check_layout_rules.py", self.board, "--rules",
                      self.write("r2.json", {"blocks": [{"kind": "near", "a": "C99", "b": "U2", "max_mm": 1}]}))
        self.assertEqual(code, 2)

    def test_compare_layouts_tiers(self):
        better = self.moved("candA.json", "C3", 36.0, 18.0)
        overlap = self.moved("candB.json", "C3", 36.0, 15.0)
        locked = self.moved("candC.json", "J1", 6.0, 15.0)
        pairs = self.write("pairs.json", {"locked": ["J1"], "critical": [{"a": "C3", "b": "U2.5"}]})
        code, r = run("compare_layouts.py", self.board, better, overlap, locked, "--pairs", pairs)
        self.assertEqual(code, 0)
        self.assertEqual(r["metrics"]["verdict"], "adopt_candidate")
        self.assertEqual(r["metrics"]["winner"], better)
        infeasible = {f["location"]: f["message"] for f in r["findings"] if f["check"] == "tier0_infeasible"}
        self.assertIn("overlaps", infeasible[overlap])
        self.assertIn("locked part J1 moved", infeasible[locked])
        code, r = run("compare_layouts.py", self.board, self.board)
        self.assertEqual(r["metrics"]["verdict"], "keep_baseline")  # a tie keeps the baseline

    def test_connectivity_snapshot_contracts_and_diff(self):
        snap = os.path.join(self.tmp, "snap.json")
        code, r = run("connectivity_snapshot.py", self.board, "--save", snap)
        self.assertEqual(code, 0)
        self.assertEqual(r["metrics"]["unconnected"], ["U2.4"])
        b = json.loads(json.dumps(self.data))
        next(p for c in b["components"] if c["designator"] == "C4" for p in c["pads"] if p["number"] == "1")["net"] = "V1V8"
        contracts = self.write("c.json", {"U2.4": {"nc": "LDO NC pin"}, "U1.11": "GND", "C4.1": "V3V3", "U2.2": {"nc": ""}})
        code, r = run("connectivity_snapshot.py", self.write("b2.json", b), "--before", snap, "--contracts", contracts)
        self.assertEqual(code, 1)
        self.assertFalse(r["metrics"]["unchanged"])
        self.assertEqual(checks(r, "error"), {"pin_net_changed", "contract_net_violated", "contract_nc_without_reason"})

    def test_fix_loop_before_after(self):
        """Live fix loop on the sandbox: C3 moved to U2.5, VIN widened with necks into U1, via out of C4.2."""
        after = os.path.join(self.tmp, "after.json")
        code, _ = run("altium_to_neutral.py", os.path.join(FIX, "altium_sandbox_after_bundle.json"), "-o", after)
        self.assertEqual(code, 0)
        rules = self.write("rules_fix.json", {"power_paths": [{"net": "VIN", "source": ["J1.1"], "loads": {"U1.5": 0.5}}],
                                              "blocks": [{"id": "BR-01", "kind": "near", "a": "C3", "b": "U2.5", "max_mm": 2}]})
        _, before_r = run("check_layout_rules.py", self.board, "--rules", rules)
        _, after_r = run("check_layout_rules.py", after, "--rules", rules)
        self.assertIn("BR-01", checks(before_r))
        self.assertNotIn("BR-01", checks(after_r))
        vp = lambda r: {f["data"]["pad"] for f in r["findings"] if f["check"] == "VP-001"}  # noqa: E731
        self.assertIn("C4.2", vp(before_r))
        self.assertEqual(vp(after_r), {"U1.11"})  # EP of 3.96 mm2 is under the 4 mm2 auto threshold: declare it
        sev = lambda r, c: {f["severity"] for f in r["findings"] if f["check"] == c}  # noqa: E731
        self.assertIn("warning", sev(before_r, "PW-001"))               # 6 mil at 0.5 A: 82 % of its rating
        self.assertEqual(sev(after_r, "PW-001"), {"info"})
        self.assertEqual(sev(after_r, "PW-002"), {"info"})              # 8 mil neck at 0.5 A is fine...
        rules_hi = self.write("rules_hi.json", {"power_paths": [{"net": "VIN", "source": ["J1.1"], "loads": {"U1.5": 1.0}}]})
        _, hi = run("check_layout_rules.py", after, "--rules", rules_hi)
        self.assertIn("error", sev(hi, "PW-002"))                       # ...but not at 1 A, short or not
        snap = os.path.join(self.tmp, "snap_before.json")
        run("connectivity_snapshot.py", self.board, "--save", snap)
        code, r = run("connectivity_snapshot.py", after, "--before", snap)
        self.assertEqual((code, r["metrics"]["unchanged"]), (0, True))
        code, r = run("compare_layouts.py", self.board, after, "--pairs",
                      self.write("p2.json", {"critical": [{"a": "C3", "b": "U2.5"}]}))
        self.assertEqual(r["metrics"]["verdict"], "adopt_candidate")

    def test_compare_netlists_reads_neutral_board(self):
        code, r = run("compare_netlists.py", self.board, self.board)
        self.assertEqual((code, r["summary"]["error"]), (0, 0))


def pad(n, x, y, layer="TopLayer", net="N", hole=0.0, w=1.0, h=1.0, shape="RECTANGLE"):
    return {"number": n, "net": net, "x": x, "y": y, "w": w, "h": h, "rotation": 0, "layer": layer,
            "smd": hole == 0, "hole": hole, "shape": shape}


def trk(x1, y1, x2, y2, w=0.5, layer="TopLayer", net="N"):
    return {"net": net, "layer": layer, "x1": x1, "y1": y1, "x2": x2, "y2": y2, "width": w}


def via(x, y, net="N", d=0.6, drill=0.3):
    return {"net": net, "x": x, "y": y, "diameter": d, "drill": drill, "layers": ["TopLayer", "BottomLayer"]}


def mini(pads, tracks, vias=(), polygons=()):
    return {"units": "mm", "components": [{"designator": "U1", "x": 0, "y": 0, "rotation": 0, "side": "top",
                                           "footprint": "", "value": "", "pads": pads}],
            "tracks": tracks, "arcs": [], "vias": list(vias), "free_pads": [], "polygons": list(polygons)}


class TestPowerNetwork(unittest.TestCase):
    """PW checks follow the current through the copper (values worked by hand)."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)

    def check(self, board, path):
        b, r = os.path.join(self.tmp, "b.json"), os.path.join(self.tmp, "r.json")
        json.dump(board, open(b, "w"))
        json.dump(dict({"resistance_temp_c": 20.0}, power_paths=[path]), open(r, "w"))
        return run("check_layout_rules.py", b, "--rules", r)

    def test_track_resistance_and_drop(self):
        # 10 mm x 0.5 mm x 35 um at 20 C = 9.851 mOhm; 1 A drops 9.85 mV
        code, r = self.check(mini([pad("1", 0, 0), pad("2", 10, 0)], [trk(0, 0, 10, 0)]),
                             {"net": "N", "source": ["U1.1"], "loads": {"U1.2": 1.0}})
        drop = next(f for f in r["findings"] if f["check"] == "PW-003")
        self.assertAlmostEqual(drop["data"]["drop_mv"], 9.85, places=2)
        self.assertEqual(code, 0)

    def test_parallel_vias_do_not_share_equally(self):
        # two vias, the second behind 3 mm of extra copper: the near one takes about two thirds
        b = mini([pad("1", 0, 0), pad("2", 10, 0, "BottomLayer")],
                 [trk(0, 0, 5, 0), trk(5, 0, 5, 3), trk(5, 0, 10, 0, layer="BottomLayer"),
                  trk(5, 3, 10, 3, layer="BottomLayer"), trk(10, 3, 10, 0, layer="BottomLayer")],
                 [via(5, 0), via(5, 3)])
        code, r = self.check(b, {"net": "N", "source": ["U1.1"], "loads": {"U1.2": 2.0}})
        vias = next(f for f in r["findings"] if f["check"] == "PW-001" and "vias" in f["data"])["data"]["vias"]
        cur = sorted(v["current_a"] for v in vias)
        self.assertAlmostEqual(cur[-1], 1.319, places=2)
        self.assertAlmostEqual(cur[0], 0.681, places=2)
        self.assertEqual(code, 1)            # both vias are above the 0.8 A rating of a 0.3 mm barrel

    def test_short_neck_is_rated_not_exempted(self):
        # 0.1 mm neck over 0.8 mm into a pad, 1 A: far above what 0.1 mm of 1 oz carries
        b = mini([pad("1", 0, 0), pad("2", 10, 0)], [trk(0, 0, 9.2, 0, 1.0), trk(9.2, 0, 10, 0, 0.1)])
        code, r = self.check(b, {"net": "N", "source": ["U1.1"], "loads": {"U1.2": 1.0}})
        neck = [f for f in r["findings"] if f["check"] == "PW-002"]
        self.assertEqual([f["severity"] for f in neck], ["error"])
        self.assertEqual(code, 1)

    def test_load_without_copper_path_is_an_error(self):
        code, r = self.check(mini([pad("1", 0, 0), pad("2", 10, 0)], [trk(0, 0, 4, 0)]),
                             {"net": "N", "source": ["U1.1"], "loads": {"U1.2": 0.1}})
        self.assertEqual((code, checks(r, "error")), (1, {"PW-005"}))

    def test_net_total_without_topology_is_not_a_verdict(self):
        code, r = self.check(mini([pad("1", 0, 0), pad("2", 10, 0)], [trk(0, 0, 10, 0, 0.1)]),
                             {"net": "N", "current_a": 3.0})
        self.assertEqual(code, 0)
        self.assertNotIn("PW-001", checks(r))
        self.assertIn("not verified", next(f for f in r["findings"] if f["check"] == "PW-005")["message"])

    def test_connector_pin_rating(self):
        b = mini([pad("1", 0, 0), pad("2", 0, 2), pad("3", 10, 0)], [trk(0, 0, 10, 0, 1.0), trk(0, 2, 0, 0, 1.0)])
        code, r = self.check(b, {"net": "N", "source": ["U1.1", "U1.2"], "loads": {"U1.3": 1.0},
                                 "connectors": {"U1": {"rating_a_per_pin": 0.6, "note": "datasheet"}}})
        pins = {f["location"]: f["severity"] for f in r["findings"] if f["check"] == "PW-004"}
        self.assertEqual(pins["U1.1"], "error")     # U1.1 sits on the path and takes nearly all of the 1 A
        self.assertEqual(pins["U1.2"], "info")


def dump(path: str, extra=()):
    """A tiny pcb_save_board_text dump: R1 (2 pads), a fiducial, a track, a via, a pour with a hole."""
    k = 393700.8       # internal units per mm
    sq = lambda x0, y0, x1, y1: {f"{a}{i}": f"{v * k:.1f}" for i, (px, py) in enumerate(((x0, y0), (x1, y0), (x1, y1), (x0, y1)))  # noqa: E731
                                 for a, v in (("MVX", px), ("MVY", py))}
    prims = [
        {"ID": 1, "TYPE": "Board", "FILENAME": path},
        {"ID": 2, "TYPE": "Comp", "DESIGNATORID": 3, "COMMENTID": 4, "LAYER": "TOP", "LOCKED": "TRUE", "X": "0mm",
         "Y": "0mm", "ROTATION": " 0.0E+0000", "PATTERN": "R0603", "SOURCEDESIGNATOR": "R1",
         "GROUPOBJECTS": [{"ID": 5}, {"ID": 6}]},
        {"ID": 3, "TYPE": "Text", "TEXT": "R1"}, {"ID": 4, "TYPE": "Text", "TEXT": "10k"},
        {"ID": 5, "TYPE": "Pad", "LAYER": "TOP", "NAME": "1", "X": "0mm", "Y": "0mm", "XSIZE": "1mm", "YSIZE": "1mm",
         "SHAPE": "RECTANGLE", "HOLESIZE": "0mm", "ROTATION": "0", "LOCKED": "FALSE"},
        {"ID": 6, "TYPE": "Pad", "LAYER": "TOP", "NAME": "2", "X": "10mm", "Y": "0mm", "XSIZE": "1mm", "YSIZE": "1mm",
         "SHAPE": "RECTANGLE", "HOLESIZE": "0mm", "ROTATION": "0", "LOCKED": "FALSE"},
        {"ID": 7, "TYPE": "Pad", "LAYER": "TOP", "NAME": "FID", "X": "20mm", "Y": "0mm", "XSIZE": "1mm", "YSIZE": "1mm",
         "SHAPE": "ROUND", "HOLESIZE": "0mm", "ROTATION": "0", "LOCKED": "TRUE"},
        {"ID": 8, "TYPE": "Track", "LAYER": "TOP", "X1": "0mm", "Y1": "0mm", "X2": "10mm", "Y2": "0mm",
         "WIDTH": "0.5mm", "LOCKED": "FALSE", "KEEPOUT": "FALSE"},
        {"ID": 9, "TYPE": "Via", "LAYER": "MULTILAYER", "X": "5mm", "Y": "0mm", "DIAMETER": "0.6mm",
         "HOLESIZE": "0.3mm", "STARTLAYER": "TOP", "ENDLAYER": "BOTTOM", "TENTINGTOP": "TRUE",
         "TENTINGBOTTOM": "TRUE", "LOCKED": "FALSE", "KEEPOUT": "FALSE"},
        {"ID": 10, "TYPE": "Net", "NAME": "N", "GROUPOBJECTS": [{"ID": 5}, {"ID": 6}, {"ID": 8}, {"ID": 9}, {"ID": 11}]},
        {"ID": 11, "TYPE": "SignalLayerPolygon", "NETID": 10, "LAYER": "BOTTOM", "NAME": "P", "LOCKED": "FALSE",
         "VX0": "4mm", "VY0": "-3mm", "VX1": "6mm", "VY1": "-3mm", "VX2": "6mm", "VY2": "3mm", "VX3": "4mm",
         "VY3": "3mm", "GROUPOBJECTS": [{"ID": 12}]},
        {"ID": 12, "TYPE": "PolyRegion", "LAYER": "BOTTOM", "MAINCONTOURVERTEXCOUNT": "4", "HOLECOUNT": "1",
         "HOLE0VERTEXCOUNT": "4", **sq(4, -3, 6, 3),
         **{f"H0{a}{i}": f"{v * k:.1f}" for i, (px, py) in enumerate(((4.5, 2), (5.5, 2), (5.5, 2.5), (4.5, 2.5)))
            for a, v in (("VX", px), ("VY", py))}},
        {"ID": 13, "TYPE": "BoardOutline", "VX0": "-5mm", "VY0": "-5mm", "VX1": "25mm", "VY1": "-5mm",
         "VX2": "25mm", "VY2": "5mm", "VX3": "-5mm", "VY3": "5mm"},
        *extra]
    return {"Primitives": prims, "StepFiles": []}


class TestCaptureAndSafety(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.pcb = os.path.join(self.tmp, "b.PcbDoc")
        open(self.pcb, "wb").write(b"pcb-v1")
        self.stats = self.w("stats.json", {"component_count": 1, "pad_count": 3, "via_count": 1, "track_count": 1,
                                           "polygon_count": 1})
        self.edited = self.w("edited.json", {"documents": []})

    def w(self, name, obj):
        p = os.path.join(self.tmp, name)
        json.dump(obj, open(p, "w"))
        return p

    def build(self, dump_obj, stats=None, out="board.json"):
        d = self.w("dump.json", dump_obj)
        return run("capture_board.py", "build", d, "--board", self.pcb, "--stats", stats or self.stats,
                   "--edited", self.edited, "-o", os.path.join(self.tmp, out))

    def test_capture_keeps_free_pads_locks_pours_and_units(self):
        code, r = self.build(dump(self.pcb))
        self.assertEqual(code, 0, r)
        b = json.load(open(os.path.join(self.tmp, "board.json")))
        self.assertEqual([p["number"] for p in b["free_pads"]], ["FID"])
        self.assertTrue(b["free_pads"][0]["locked"])
        self.assertTrue(b["components"][0]["locked"])
        self.assertEqual(b["components"][0]["pads"][1]["x"], 10.0)
        piece = b["polygons"][0]["pieces"][0]
        self.assertAlmostEqual(piece["outline"][1][0], 6.0, places=3)
        self.assertEqual(len(piece["holes"]), 1)
        self.assertEqual(b["capture"]["board_sha256"], __import__("hashlib").sha256(b"pcb-v1").hexdigest())

    def test_length_without_unit_is_refused(self):
        bad = dump(self.pcb)
        bad["Primitives"][4]["X"] = "12.5"
        code, _ = self.build(bad)
        self.assertEqual(code, 2)

    def test_incomplete_or_foreign_capture_is_refused(self):
        code, r = self.build(dump(self.pcb), stats=self.w("s2.json", {"component_count": 1, "pad_count": 4,
                             "via_count": 1, "track_count": 1, "polygon_count": 1}))
        self.assertEqual((code, checks(r, "error")), (1, {"count_mismatch"}))
        self.assertFalse(os.path.exists(os.path.join(self.tmp, "board.json")))
        code, _ = self.build(dump(os.path.join(self.tmp, "other.PcbDoc")))
        self.assertEqual(code, 2)
        missing = dump(self.pcb)
        missing["Primitives"] = [p for p in missing["Primitives"] if p["ID"] != 8]       # net lists track 8
        code, _ = self.build(missing)
        self.assertEqual(code, 2)

    def test_stale_capture_and_independent_compare(self):
        self.build(dump(self.pcb))
        board = os.path.join(self.tmp, "board.json")
        self.assertEqual(run("capture_board.py", "fresh", board)[0], 0)
        self.build(dump(self.pcb, [{"ID": 20, "TYPE": "Track", "LAYER": "TOP", "X1": "1mm", "Y1": "1mm", "X2": "2mm",
                                    "Y2": "1mm", "WIDTH": "0.2mm"}]),
                   stats=self.w("s3.json", {"component_count": 1, "pad_count": 3, "via_count": 1, "track_count": 2,
                                            "polygon_count": 1}), out="board2.json")
        code, r = run("capture_board.py", "compare", board, os.path.join(self.tmp, "board2.json"))
        self.assertEqual((code, checks(r, "error")), (1, {"capture_differs"}))
        open(self.pcb, "wb").write(b"pcb-v2")
        code, r = run("capture_board.py", "fresh", board)
        self.assertEqual((code, checks(r, "error")), (1, {"stale_capture"}))

    def test_board_state_compare_sees_every_kind_of_change(self):
        a = self.w("a.json", dump(self.pcb))
        same = dump(self.pcb)
        for p in same["Primitives"]:                       # new session: new ids, same board
            p["ID"] = p["ID"] + 1000
        for p in same["Primitives"]:
            for key in ("GROUPOBJECTS",):
                if key in p:
                    p[key] = [{"ID": m["ID"] + 1000} for m in p[key]]
            if "DESIGNATORID" in p:
                p["DESIGNATORID"] += 1000
                p["COMMENTID"] += 1000
            if "NETID" in p:
                p["NETID"] += 1000
        self.assertEqual(run("compare_board_state.py", a, self.w("same.json", same))[0], 0)
        moved = json.loads(json.dumps(same))
        next(p for p in moved["Primitives"] if p["TYPE"] == "Via")["X"] = "6mm"
        gone = {p["ID"] for p in moved["Primitives"] if p["TYPE"] == "Track"}
        moved["Primitives"] = [p for p in moved["Primitives"] if p["TYPE"] != "Track"]
        for p in moved["Primitives"]:
            if p["TYPE"] == "Net":
                p["GROUPOBJECTS"] = [m for m in p["GROUPOBJECTS"] if m["ID"] not in gone]
        code, r = run("compare_board_state.py", a, self.w("moved.json", moved))
        self.assertEqual(code, 1)
        self.assertTrue({"Via", "Track"} <= {f["location"] for f in r["findings"] if f["check"] == "state_differs"})
        self.assertIn("net_members_differ", checks(r, "error"))
        rules = self.w("r0.json", {"rules": [{"name": "Clearance", "descriptor": "10mil"}], "count": 1})
        rules2 = self.w("r1.json", {"rules": [{"name": "Clearance", "descriptor": "12mil"}], "count": 1})
        code, r = run("compare_board_state.py", a, self.w("same2.json", same), "--rules-before", rules,
                      "--rules-after", rules2)
        self.assertEqual((code, checks(r, "error")), (1, {"rule_changed"}))

    def test_guard_stops_on_every_identity_failure(self):
        rec = os.path.join(self.tmp, "id.json")
        prj = os.path.join(self.tmp, "p.PrjPcb")
        code, _ = run("guard_board.py", "record", self.pcb, "--project", prj, "--backup", os.path.join(self.tmp, "bk"), "-o", rec)
        self.assertEqual(code, 0)
        ok = dict(active={"file_path": self.pcb.upper()}, focused={"project_path": prj},
                  owners={"documents": [{"document": self.pcb, "held": True, "yours": True}]}, edited={"documents": []})

        def verify(**over):
            files = [self.w(f"{k}.json", v) for k, v in {**ok, **over}.items()]
            return run("guard_board.py", "verify", rec, "--active", files[0], "--focused", files[1],
                       "--owners", files[2], "--edited", files[3])
        self.assertEqual(verify()[0], 0)
        self.assertIn("wrong_active_document", checks(verify(active={"file_path": "x.PcbDoc"})[1], "error"))
        self.assertIn("wrong_focused_project", checks(verify(focused={"project_path": "Free Documents"})[1], "error"))
        other = {"documents": [{"document": self.pcb, "held": True, "yours": False, "session": "abc"}]}
        self.assertIn("held_by_another_session", checks(verify(owners=other)[1], "error"))
        code, r = verify(edited={"documents": [{"file_path": self.pcb, "last_edit": "12:00"}]})
        self.assertEqual((code, "unsaved_edits" in checks(r, "warning")), (0, True))
        open(self.pcb, "wb").write(b"someone saved")
        self.assertIn("board_changed_on_disk", checks(verify()[1], "error"))

    def test_missing_length_units_is_not_assumed_mil(self):
        bundle = json.load(open(os.path.join(FIX, "altium_sandbox_bundle.json")))
        res = bundle["components"].get("result", bundle["components"])
        res.pop("length_units", None)
        code, r = run("altium_to_neutral.py", self.w("nounit.json", bundle), "-o", os.path.join(self.tmp, "x.json"))
        self.assertEqual(code, 2)


class TestConnectivityReport(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)

    def report(self, board, *extra):
        p = os.path.join(self.tmp, "b.json")
        json.dump(board, open(p, "w"))
        return run("connectivity_report.py", p, *extra)

    def w(self, name, obj):
        p = os.path.join(self.tmp, name)
        json.dump(obj, open(p, "w"))
        return p

    def good(self):
        return mini([pad("1", 0, 0), pad("2", 10, 0), pad("3", 0, 5, net="M"), pad("4", 10, 5, net="M")],
                    [trk(0, 0, 10, 0), trk(0, 5, 10, 5, net="M")])

    def test_a_clean_board_passes_every_check_it_can_make(self):
        code, r = self.report(self.good())
        st = r["metrics"]["checks"]
        self.assertEqual((st["physical"], st["shorts"], st["polygons"]), ("passed",) * 3)
        self.assertEqual((st["logical"], st["sch_pcb"], st["unrouted"]), ("not_verified",) * 3)

    def test_cut_track_is_an_open_even_with_the_same_netlist(self):
        b = self.good()
        b["tracks"][0] = trk(0, 0, 6, 0)
        snap = os.path.join(self.tmp, "snap.json")
        run("connectivity_snapshot.py", self.w("good.json", self.good()), "--save", snap)
        code, r = self.report(b, "--before", snap)
        st = r["metrics"]["checks"]
        self.assertEqual((st["logical"], st["physical"]), ("passed", "failed"))     # the hash cannot see it
        self.assertEqual(code, 1)

    def test_short_between_nets(self):
        b = self.good()
        b["tracks"].append(trk(5, 0, 5, 5, net="N"))
        code, r = self.report(b)
        self.assertEqual(r["metrics"]["checks"]["shorts"], "failed")

    def test_schematic_and_unrouted_and_drc_inputs(self):
        sch = {"pins": [{"component": "U1", "pin": "1", "net": "N"}, {"component": "U1", "pin": "2", "net": "N"},
                        {"component": "U1", "pin": "3", "net": "M"}, {"component": "U1", "pin": "4", "net": "OTHER"}],
               "count": 4, "limit_hit": False}
        code, r = self.report(self.good(), "--sch-nets", self.w("sch.json", sch),
                              "--unrouted", self.w("u.json", {"unrouted_nets": ["N"], "total_unrouted": 1}),
                              "--drc", self.w("d.json", {"violations": [{"name": "Short-Circuit Constraint"}]}))
        st = r["metrics"]["checks"]
        self.assertEqual((st["sch_pcb"], st["unrouted"], st["shorts"]), ("failed",) * 3)
        code, _ = self.report(self.good(), "--sch-nets", self.w("t.json", {"pins": [], "limit_hit": True}))
        self.assertEqual(code, 2)

    def test_pour_connection_and_dead_copper(self):
        ring = [[-2, -2], [12, -2], [12, 2], [-2, 2]]
        poly = lambda net, pieces: {"name": "P", "net": net, "layer": "TopLayer", "pieces": pieces}  # noqa: E731
        board = mini([pad("1", 0, 0), pad("2", 10, 0)], [], polygons=[poly("N", [{"layer": "TopLayer", "outline": ring, "holes": []}])])
        code, r = self.report(board)
        st = r["metrics"]["checks"]
        self.assertEqual((st["physical"], st["polygons"]), ("passed", "passed"))   # joined only through the pour
        far = [[30, 30], [32, 30], [32, 32], [30, 32]]
        board["polygons"].append(poly("N", [{"layer": "TopLayer", "outline": far, "holes": []}]))
        board["polygons"].append(poly("N", []))
        code, r = self.report(board)
        self.assertEqual(r["metrics"]["checks"]["polygons"], "failed")
        self.assertEqual(sum(1 for f in r["findings"] if f["check"] == "polygons"), 2)

    def test_oval_through_pad_does_not_short_a_nearby_pour(self):
        # corners of an obround are rounded: a bounding box would touch the pour, the pad does not
        board = mini([pad("1", 0, 0, "MultiLayer", hole=0.8, w=1.2, h=1.8, shape="ROUND")], [])
        ring = [[0.55, 0.55], [3, 0.55], [3, 3], [0.55, 3]]
        board["polygons"] = [{"name": "G", "net": "GND", "layer": "TopLayer",
                              "pieces": [{"layer": "TopLayer", "outline": ring, "holes": []}]}]
        code, r = self.report(board)
        self.assertEqual(r["metrics"]["checks"]["shorts"], "passed")


class TestValidateSkill(unittest.TestCase):
    def test_package_is_valid(self):
        code, r = run("validate_skill.py", ROOT)
        self.assertEqual(code, 0, json.dumps([f for f in r.get("findings", []) if f["severity"] == "error"], indent=1))

    def test_detects_broken_package(self):
        with tempfile.TemporaryDirectory() as d:
            sk = os.path.join(d, "demo-skill")
            os.makedirs(os.path.join(sk, "workflows"))
            open(os.path.join(sk, "SKILL.md"), "w").write("---\nname: other\ndescription: x\n---\nsee `references/none.md` and [x](missing.md)\n")
            open(os.path.join(sk, "workflows", "w.md"), "w").write("# w\nEntradas\n")
            code, r = run("validate_skill.py", sk)
            errs = checks(r, "error")
            self.assertEqual(code, 1)
            for c in ("frontmatter", "missing_dir", "broken_link", "broken_path", "workflow_section"):
                self.assertIn(c, errs)


if __name__ == "__main__":
    unittest.main()
