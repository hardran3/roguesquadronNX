# Rogue Squadron 64 Recompiled — Nintendo Switch port

Homebrew (.nro) port of
[Rogue Squadron 64 Recompiled](https://github.com/MikeSemicolonD/RogueSquadron64Recomp)
(Star Wars: Rogue Squadron, N64, USA v1.0) for Nintendo Switch.

## Install on the Switch

1. Download the release zip from the repository's Releases page and extract it at the
   root of the SD card. This creates `sdmc:/switch/rs64recomp/rs64recomp.nro` and
   `sdmc:/switch/rs64recomp/mods/`.
   - If you build the port yourself: make the folder `sdmc:/switch/rs64recomp/` and copy
     `port/switch/build-release/rs64recomp.nro` (or `port/switch/build/rs64recomp.nro`)
     into it as `rs64recomp.nro`. Copy the staged `mods/` folder there too if you built
     the mods.
2. Copy the ROM into `sdmc:/switch/rs64recomp/`.
   - The ROM can have any name, for example `rogue_squadron.z64`. The extension must be
     `.z64`, `.n64` or `.v64`. A `.z64` file (big-endian) is the recommended format;
     the port converts `.n64` and `.v64` files on the first start.
   - The ROM must be Star Wars: Rogue Squadron, **USA, version 1.0**
     (SHA-1 `ed42eed1ee2db646ff7ef94ba8c5421d164a4f0d`). USA Rev 1, European and
     Japanese ROMs do not work.
3. Start the Homebrew Menu through title takeover (hold R while opening a game), not
   from the Album applet. Then start `rs64recomp`.

On the first start the port checks the ROM and writes a valid copy named
`rs64.n64.us.1.0.z64` in `sdmc:/switch/rs64recomp/`. The ROM is not included with the
port.

`port/switch/README.md` describes the SD card layout, menus, settings and current
known issues.

### Optional: LSFG frame generation

LSFG frame generation is off by default. It makes 60 output frames from 30 real
frames; the game's real frame rate stays 30. You need your own copy of Lossless
Scaling and its `Lossless.dll`. The DLL is not included in the release zip.

Put `Lossless.dll` in one of these two places:
- `sdmc:/switch/rs64recomp/lsfg/Lossless.dll` (inside the port folder), or
- `sdmc:/config/lsfg/Lossless.dll` (the shared config folder).

The port checks the config folder first. On first use, it converts the DLL to a shader
cache in `sdmc:/switch/rs64recomp/lsfg/Cache/Deko3D/`. The port creates this cache on
the Switch from your DLL; the cache is not in the release zip.

To use it, open GAME SETTINGS → DISPLAY SETTINGS, set FRAME LIMIT to 30 FPS, then
open FRAME GENERATION and set FRAME GENERATION (LSFG) to 30X2. With FRAME LIMIT at
60 FPS, LSFG stays off. LSFG QUALITY defaults to PERFORMANCE and LSFG MOTION DETAIL
defaults to QUARTER.

## Repository contents

This repository holds the full source needed to build the Switch port:

| Path | Contents |
| --- | --- |
| `port/` | Game sources from upstream 1.0.5, the Switch layer in `port/switch/`, the RecompiledPatches, and generated build inputs |
| `port/switch/` | Switch frontend, menus, settings, renderer glue, build script |
| `port/lib/N64ModernRuntime/` | Runtime and N64Recomp sources (with Switch patches) |
| `repo/lib/rt64/` | RT64 renderer with the Switch/plume deko3d backend and generated deko3d shader files |
| `repo/lib/uam/` | UAM shader compiler with its generated GLSL files |
| `port/syms/` | Function and data symbols, `rs64_api.h` and linker scripts for patches and mods |
| `tools/shader-tools/spirv-cross-src/` | SPIRV-Cross source used by the LSFG shader decoder |

The Switch changes to upstream trees are also recorded as patches in
`port/switch/patches/`. The sources in this repository already include those patches.

The code in this repository is under the GNU GPL v3 (`LICENSE`). This includes the
upstream game code (`port/`, `repo/`) and the Switch layer (`port/switch/`). Bundled
projects and libraries keep their own licenses. See `port/licenses/`, `repo/licenses/`,
`port/switch/thirdparty/lsfg-deko3d/LICENSE.md` and the license files in each project
folder. No game ROM, Nintendo code or LSFG `Lossless.dll` is included.

## Requirements

- Linux (x86_64 or arm64), or Windows with WSL. The build was tested in the
  `docker.io/devkitpro/devkita64` container.
- devkitPro devkitA64 with `switch-sdl2`:
  `dkp-pacman -S switch-dev switch-sdl2` (deko3d comes with libnx).
- CMake 3.24+, Ninja, Python 3.11+, git.
- A MIPS GCC and linker for the base-game patches. On Ubuntu:
  `sudo apt install gcc-mips-linux-gnu binutils-mips-linux-gnu`. Alternatively use the
  n64-tools `gcc-toolchain-mips64_n64-tools` and point `MIPS_TOOLCHAIN_DIR` at it.
- Star Wars: Rogue Squadron (USA v1.0) ROM, big-endian `.z64`
  (SHA-1 `ed42eed1ee2db646ff7ef94ba8c5421d164a4f0d`). The ROM is not included.
  `.v64` and `.n64` files work with `import_rom.py` in step 2.

## Build from source

Run the commands from the repository root.

### 1. Get the repository

```sh
git clone <this-repository-url> rs64-nx
cd rs64-nx
```

### 2. Make the decomp ELF

The recompiler reads an ELF of the game with function names. Clone the companion
decomp next to `port/`, add your ROM, and generate the ELF:

```sh
git clone https://github.com/MikeSemicolonD/rogue_squadron64.git rogue_squadron64
python3 port/tools/setup/import_rom.py /path/to/rogue_squadron.z64
python3 port/tools/re/make_elf_from_syms.py
```

`import_rom.py` accepts `.z64`, `.v64` or `.n64`, checks the SHA-1, and copies the
big-endian `.z64` to both `rogue_squadron64/rogue_squadron.z64` and
`port/rogue_squadron.z64`. `make_elf_from_syms.py` writes
`rogue_squadron64/build/roguesquadron.elf`.

### 3. Build the recompiler tools

Build N64Recomp, RSPRecomp and RecompModTool from the included sources:

```sh
cmake -S port/lib/N64ModernRuntime/N64Recomp -B tools/build-tools -DCMAKE_BUILD_TYPE=Release
cmake --build tools/build-tools --target N64RecompCLI RSPRecomp RecompModTool -j"$(nproc)"
```

The tools land in `tools/build-tools/`: `N64Recomp`, `RSPRecomp`, `RecompModTool`.

### 4. Generate the game sources and patches

```sh
cd port
mkdir -p build/factor5_ucode
../tools/build-tools/N64Recomp rogue_squadron.toml
../tools/build-tools/RSPRecomp rsp/factor5_boot_rsp.toml
../tools/build-tools/RSPRecomp rsp/musyx_rsp.toml
python3 switch/tools/rs_ucode_fixup.py \
  build/factor5_ucode/factor5_boot_recompiled.c \
  build/factor5_ucode/musyx_audio_recompiled.c
python3 switch/tools/rs_gen_state_table.py \
  tools/state/state_model.toml src/game/state_table.inl
```

Build the patches ELF and recompile it into `patches/patches.bin` and
`RecompiledPatches/`. Set `MIPS_GCC` and `MIPS_LD` if your toolchain has different names
or paths:

```sh
MIPS_GCC=${MIPS_GCC:-mips-linux-gnu-gcc}
MIPS_LD=${MIPS_LD:-mips-linux-gnu-ld}
mkdir -p build/patches
for src in patches/src/*.c; do
  "$MIPS_GCC" -mips2 -mabi=32 -O2 -G0 -mno-abicalls -fomit-frame-pointer \
    -fno-builtin -fno-optimize-sibling-calls -fno-stack-protector -nostdinc \
    -I syms/include -c "$src" -o "build/patches/$(basename "${src%.c}").o"
done
"$MIPS_LD" -nostdlib -T patches/patches.ld -T patches/syms.ld \
  --unresolved-symbols=ignore-all --emit-relocs --noinhibit-exec -e 0 \
  build/patches/*.o -o patches/patches.elf
../tools/build-tools/N64Recomp patches.toml
cd ..
```

### 5. Build the NRO

```sh
bash port/switch/build.sh
```

This writes `port/switch/build/rs64recomp.nro`. Set `DEVKITPRO` if devkitPro is not in
`/opt/devkitpro`.

For the release build (quiet log, LTO, and PGO when `port/pgo/*.gcda` profiles exist):

```sh
RS64_RELEASE=1 bash port/switch/build.sh
```

This writes `port/switch/build-release/rs64recomp.nro`. Without PGO profiles the release
build runs without PGO. `RS64_LTO=1` turns LTO on for a default build.

The script applies `port/switch/patches/n64modernruntime.patch` and
`n64recomp.patch` if they are not applied yet, and writes
`port/RecompiledPatches/patches_bin.c` from `port/patches/patches.bin`.

### 6. Optional: build the mods and the release zip

The release zip holds the NRO and the Switch ship-list mods from
`port/mods/platforms.json`:

```sh
cmake -DPLATFORM=switch \
  -DRECOMP_MOD_TOOL="$PWD/tools/build-tools/RecompModTool" \
  -P port/tools/mods/build_code_mods.cmake
cmake -DSRC="$PWD/port/mods" -DDST="$PWD/port/switch/stage/mods" -DPLATFORM=switch \
  -P port/tools/mods/stage_mods.cmake
python3 port/switch/tools/package_release.py
```

If you use the n64-tools MIPS toolchain, add
`-DMIPS_TOOLCHAIN_DIR=<toolchain-root>` to the first `cmake` command. The zip is written
to `port/switch/build-release/rs64recomp-switch.zip`.

## Notes

- Generated files are included in the repository so no shader tools are needed to
  build: the deko3d shader files in `repo/lib/rt64/src/shaders/deko3d/`, the GLSL
  sources in `repo/lib/uam/generated/`, and `tools/shader-tools/spirv-cross-src/`.
  Maintainer regeneration steps are in `port/switch/patches/README.md` and
  `port/switch/README.md`.
- The recompiled game functions (`port/RecompiledFuncs/`), the microcode outputs,
  `patches.bin` and `state_table.inl` are generated from your own ROM as shown above.
- Development helpers for FTP test runs, log analysis and PGO are kept out of the
  repository.

## Credits

- [Rogue Squadron 64 Recompiled](https://github.com/MikeSemicolonD/RogueSquadron64Recomp)
  (MikeSemicolonD and contributors): the PC port that this port builds on.
- [rs64-nx](https://github.com/FurryLilManChild/rs64-nx) (FurryLilManChild): the
  first Switch port that this port started from.
- rogue_squadron64 decomp (Tmcg2 and contributors): function symbols and notes.
- [N64Recomp](https://github.com/N64Recomp/N64Recomp) and
  [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) (Wiseguy and
  contributors): the recompiler and runtime.
- RT64 (DarioSamo and contributors) and [plume](https://github.com/renderbag/plume)
  (renderbag and contributors): the renderer and its graphics back ends.
- [DK64Recomp-NX](https://github.com/Trinalord777/DK64Recomp-NX) (Trinalord777): the base
  of the Switch layer.
- [renut](https://github.com/masterspike52/reNut) (masterspike52 and contributors) and the
  [renut Switch ports](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)
  (ChanseyIsTheBest and contributors): adapted FSR1, MAKO, SMAA and FXAA shader code and
  settings, the SaltyNX FPS block, the PGO method and many deko3d fixes.
- LegacyOfDockness (PalindromicBreadLoaf): the Castlevania Switch layer shared with this
  port.
- lsfg-deko3d (PalindromicBreadLoaf; parts from the Dolphin Emulator Project and PPSSPP
  Project): LSFG frame generation on deko3d. Vista (aks796) and blacklight_reswitch
  (lemasterxar5): LSFG preparation references. Lossless Scaling (THS): the user must own
  it; its DLL and shader cache are not included.
- [MAKO](https://github.com/eugeniosegala/MAKO) (Eugenio Segala, GPL-3.0-or-later): the
  sharp upscaler. SMAA (Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro
  and Diego Gutierrez, MIT): subpixel anti-aliasing. AMD FidelityFX FSR1 (AMD, MIT): FSR1
  shader code. FXAA (Timothy Lottes, NVIDIA): the FXAA method.
- [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) (Khronos Group).
- deko3d and uam (fincs and devkitPro), [libnx](https://github.com/switchbrew/libnx)
  (switchbrew), [SDL](https://github.com/libsdl-org/SDL) (Sam Lantinga and contributors),
  devkitPro.
- SaltyNX, Status Monitor Overlay and ReverseNX-RT (masagrator), and nfsmw-nx (StevensND):
  the overlay shared block format.
- Other bundled libraries keep their own credits and licenses in `port/licenses/`,
  `repo/licenses/` and the license files in each project folder.

This project is not associated with, sponsored or endorsed by Nintendo, Disney,
Lucasfilm Games or Factor 5. It contains no ROM data and requires a legally obtained
copy of the game.
