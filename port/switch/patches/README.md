# Switch patches

Switch changes to upstream trees live here as plain patches. The Switch-only code
stays in `port/switch/`. The base commits are recorded in `upstream.json`.

| Tree | Upstream base | Patch | Applies inside |
| --- | --- | --- | --- |
| Game and shared tools | `v1.0.5` (`5537059`) | `game.patch` | `port/` |
| RT64 | `d35a278` | `rt64.patch` | `repo/lib/rt64/` |
| plume | `caaa1e8` | `plume.patch` | `repo/lib/rt64/src/contrib/plume/` |
| uam | 1.1.0 (`5a5afc2`) | `uam.patch` | `repo/lib/uam/` |
| N64ModernRuntime | `8dcb387` | `n64modernruntime.patch` | `port/lib/N64ModernRuntime/` |
| N64Recomp | in N64ModernRuntime | `n64recomp.patch` | `port/lib/N64ModernRuntime/N64Recomp/` |
| GLideN64 | old renderer | `gliden64.patch` | not built by Switch |

Generated files are not in the patches: `repo/lib/rt64/src/shaders/deko3d/` (deko3d
blobs and raster variants) and `repo/lib/uam/generated/`. Regenerate them with the
tools in the build notes (`port/switch/README.md`).

## Commands

Use the helper from the repository root:

```sh
python3 port/switch/tools/rs_upstream_patches.py base    # show recorded bases
python3 port/switch/tools/rs_upstream_patches.py check   # confirm patches match the trees
python3 port/switch/tools/rs_upstream_patches.py apply   # apply patches where needed
python3 port/switch/tools/rs_upstream_patches.py export  # rewrite patches from current trees
```

`check` and `apply` are safe to repeat. `export` uses the local upstream git dirs
under `repo/.git-upstream/modules/lib/rt64`, `.../contrib/plume` and `.../uam`, plus
`repo/.git-upstream` for the game base.

## Updating upstream

1. Fetch the new upstream tag into `repo/.git-upstream` (use a shallow fetch if needed).
2. Update the RT64, plume and uam upstream checkouts to the commits the new tag pins.
3. Copy clean upstream game files into `port/`, but keep `port/switch/`, `port/lib/`,
   generated sources, ROM inputs, saves and build output.
4. Run `rs_upstream_patches.py apply`. Resolve any rejected hunks by hand and keep new
   Switch code in `port/switch/` or a small shared-file patch.
5. Update the commit IDs in `upstream.json`, then run `rs_upstream_patches.py export`
   and `rs_upstream_patches.py check`.
6. Regenerate the recompiled inputs and deko3d shader cache as in `port/switch/README.md`,
   then run `port/switch/build.sh`.
