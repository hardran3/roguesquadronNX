#!/usr/bin/env python3
"""Pack the Switch release zip: the NRO and the staged mods, ready for the SD card root.

The zip holds switch/rs64recomp/rs64recomp.nro and switch/rs64recomp/mods/<staged entries>.
Extract it at the root of the SD card. Do not add config files, logs, saves, Lossless.dll or
any LSFG cache; the app creates its own config and log folders on first start.

Run the mod build and stage steps first (see port/switch/README.md):
    cmake -DPLATFORM=switch -DRECOMP_MOD_TOOL=... -DMIPS_TOOLCHAIN_DIR=... -P port/tools/mods/build_code_mods.cmake
    cmake -DSRC=port/mods -DDST=port/switch/stage/mods -DPLATFORM=switch -P port/tools/mods/stage_mods.cmake
    python3 port/switch/tools/package_release.py
"""
import argparse
import hashlib
import os
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DEFAULT_NRO = ROOT / "port/switch/build-release/rs64recomp.nro"
DEFAULT_MODS = ROOT / "port/switch/stage/mods"
DEFAULT_OUT = ROOT / "port/switch/build-release/rs64recomp-switch.zip"
PREFIX = "switch/rs64recomp"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def mod_files(mods_dir):
    for entry in sorted(os.listdir(mods_dir)):
        path = Path(mods_dir) / entry
        if path.is_file():
            yield path, f"{PREFIX}/mods/{entry}"
        elif path.is_dir():
            for base, dirs, names in os.walk(path):
                dirs.sort()
                for name in sorted(names):
                    full = Path(base) / name
                    rel = full.relative_to(mods_dir).as_posix()
                    yield full, f"{PREFIX}/mods/{rel}"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nro", default=str(DEFAULT_NRO))
    ap.add_argument("--mods", default=str(DEFAULT_MODS))
    ap.add_argument("--out", default=str(DEFAULT_OUT))
    ap.add_argument("--no-mods", action="store_true", help="pack the NRO only")
    args = ap.parse_args()

    nro = Path(args.nro)
    if not nro.is_file():
        print(f"missing NRO: {nro}")
        return 2

    items = [(nro, f"{PREFIX}/rs64recomp.nro")]

    if not args.no_mods:
        mods_dir = Path(args.mods)
        if not mods_dir.is_dir():
            print(f"missing staged mods folder: {mods_dir}")
            return 2
        for path, arcname in mod_files(mods_dir):
            name = path.name.lower()
            arc_lower = arcname.lower()
            if name == "lossless.dll" or "/lsfg/" in arc_lower or arc_lower.endswith(".dll"):
                raise SystemExit(f"refusing to pack {path}: never ship Lossless.dll or LSFG files")
            if not path.is_file():
                continue
            items.append((path, arcname))

    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for path, arcname in items:
            z.write(path, arcname)

    print(f"packed {len(items)} files into {out} ({out.stat().st_size} bytes)")
    print(f"sha256 {sha256(out)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
