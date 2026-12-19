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
   - Next: find the cause, fix it, rebuild, upload, and test again.
2. **Future-update cleanup.**
   - Record the upstream base in the repo.
   - Add an update helper.
   - Save the RT64/plume Switch changes as patch files.
   - Reduce edits in shared files where practical.
3. **GUI settings phase.**
   - Add the settings menu after the renderer and runtime are stable.

## Working rules

- Before changes, especially large or multi-step ones, write or update this file.
- Check this file at the start of each work session. It is the source of truth if context is lost.
- Mark steps done as they finish and add new steps when the plan changes.
- See `AGENTS.md` for folder roles and project rules.
