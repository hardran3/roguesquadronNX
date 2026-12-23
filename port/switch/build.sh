#!/usr/bin/env bash
# Builds switch/build/rs64recomp.nro.
# First generate the code from your ROM and build the patches (see README.md).
set -euo pipefail
cd "$(dirname "$0")/.."

# The Switch changes to pinned submodules live in switch/patches, so the submodules stay on
# their upstream commits. Applying twice is a no-op.
apply_patch() {  # <submodule dir> <patch file>
    if git -C "$1" apply --reverse --check "$PWD/$2" 2>/dev/null; then
        return
    fi
    git -C "$1" apply "$PWD/$2"
}
apply_patch lib/N64ModernRuntime switch/patches/n64modernruntime.patch
apply_patch lib/N64ModernRuntime/N64Recomp switch/patches/n64recomp.patch

[ -f patches/patches.bin ] || { echo "patches/patches.bin missing: build the patches first (see README.md)" >&2; exit 1; }

# patches_bin.c/.h are what upstream's file_to_c tool produces from patches.bin.
python3 - <<'PY'
from pathlib import Path
data = Path("patches/patches.bin").read_bytes()
body = ", ".join(str(b - 256 if b > 127 else b) for b in data)
Path("RecompiledPatches/patches_bin.c").write_text(
    f"extern const char rs64_patches_bin[{len(data)}];\n"
    f"const char rs64_patches_bin[{len(data)}] = {{{body}}};\n")
Path("RecompiledPatches/patches_bin.h").write_text(
    f"#pragma once\nextern \"C\" const char rs64_patches_bin[{len(data)}];\n")
PY

# CVNX_DEV=1 builds the remote test harness into switch/build-dev, a separate tree so a release build
# (switch/build) can never pick it up. RS64_PGO=generate/use and RS64_LTO=1 use their own build trees.
BUILD_DIR=build
EXTRA_ARGS=""
if [ "${CVNX_DEV:-0}" = 1 ]; then
    BUILD_DIR=build-dev
fi
# RS64_RELEASE=1: quiet log (startup block, errors and one exit summary), with PGO + LTO on by default.
# PGO use needs merged profiles in pgo/; without them, build without PGO (RS64_PGO=generate makes them).
if [ "${RS64_RELEASE:-0}" = 1 ]; then
    RS64_PGO="${RS64_PGO-use}"
    if [ "$RS64_PGO" = use ] && ! compgen -G "pgo/*.gcda" >/dev/null; then
        echo "no PGO profiles in pgo/: building without PGO" >&2
        RS64_PGO=""
    fi
    RS64_LTO="${RS64_LTO:-1}"
fi
GIT_COMMIT="unknown"
if command -v git >/dev/null 2>&1; then
    GIT_COMMIT="$(git -C .. rev-parse --short HEAD 2>/dev/null || echo unknown)"
fi
EXTRA_ARGS="$EXTRA_ARGS -DRS64_GIT_COMMIT=${GIT_COMMIT}"
if [ "${RS64_PGO:-}" = generate ]; then
    BUILD_DIR=build-pgo-gen
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_PGO=generate"
elif [ "${RS64_PGO:-}" = use ]; then
    BUILD_DIR=build-pgo-use
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_PGO=use"
fi
if [ "${RS64_LTO:-0}" = 1 ]; then
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_LTO=ON"
fi
if [ -n "${RS64_PGO_DIR:-}" ]; then
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_PGO_DIR=${RS64_PGO_DIR}"
fi
if [ "${RS64_HEAVY_DIAG:-0}" = 1 ]; then
    BUILD_DIR="${BUILD_DIR}-heavy-diag"
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_HEAVY_DIAG=ON"
fi
if [ "${RS64_NO_RAM_LOG:-0}" = 1 ]; then
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_NO_RAM_LOG=ON"
else
    # Pass OFF explicitly: the CMake cache keeps an earlier ON otherwise.
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_NO_RAM_LOG=OFF"
fi
if [ "${RS64_RELEASE:-0}" = 1 ]; then
    # Release has its own tree, even when PGO/LTO are on. Pass OFF explicitly so a reused cache clears it.
    BUILD_DIR=build-release
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_RELEASE=ON"
else
    EXTRA_ARGS="$EXTRA_ARGS -DRS64_RELEASE=OFF"
fi

# Uses the devkitPro install in $DEVKITPRO (default /opt/devkitpro) with switch-sdl2 and deko3d
# (libnx).
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
"$DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-cmake" -S switch -B "switch/$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release $EXTRA_ARGS
cmake --build "switch/$BUILD_DIR" -j"$(nproc)"
ls -la "switch/$BUILD_DIR/rs64recomp.nro"
