#!/usr/bin/env python3
"""Validate the skill package itself. Read-only.

Checks: SKILL.md frontmatter (name matches folder, description present and
<= 1024 chars), required folders, every relative markdown link and every
backticked repo-relative path (references/, workflows/, templates/,
checklists/, profiles/, scripts/, agents/, knowledge-base/) resolves, each
workflow has the 8 required sections, each profile is valid JSON with the
right keys and no design target below its own fab limit, every agent file has
frontmatter with name/description, every script has a test module.

Usage: validate_skill.py [SKILL_DIR] [-o out.json]
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib import profiles as hwprofiles  # noqa: E402
from hwlib.report import Report, emit, run_main  # noqa: E402

REQUIRED_DIRS = ("references", "profiles", "workflows", "checklists", "templates", "scripts", "tests", "agents", "knowledge-base")
WORKFLOW_SECTIONS = ("Entradas", "Pré-condições", "Ferramentas", "Sequência", "Evidências", "Aceite", "Bloqueadores", "Recuperação")
PATH_RE = re.compile(r"`((?:references|workflows|templates|checklists|profiles|scripts|agents|knowledge-base|tests)/[^`\s*<>]+)`")
LINK_RE = re.compile(r"\]\(([^)#\s]+)(?:#[^)]*)?\)")
SKIP_SCRIPTS = {"__init__.py"}


def frontmatter(text: str) -> dict | None:
    m = re.match(r"^---\r?\n(.*?)\r?\n---\r?\n", text, re.S)
    if not m:
        return None
    out = {}
    for line in m.group(1).splitlines():
        if ":" in line and not line.startswith(" "):
            k, v = line.split(":", 1)
            out[k.strip()] = v.strip()
    return out


def validate(root: str) -> Report:
    rep = Report("validate_skill", {"root": root})
    skill_md = os.path.join(root, "SKILL.md")
    if not os.path.isfile(skill_md):
        rep.add("skill_md", "error", "SKILL.md missing")
        return rep
    fm = frontmatter(open(skill_md, encoding="utf-8").read())
    if not fm:
        rep.add("frontmatter", "error", "SKILL.md has no YAML frontmatter")
    else:
        if fm.get("name") != os.path.basename(os.path.normpath(root)):
            rep.add("frontmatter", "error", f"name '{fm.get('name')}' != folder name")
        if not fm.get("description"):
            rep.add("frontmatter", "error", "description missing")
        elif len(fm["description"]) > 1024:
            rep.add("frontmatter", "error", f"description has {len(fm['description'])} chars (> 1024)")
    lines = open(skill_md, encoding="utf-8").read().count("\n")
    if lines > 500:
        rep.add("skill_size", "warning", f"SKILL.md has {lines} lines; keep it compact (progressive loading)")
    for d in REQUIRED_DIRS:
        if not os.path.isdir(os.path.join(root, d)):
            rep.add("missing_dir", "error", f"folder {d}/ missing")

    md_files = []
    for dp, dn, fn in os.walk(root):
        dn[:] = [x for x in dn if x not in ("__pycache__", "fixtures")]
        md_files += [os.path.join(dp, f) for f in fn if f.endswith(".md")]
    links_checked = 0
    for md in md_files:
        text = open(md, encoding="utf-8").read()
        rel = os.path.relpath(md, root)
        for target in LINK_RE.findall(text):
            if re.match(r"^[a-z]+:", target):
                continue
            links_checked += 1
            if not os.path.exists(os.path.normpath(os.path.join(os.path.dirname(md), target))):
                rep.add("broken_link", "error", f"link to {target}", rel)
        for target in PATH_RE.findall(text):
            target = target.rstrip(".,;:)")
            links_checked += 1
            if any(ch in target for ch in "{}") or "..." in target or "<" in target:
                continue
            base = target.split(" ")[0]
            if not (os.path.exists(os.path.join(root, base)) or os.path.exists(os.path.join(os.path.dirname(md), base))):
                rep.add("broken_path", "error", f"path `{base}` does not exist", rel)

    wf_dir = os.path.join(root, "workflows")
    for f in sorted(os.listdir(wf_dir)) if os.path.isdir(wf_dir) else []:
        if f.endswith(".md") and f != "README.md":
            text = open(os.path.join(wf_dir, f), encoding="utf-8").read()
            for s in WORKFLOW_SECTIONS:
                if s not in text:
                    rep.add("workflow_section", "error", f"section '{s}' missing", f"workflows/{f}")

    pdir = os.path.join(root, "profiles")
    nprof = 0
    for f in sorted(os.listdir(pdir)) if os.path.isdir(pdir) else []:
        if not f.endswith(".json"):
            continue
        nprof += 1
        path = os.path.join(pdir, f)
        try:
            p = json.load(open(path, encoding="utf-8"))
        except json.JSONDecodeError as exc:
            rep.add("profile_json", "error", str(exc), f"profiles/{f}")
            continue
        if p.get("id") != f[:-5]:
            rep.add("profile_id", "error", f"id '{p.get('id')}' != file name", f"profiles/{f}")
        if not p.get("verified", {}).get("date"):
            rep.add("profile_date", "error", "verified.date missing", f"profiles/{f}")
        for key in p.get("design_targets", {}):
            if key not in hwprofiles.LENGTH_KEYS:
                rep.add("profile_key", "error", f"unknown key {key}", f"profiles/{f}")
        if p.get("kind") == "fabricator":
            for layers in (2, 4):
                _, _, problems = hwprofiles.effective(p, None, layers)
                for pr in problems:
                    rep.add("profile_target_below_limit", "error", pr, f"profiles/{f}")
            if p.get("verified", {}).get("sources") is None:
                rep.add("profile_sources", "error", "verified.sources missing", f"profiles/{f}")
        elif p.get("kind") != "design-class":
            rep.add("profile_kind", "error", "kind must be fabricator or design-class", f"profiles/{f}")

    adir = os.path.join(root, "agents")
    nagents = 0
    for f in sorted(os.listdir(adir)) if os.path.isdir(adir) else []:
        if f.endswith(".md") and f != "README.md":
            nagents += 1
            fm = frontmatter(open(os.path.join(adir, f), encoding="utf-8").read())
            if not fm or not fm.get("name") or not fm.get("description"):
                rep.add("agent_frontmatter", "error", "agent needs frontmatter with name and description", f"agents/{f}")
            elif fm["name"] != f[:-3]:
                rep.add("agent_name", "error", f"name '{fm['name']}' != file name", f"agents/{f}")

    sdir, tdir = os.path.join(root, "scripts"), os.path.join(root, "tests")
    scripts = [f for f in os.listdir(sdir) if f.endswith(".py") and f not in SKIP_SCRIPTS] if os.path.isdir(sdir) else []
    tests_text = ""
    if os.path.isdir(tdir):
        for f in os.listdir(tdir):
            if f.startswith("test_") and f.endswith(".py"):
                tests_text += open(os.path.join(tdir, f), encoding="utf-8").read()
    for s in sorted(scripts):
        mod = s[:-3]
        if mod not in tests_text:
            rep.add("script_untested", "error", f"no test references {mod}", f"scripts/{s}")
    rep.metrics = {"markdown_files": len(md_files), "links_checked": links_checked, "profiles": nprof,
                   "agents": nagents, "scripts": len(scripts)}
    return rep


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root", nargs="?", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    return emit(validate(os.path.abspath(a.root)), a.out)


if __name__ == "__main__":
    run_main(main)
