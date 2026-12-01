#!/usr/bin/env python3
"""Install the skill (and its agents) into an agent client. DRY RUN by
default: prints what would be copied. Pass --apply to copy.

Targets:
  claude-project  <repo>/.claude/skills/<skill>  + <repo>/.claude/agents/*.md
  claude-user     ~/.claude/skills/<skill>       + ~/.claude/agents/*.md
  codex-user      ~/.codex/skills/<skill>        (Codex reads skills; the agent
                                                  profiles stay inside the skill)
Repo-scoped Codex discovery uses <repo>/.agents/skills directly (no install).

--stub (claude targets) writes small pointer files instead of copies: the
client discovers the skill and agents by their frontmatter, and the body sends
it to the canonical files, so there is a single source to maintain.

Never overwrites a different existing copy unless --force; never deletes.

Usage: install_skill.py TARGET [--repo DIR] [--stub] [--apply] [--force]
"""
from __future__ import annotations

import argparse
import filecmp
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hwlib.report import InputError, run_main  # noqa: E402

SKILL_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKILL = os.path.basename(SKILL_DIR)
IGNORE = shutil.ignore_patterns("__pycache__", "*.pyc")


def plan(target: str, repo: str) -> list[tuple[str, str]]:
    home = os.path.expanduser("~")
    if target == "claude-project":
        base = os.path.join(repo, ".claude")
    elif target == "claude-user":
        base = os.path.join(home, ".claude")
    elif target == "codex-user":
        base = os.path.join(home, ".codex")
    else:
        raise InputError(f"unknown target {target}")
    steps = [(SKILL_DIR, os.path.join(base, "skills", SKILL))]
    if target.startswith("claude"):
        adir = os.path.join(SKILL_DIR, "agents")
        for f in sorted(os.listdir(adir)):
            if f.endswith(".md") and f != "README.md":
                steps.append((os.path.join(adir, f), os.path.join(base, "agents", f)))
    return steps


def frontmatter(path: str) -> str:
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if not text.startswith("---"):
        raise InputError(f"no frontmatter in {path}")
    end = text.find("\n---", 3)
    if end < 0:
        raise InputError(f"unterminated frontmatter in {path}")
    return text[: end + 4]


def stub_text(src: str, repo: str) -> str:
    """Pointer file: same frontmatter as the canonical file, body names it."""
    canon = os.path.join(src, "SKILL.md") if os.path.isdir(src) else src
    rel = os.path.relpath(canon, repo) if is_inside(canon, repo) else canon
    root = os.path.relpath(SKILL_DIR, repo) if is_inside(SKILL_DIR, repo) else SKILL_DIR
    rel, root = rel.replace(os.sep, "/"), root.replace(os.sep, "/")
    return (frontmatter(canon) + "\n\n"
            f"Canonical definition: `{rel}`. Read that file now and follow it; "
            "this stub only makes it discoverable. Relative paths in it "
            f"(`references/`, `workflows/`, `scripts/` ...) start at `{root}/`.\n")


def is_inside(path: str, root: str) -> bool:
    try:
        return os.path.commonpath([os.path.abspath(path), os.path.abspath(root)]) == os.path.abspath(root)
    except ValueError:  # different drives
        return False


def same_tree(a: str, b: str) -> bool:
    cmp = filecmp.dircmp(a, b, ignore=["__pycache__"])
    if cmp.left_only or cmp.right_only or cmp.diff_files or cmp.funny_files:
        return False
    return all(same_tree(os.path.join(a, d), os.path.join(b, d)) for d in cmp.common_dirs)


def write_stub(src: str, dst: str, repo: str, apply: bool, force: bool) -> int:
    if os.path.isdir(src):
        dst = os.path.join(dst, "SKILL.md")
    text = stub_text(src, repo)
    if os.path.exists(dst):
        with open(dst, encoding="utf-8") as f:
            if f.read() == text:
                print(f"up to date  {dst}")
                return 0
        if not force:
            print(f"DIFFERS     {dst} (use --force to overwrite)")
            return 1
    print(f"{'stub' if apply else 'would stub'}  {dst}")
    if apply:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("target", choices=["claude-project", "claude-user", "codex-user"])
    ap.add_argument("--repo", default=os.getcwd())
    ap.add_argument("--stub", action="store_true")
    ap.add_argument("--apply", action="store_true")
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args()
    if a.stub and not a.target.startswith("claude"):
        raise InputError("--stub applies to claude targets only")
    repo = os.path.abspath(a.repo)
    status = 0
    for src, dst in plan(a.target, repo):
        if a.stub:
            status = max(status, write_stub(src, dst, repo, a.apply, a.force))
            continue
        is_dir = os.path.isdir(src)
        if os.path.exists(dst):
            same = same_tree(src, dst) if is_dir else filecmp.cmp(src, dst, shallow=False)
            if same:
                print(f"up to date  {dst}")
                continue
            if not a.force:
                print(f"DIFFERS     {dst} (use --force to overwrite)")
                status = 1
                continue
        print(f"{'copy' if a.apply else 'would copy'}  {src} -> {dst}")
        if a.apply:
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            if is_dir:
                shutil.copytree(src, dst, dirs_exist_ok=True, ignore=IGNORE)
            else:
                shutil.copy2(src, dst)
    if not a.apply:
        print("dry run: nothing copied (add --apply)")
    return status


if __name__ == "__main__":
    run_main(main)
