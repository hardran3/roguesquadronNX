# Project Rules

## Plan files

- Save plans to `PLAN.md` at the project root.
- Before starting a change, especially a large or multi-step change, write or update `PLAN.md`.
- Read `PLAN.md` at the start of every work session.
- Update `PLAN.md` when a step finishes or the plan changes. Do not keep plans only in chat memory.
- If there is no plan file for a large task, make one before other edits.

## Folder map

- `port/` — active Switch port tree. It has upstream 1.0.5 sources, the `port/switch/` layer, generated files, and build output.
- `repo/` — upstream 1.0.5 source tree. Its `lib/rt64` and `lib/uam` hold the Switch changes used by `port/` through links in `port/lib/`.
- `rogue_squadron64/` — decomp project needed to rebuild the game ELF and symbol tools. Keep it at the root; scripts expect `../rogue_squadron64` next to `port/`.
- `tools/` — important build tools: `build-tools/` (N64Recomp, RSPRecomp), `shader-tools/` (deko3d shader tools), and `mips-toolchain/` (MIPS compiler for patches).
- `other-projects/` — unrelated reference projects and old files: `renut/`, `backup-1.0.1/`, `oldbuild/`.
- `logs/` — Switch test run logs and build logs.
- SD card layout: `sdmc:/switch/rs64recomp/` (NRO, ROM, `mods/`, `mod_config/`, `saves/`), `config/` (video config, env, NX options, cheats, `switch_state.json`), `logs/` (app logs and `missing_shader_combos.txt`). Touch only this folder.
- `RogueSquadron.z64` — game ROM input.

## Goals

- Keep upstream updates easy. Put Switch-only code in `port/switch/` or in patch files under `port/switch/patches/`.
- Keep shared upstream files mostly clean. A small `#ifdef __SWITCH__` edit needs a matching patch file in `port/switch/patches/`.
- Update the patch files and upstream base notes when Switch code changes.

## Work rules

- Do not push commits unless asked.
- Do not delete Atmosphere logs. Only remove app logs from the FTP folder after fetching and stripping them into `logs/switch-runNN/`.
- Keep 16:9 at 1X (N64) as the Switch default (RESOLUTION offers 1X (N64), 1.5X, 1.75X, 2X and 2.25X) and keep the 1.0.1 fallback available.
