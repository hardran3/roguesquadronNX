# Plan

Current goal: finish the upstream 1.0.5 Switch port with the deko3d renderer.

Base facts:
- Upstream base: tag `v1.0.5` (`5537059`).
- Work branch: `upstream-1.0.5`, commit `8f83797` (`Port to upstream v1.0.5 on Switch with deko3d`).
- Fallback branch: `switch-1.0.1` at `fcd8e6e`. Old build files are in `other-projects/backup-1.0.1/`, and the full old tree is tagged `rs64-nx_1.0.1` in `port/.git-upstream`.
- 4:3 stays the default.
- Keep Switch code in `port/switch/` and limit edits in shared files.

## Open steps after the 1.0.5 rebase

1. **Test 1.0.5 on Switch and fix runtime bugs.**
   - Status: the NRO boots to the first screen and the LucasArts intro. The intro shows graphical corruption, then the game stops with a GPU page fault in deko3d.
   - Last test logs are in `logs/switch-run76/`.
   - Investigation: the old 1.0.1 Switch build forced `rs64_static_terrain_mode()` to 0 (game's own terrain). The 1.0.5 code now returns 1 (whole-map terrain pass), and the log loads the terrain map right before the fault.
   - Result (run 77): with `legacyTerrain: true`, the same NRO has no GPU fault, no crash, looks much better, reaches the main menu, and exits cleanly. Logs are in `logs/switch-run77/`. The original SD config is saved as `logs/switch-run76/roguesq_video.original.json`.
   - The whole-map terrain pass causes the corruption and GPU page fault on deko3d. One missing raster shader combo was recorded: `00504240 00080CFF FCFFFFFF FFFE793C 08000010`.
   - Next: make legacy terrain the Switch default for now, add the missing shader combo, rebuild, test gameplay; then debug the whole-map terrain pass separately.
   - Done in source: added the missing combo to `port/tools/d3d11/shader_combos.txt` (317 combos, 624 variants). Set `g_legacy_terrain` default to true on Switch, and force legacy terrain in the Switch config block because existing SD configs may still say false. Rebuilt and uploaded the NRO; restored the original SD config to verify the force. The hardware test passed; the game performs well.
   - Step 1 done. Whole-map terrain on deko3d remains a known issue for later.
2. **Future-update cleanup (next).**
   - Record the upstream base in the repo.
   - Add an update helper.
   - Save the RT64/plume Switch changes as patch files.
   - Reduce edits in shared files where practical.
   - Keep new Switch work in `port/switch/` or patch files where possible.
3. **GUI settings phase.**
   - Add the settings menu after the renderer and runtime are stable.

## Working rules

- Before changes, especially large or multi-step ones, write or update this file.
- Check this file at the start of each work session. It is the source of truth if context is lost.
- Mark steps done as they finish and add new steps when the plan changes.
- See `AGENTS.md` for folder roles and project rules.
