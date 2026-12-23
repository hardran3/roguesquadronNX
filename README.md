# Rogue Squadron 64 Recompiled — Nintendo Switch port

Homebrew (.nro) port of
[Rogue Squadron 64 Recompiled](https://github.com/MikeSemicolonD/RogueSquadron64Recomp)
(Star Wars: Rogue Squadron, N64, USA v1.0) for Nintendo Switch.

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

The Nintendo Switch port and its `port/switch/` code are under the GNU GPL v3
(`port/switch/LICENSE`). Each bundled project keeps its own license file. No game ROM,
Nintendo code or LSFG `Lossless.dll` is included.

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

## Install on the Switch

1. Put the port in `sdmc:/switch/rs64recomp/` on the SD card:
   - From a release zip: extract the zip at the root of the SD card. This creates
     `sdmc:/switch/rs64recomp/rs64recomp.nro` and `sdmc:/switch/rs64recomp/mods/`.
   - From your own build: make the folder `sdmc:/switch/rs64recomp/` and copy
     `port/switch/build-release/rs64recomp.nro` (or `port/switch/build/rs64recomp.nro`)
     into it as `rs64recomp.nro`. Copy the staged `mods/` folder there too if you
     built the mods.
2. Copy the ROM into the same folder, `sdmc:/switch/rs64recomp/`.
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
- Credits: Rogue Squadron 64 Recompiled (MikeSemicolonD and contributors), the
  rogue_squadron64 decomp, N64Recomp and N64ModernRuntime (Wiseguy and contributors),
  RT64 and plume (Dario and contributors), the DK64Recomp-NX Switch layer
  (Trinalord777), SPIRV-Cross (Khronos Group), devkitPro, libnx and SDL.

This project is not associated with, sponsored or endorsed by Nintendo, Disney,
Lucasfilm Games or Factor 5. It contains no ROM data and requires a legally obtained
copy of the game.
