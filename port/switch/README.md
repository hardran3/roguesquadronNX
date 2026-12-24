# Nintendo Switch build

Homebrew (.nro) port of [Rogue Squadron 64 Recompiled](https://github.com/MikeSemicolonD/RogueSquadron64Recomp)
(Star Wars: Rogue Squadron, N64). The game code, hooks, patches and MusyX audio are the PC project's; the PC frontend
(RT64, ImGui panels, touch, file dialogs) is replaced by the files in this folder, shared with the Castlevania 64 and
Legacy of Darkness Switch ports and adapted from [DK64Recomp-NX](https://github.com/Trinalord777/DK64Recomp-NX) by
Trinalord777.

- **Graphics:** RT64 draws with deko3d through its plume fork (`lib/rt64`, Switch changes included). The PC
  renderer context (`../src/video/rt64_render_context.cpp`) runs unchanged apart from the Switch config block;
  `render_rt64.cpp` only hands RDRAM to the Switch tools and starts the context. The old GLideN64 files are no
  longer built.
- **Runtime:** `patches/n64modernruntime.patch` adds the libnx threading, memory size, file and VI changes to
  the N64ModernRuntime fork; `patches/n64recomp.patch` as in DK64Recomp-NX.
- **Patches:** `patches/` keeps the Switch changes to shared upstream trees as patch files. The upstream bases
  and the update steps are in `patches/README.md`; `tools/rs_upstream_patches.py check` checks the patches.

## Status

Version 1.0.5. On a V1 Switch with Atmosphère the game boots and plays with music, sound effects and voices.
At 720p the first mission averages about 28 fps with the CPU overclocked to 1.7 GHz while targeting 60 fps; menus
hold 60 fps. The 60 fps frame budget is 16.7 ms and the run took 36.0 ms per frame. At N64 resolution the first
mission averages about 31 fps. Later missions have been played with the CPU overclocked and not yet measured at
stock.

Known issues:
- The old NX Options menu (ImGui/OpenGL) is not built on the deko3d path. The game's GAME SETTINGS menu now has
  DISPLAY SETTINGS, EXTRA and FLIGHT SETTINGS pages, and the main menu has a MODS page. DISPLAY SETTINGS includes
  FRAME LIMIT (30 or 60 FPS, default 60). Display settings save to `config/roguesq_video.json`; button mapping
  comes from `config/roguesq_input.json` when `controls-menu` is on and from `config/nx_options.txt` when it is off,
  with the same Gamepad defaults as upstream PC. Texture filter and upscale filter are saved settings now.
- First-pass mods shipped (16): 5 folder mods (`display-settings`, `controls-menu`, `gyro-toggle`, `extra-menu`,
  `sound-test`) and 11 `.nrm` code mods (all off by default). The `lang-ja` mod is not in the first pass. Mods live
  in `mods/`; the MODS page turns them on/off and saves `config/mods.json`. Bindings save to
  `config/roguesq_input.json`. DISPLAY SETTINGS on Switch offers anti-aliasing OFF / FXAA only.
- 16:9 at 1X (N64) resolution with HUD to edges (FULL) is the default. RESOLUTION offers 1X (N64), 1.5X, 1.75X, 2X and 2.25X of the game's 448-line high-res screen, with no PC 1X-4X choices. 1X is the lightest; 2.25X is the top for now. Widescreen shows glitches at the edges of the
  terrain, because the game only draws the terrain a 4:3 view can see. You can choose 4:3 in DISPLAY SETTINGS.
- Title takeover only: launch through a game, not the Album applet.

## Download

Get the latest `.zip` from the [Releases](../../../releases) page. It contains the compiled port only; the ROM is not
included and is needed to play.

## Install

1. Extract the release zip to the root of your SD card, so that `rs64recomp.nro` ends up in `sdmc:/switch/rs64recomp/`
   and the mods in `sdmc:/switch/rs64recomp/mods/`.
2. Copy your Star Wars: Rogue Squadron (USA v1.0) ROM into the same folder (any `.z64`, `.n64` or `.v64` name).
   SHA-1 `ed42eed1ee2db646ff7ef94ba8c5421d164a4f0d`.
3. Launch from the Homebrew Menu through title takeover (hold R while opening a game), not the Album applet.

The old NX Options menu is not available in this build. Change Display, Extra and Flight options from GAME SETTINGS
in the game. The first run of this build clears old display values from `config/roguesq_video.json` once and starts at
16:9, 1X (N64) and HUD to edges. An old saved 720p value becomes 1.5X.

Files on the SD card: the NRO and ROM stay in `sdmc:/switch/rs64recomp/` with `mods/`, `mod_config/` and `saves/`;
`config/` holds `roguesq_video.json`, `mods.json`, `roguesq_input.json` (once saved) and `switch_state.json`.
`roguesq_env.txt` and `nx_options.txt` are present only if added or created. Cheat files (`cheats.cht`,
`cheats_enabled.txt`) are optional and exist only if you add them. `logs/` holds `rs64recomp.log`,
`rs64recomp.err.log`, their `.prev.log` copies, `rs64recomp.crash.log` and `missing_shader_combos.txt`. The first
run of this layout moves old root files into `config/` and `logs/`.

## Reporting problems

Open an issue with the console model, Atmosphère version, where in the game it happened and the logs from
`sdmc:/switch/rs64recomp/logs/`: `rs64recomp.log`, `rs64recomp.err.log`, and `rs64recomp.crash.log` if there is one.
Release builds write a single startup block, errors and one exit summary. Set `ROGUESQ_LIVE_STATUS=1` in
`config/roguesq_env.txt` to add one status line every 10 seconds.

## Build

Needs devkitA64 with `switch-sdl2` (deko3d comes from libnx), the Switch-patched `lib/rt64` (with the generated
`src/shaders/deko3d/` shaders) and `lib/uam`, plus the inputs the PC build generates from your ROM:

1. Decomp ELF: `python3 tools/re/make_elf_from_syms.py` (with `../rogue_squadron64` and its `rogue_squadron.z64`).
2. `N64Recomp rogue_squadron.toml`, then `RSPRecomp` on both `rsp/*.toml`.
3. `python3 switch/tools/rs_ucode_fixup.py build/factor5_ucode/*.c` (same edits as `tools/fixup_factor5_ucode.cpp`).
4. `python3 switch/tools/rs_gen_state_table.py tools/state/state_model.toml src/game/state_table.inl`.
5. Patches ELF with a MIPS GCC (flags in `tools/mods/code_mod.cmake`), then `N64Recomp patches.toml`.
6. `python3 switch/tools/rs_upstream_patches.py check` (or `apply` on a clean upstream tree), then `switch/build.sh`.

## Mods

Build the 11 `.nrm` code mods, stage the 16 Switch ship-list mods (from `mods/platforms.json` `"switch"`) and pack the
release zip:

```sh
cmake -DPLATFORM=switch \
  -DRECOMP_MOD_TOOL="$PWD/tools/build-tools/RecompModTool" \
  -DMIPS_TOOLCHAIN_DIR="$PWD/tools/mips-toolchain/opt/gcc-toolchain-mips64_n64-tools" \
  -P port/tools/mods/build_code_mods.cmake
cmake -DSRC="$PWD/port/mods" -DDST="$PWD/port/switch/stage/mods" -DPLATFORM=switch \
  -P port/tools/mods/stage_mods.cmake
python3 port/switch/tools/package_release.py
```

The zip (`port/switch/build-release/rs64recomp-switch.zip`) holds `switch/rs64recomp/rs64recomp.nro` and
`switch/rs64recomp/mods/...`; it never includes `Lossless.dll`, other DLLs or LSFG cache files. For test runs,
upload the NRO and staged mods by FTP without deleting existing user mods:

```sh
python3 port/switch/tools/upload.py --nro port/switch/build-release/rs64recomp.nro --only-nro --with-mods
```

## Credits and license

Rogue Squadron 64 Recompiled (MikeSemicolonD and contributors), rs64-nx (FurryLilManChild), the rogue_squadron64 decomp (Tmcg2 and
contributors), N64Recomp and N64ModernRuntime (Wiseguy and contributors), RT64 (DarioSamo and contributors),
plume (renderbag and contributors), the DK64Recomp-NX Switch layer (Trinalord777), renut (masterspike52) and the
renut Switch ports (ChanseyIsTheBest and contributors), LegacyOfDockness (PalindromicBreadLoaf), lsfg-deko3d
(PalindromicBreadLoaf; Dolphin Emulator Project and PPSSPP Project), Vista (aks796), blacklight_reswitch
(lemasterxar5), MAKO (Eugenio Segala), SMAA (Jorge Jimenez and others), AMD FSR1 (AMD), FXAA (Timothy Lottes),
SPIRV-Cross (Khronos Group), deko3d and uam (fincs and devkitPro), libnx (switchbrew), SDL (Sam Lantinga and
contributors), devkitPro. The full list is in the repository root README.

The files in this folder are under the GNU GPL v3 like DK64Recomp-NX, which they are adapted from (`LICENSE`).
The upstream PC project is also under the GNU GPL v3.

This project is in no way associated with, sponsored or endorsed by Nintendo, Disney, Lucasfilm Games or Factor 5. It
contains no ROM data and requires a legally obtained copy of the game.
