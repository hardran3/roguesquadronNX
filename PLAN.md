# Plan

Current goal: finish the upstream 1.0.5 Switch port cleanup so future upstream updates are easy. Then start the GUI settings phase.

Base facts:
- Upstream game: tag `v1.0.5`, commit `5537059450116db38a81bae2229af3f57f3f4cbf`.
- Upstream RT64: commit `d35a2787b0060296923748f1ad3e746fdd6cf308`.
- Upstream plume: commit `caaa1e87a1b0a8c2d27291e2af3a4590d0819eaf`.
- Upstream uam: 1.1.0, commit `5a5afc2bae8b55409ab36ba45be63fcb73f68993`, with SwitchWakerHD patches noted in `repo/lib/uam/PATCHES.md`.
- N64ModernRuntime: upstream commit `8dcb3878a625c3b27a3d3baaf1dee932e5531033`; Switch changes are in `port/switch/patches/n64modernruntime.patch`.
- Work branch: `upstream-1.0.5`.
- Fallback branch: `switch-1.0.1` at `fcd8e6e`. Old build files are in `other-projects/backup-1.0.1/`, and the full old tree is tagged `rs64-nx_1.0.1` in `port/.git-upstream`.
- 4:3 stays the default.
- Keep Switch code in `port/switch/` and limit edits in shared files.

## Temporary plan: finish the 1.0.5 rebase

Do these steps first. The goal is to make the next upstream update easy.

1. **Record the upstream bases and patch map.** (done)
   - Added `port/switch/patches/README.md` and `upstream.json` with commit IDs, sources and the patch map.
2. **Save Switch changes as patch files.** (done)
   - Added `rt64.patch`, `plume.patch`, `uam.patch` and `game.patch` under `port/switch/patches/`.
   - Added `port/switch/tools/rs_upstream_patches.py` for `export`, `check`, `apply` and `base`.
   - Kept the existing N64ModernRuntime, N64Recomp and GLideN64 patches.
3. **Clean 1.0.5 rebase leftovers.** (done)
   - Removed the stale duplicate hook stubs from `port/switch/rs64_rt64_compat.cpp`; it now holds only the stubs with no shared definition.
   - Kept shared-file edits small and listed them in `game.patch`. More extraction can wait for the GUI work.
   - Updated `port/switch/README.md` with the patch notes and check step.
4. **Verify the build.** (done)
   - `rs_upstream_patches.py apply` and `check` pass for all trees.
   - The NRO rebuild passed. No behavior change from removing duplicate stubs, so no new hardware test was run.

## Later

3. **GUI settings phase.**
   - Add the settings menu after the renderer and runtime are stable.

## Known issues

- The whole-map terrain pass causes graphical corruption and a GPU page fault on deko3d. Switch uses legacy terrain (`legacyTerrain=true`) until the pass is fixed.

## Working rules

- Before changes, especially large or multi-step ones, write or update this file.
- Check this file at the start of each work session. It is the source of truth if context is lost.
- Mark steps done as they finish and add new steps when the plan changes.
- See `AGENTS.md` for folder roles and project rules.
