#!/usr/bin/env python3
"""Export, check and apply the Switch patch files in port/switch/patches.

The clean upstream bases are recorded in port/switch/patches/upstream.json.
The local upstream checkouts live under repo/ and their git dirs under
repo/.git-upstream/. Generated deko3d blobs and build output are never patched.

Usage:
  python3 port/switch/tools/rs_upstream_patches.py export
  python3 port/switch/tools/rs_upstream_patches.py check
  python3 port/switch/tools/rs_upstream_patches.py apply
  python3 port/switch/tools/rs_upstream_patches.py base
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PORT = ROOT / "port"
PATCH_DIR = PORT / "switch" / "patches"
UPSTREAM = json.loads((PATCH_DIR / "upstream.json").read_text())

RT64_DIR = ROOT / "repo" / "lib" / "rt64"
RT64_GIT = ROOT / "repo" / ".git-upstream" / "modules" / "lib" / "rt64"
PLUME_DIR = RT64_DIR / "src" / "contrib" / "plume"
PLUME_GIT = RT64_GIT / "modules" / "src" / "contrib" / "plume"
UAM_DIR = ROOT / "repo" / "lib" / "uam"
UAM_GIT = ROOT / "repo" / ".git-upstream" / "modules" / "lib" / "uam"
GAME_GIT = ROOT / "repo" / ".git-upstream"

# Shared game/tool files changed from upstream. New files under tools/deko3d are added too.
GAME_PATHS = [
    "src/game/mod_content/asset_overrides.cpp",
    "src/game/mod_content/mod_level_hooks.cpp",
    "src/game/menus/controls_menu.cpp",
    "src/game/menus/menu_config.cpp",
    "src/game/menus/mods_menu.cpp",
    "src/input/input_bindings.cpp",
    "src/input/input_host.cpp",
    "src/input/input_host.h",
    "src/input/rumble.cpp",
    "src/util/settings_file.h",
    "src/video/render_diag.cpp",
    "src/video/rt64_render_context.cpp",
    "src/video/video_config.cpp",
    "src/video/video_config.h",
    "tools/d3d11/shader_combos.txt",
]


def run(cmd, *, env=None, cwd=ROOT, check=True, capture=True):
    result = subprocess.run(
        cmd, cwd=cwd, env=env, text=False,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.PIPE if capture else None,
    )
    if check and result.returncode != 0:
        err = result.stderr.decode(errors="replace") if result.stderr else ""
        raise SystemExit(f"command failed: {' '.join(map(str, cmd))}\n{err}")
    return result


def git_env(gitdir: Path, worktree: Path) -> dict:
    env = os.environ.copy()
    env["GIT_DIR"] = str(gitdir)
    env["GIT_WORK_TREE"] = str(worktree)
    return env


def git_cmd(env: dict, *args: str) -> list[str]:
    return ["git", "-c", "core.quotepath=false", "-c", "diff.ignoreSubmodules=all", *args]


def is_excluded(rel: str, excludes: list[str]) -> bool:
    return any(rel == e or rel.startswith(e.rstrip("/") + "/") for e in excludes)


def append_new_files(chunks: list[bytes], worktree: Path, rels: list[str]) -> None:
    env = os.environ.copy()
    for key in ("GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE"):
        env.pop(key, None)
    for rel in rels:
        result = run(["git", "diff", "--no-index", "--", "/dev/null", rel],
                     env=env, cwd=worktree, check=False)
        if result.returncode not in (0, 1):
            raise SystemExit(f"git diff failed for {worktree / rel}")
        chunks.append(result.stdout)


def export_component(name: str, gitdir: Path, worktree: Path, commit: str,
                     excludes: list[str], extra_new: list[str] | None = None) -> None:
    patch_path = PATCH_DIR / UPSTREAM[name]["patch"]
    env = git_env(gitdir, worktree)

    diff = run(git_cmd(env, "diff", "--no-ext-diff", "--binary", commit, "--", ".") , env=env)
    chunks = [diff.stdout] if diff.stdout else []

    untracked = run(git_cmd(env, "status", "--short", "--untracked-files=all"), env=env).stdout
    rels = []
    for line in untracked.decode().splitlines():
        if line.startswith("?? "):
            rel = line[3:].strip()
            if rel.endswith("/"):
                continue
            if not is_excluded(rel, excludes):
                rels.append(rel)
    rels.extend(extra_new or [])
    rels.sort()
    append_new_files(chunks, worktree, rels)

    patch_path.write_bytes(b"".join(chunks))
    print(f"{name}: wrote {patch_path.relative_to(ROOT)} ({patch_path.stat().st_size} bytes)")


def export_game() -> None:
    patch_path = PATCH_DIR / UPSTREAM["game"]["patch"]
    env = git_env(GAME_GIT, PORT)
    commit = UPSTREAM["game"]["commit"]
    diff = run(git_cmd(env, "diff", "--no-ext-diff", "--binary", commit, "--", *GAME_PATHS), env=env)
    chunks = [diff.stdout] if diff.stdout else []
    new_dir = PORT / "tools" / "deko3d"
    new_files = []
    if new_dir.is_dir():
        for file in sorted(new_dir.rglob("*")):
            if file.is_file() and "__pycache__" not in file.parts:
                new_files.append(str(file.relative_to(PORT)))
    append_new_files(chunks, PORT, new_files)
    patch_path.write_bytes(b"".join(chunks))
    print(f"game: wrote {patch_path.relative_to(ROOT)} ({patch_path.stat().st_size} bytes)")


def cmd_export(_args) -> None:
    export_component("rt64", RT64_GIT, RT64_DIR, UPSTREAM["rt64"]["commit"],
                     ["src/contrib/plume", "src/shaders/deko3d", "src/tools/deko3d/__pycache__", ".git-upstream"])
    export_component("plume", PLUME_GIT, PLUME_DIR, UPSTREAM["plume"]["commit"],
                     [".git-upstream"])
    export_component("uam", UAM_GIT, UAM_DIR, UPSTREAM["uam"]["commit"],
                     ["generated", ".git-upstream", "__pycache__"])
    export_game()


def patch_dir(name: str) -> Path:
    return {
        "game": PORT,
        "rt64": RT64_DIR,
        "plume": PLUME_DIR,
        "uam": UAM_DIR,
    }[name]


def apply_command(name: str, reverse: bool, check: bool) -> subprocess.CompletedProcess:
    directory = patch_dir(name).relative_to(ROOT)
    patch_path = PATCH_DIR / UPSTREAM[name]["patch"]
    cmd = ["git", "apply"]
    if check:
        cmd.append("--check")
    if reverse:
        cmd.append("--reverse")
    cmd.append(f"--directory={directory.as_posix()}")
    cmd.append(str(patch_path.relative_to(ROOT)))
    return run(cmd, cwd=ROOT, check=False)


def cmd_check(_args) -> None:
    ok = True
    for name in ("game", "rt64", "plume", "uam"):
        applied = apply_command(name, reverse=True, check=True)
        if applied.returncode == 0:
            print(f"{name}: patch matches current tree")
            continue
        clean = apply_command(name, reverse=False, check=True)
        if clean.returncode == 0:
            print(f"{name}: patch applies to current tree (not applied yet)")
            continue
        ok = False
        err = applied.stderr.decode(errors="replace").strip()
        print(f"{name}: CHECK FAILED: {err}")
    if not ok:
        raise SystemExit(1)


def cmd_apply(_args) -> None:
    for name in ("game", "rt64", "plume", "uam"):
        if apply_command(name, reverse=True, check=True).returncode == 0:
            print(f"{name}: already applied")
            continue
        result = apply_command(name, reverse=False, check=False)
        if result.returncode != 0:
            err = result.stderr.decode(errors="replace").strip()
            raise SystemExit(f"{name}: apply failed: {err}")
        print(f"{name}: applied")


def cmd_base(_args) -> None:
    for name in ("game", "rt64", "plume", "uam", "n64modernruntime"):
        info = UPSTREAM[name]
        commit = info.get("commit", "?")[:12]
        tag = info.get("tag", info.get("version", ""))
        print(f"{name:18} {commit:12} {tag:10} {info.get('patch', '')}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["export", "check", "apply", "base"])
    args = parser.parse_args()
    {"export": cmd_export, "check": cmd_check, "apply": cmd_apply, "base": cmd_base}[args.command](args)


if __name__ == "__main__":
    main()
