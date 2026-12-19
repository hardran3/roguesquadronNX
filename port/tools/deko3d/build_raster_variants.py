#!/usr/bin/env python3
"""Build the embedded DKSH cache for the Switch deko3d specialized raster shaders.

For every 5-word combo line in shader_combos.txt (otherMode.L, otherMode.H,
colorCombiner.L, colorCombiner.H, flags) this compiles the two stages that
plume_deko3d's loadVariant would compile for the same specialization
constants:

  * pixel shader: RasterPSSpecConstantSlots, or ...SlotsFlat when flags bit 3
    (smoothShade) is clear; constants 0..4.
  * vertex shader: RasterVSSpecConstant, or ...Flat; constants 0, 1, 4.

The variant key is the FNV-1a 64 of the GLSL text with the "#define
SPIRV_CROSS_CONSTANT_ID_<id> <value>u" lines inserted after the first line,
exactly as Deko3DDevice::loadVariant builds it. The cache is keyed by that
hash, so a shader change invalidates every old entry by itself.

The output header (deko3d_raster_variants.h) is generated into the ignored
deko3d shader blob directory. It holds the combo list (for the known-combo
check in RasterShaderCache::submit), a key-sorted entry index and the DKSH
bytes.

Run after gen_deko3d_shaders.py regenerated the blobs:

  python3 port/tools/deko3d/build_raster_variants.py \
      --blobs repo/lib/rt64/src/shaders/deko3d \
      --combos port/tools/d3d11/shader_combos.txt \
      --uam tools/shader-tools/uam-build/uam \
      --out repo/lib/rt64/src/shaders/deko3d/deko3d_raster_variants.h
"""
import argparse
import concurrent.futures
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile

MAGIC = 0x334B4442
FNV_OFFSET = 0xcbf29ce484222325
FNV_PRIME = 0x100000001b3


def fnv1a64(data: bytes) -> int:
    h = FNV_OFFSET
    for b in data:
        h ^= b
        h = (h * FNV_PRIME) & 0xFFFFFFFFFFFFFFFF
    return h


def read_blob(blobs_dir: pathlib.Path, name: str):
    path = blobs_dir / f"{name}BlobDEKO3D.h"
    text = path.read_text()
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", text))
    magic, stage, glsl_size, dksh_size = struct.unpack_from("<IIII", data, 0)
    if magic != MAGIC:
        raise SystemExit(f"{path}: bad magic {magic:#x}")
    if 16 + glsl_size + dksh_size != len(data):
        raise SystemExit(f"{path}: bad sizes ({glsl_size}, {dksh_size}, {len(data)})")
    glsl = data[16:16 + glsl_size].decode("utf-8")
    return stage, glsl, dksh_size


def spec_defaults(glsl: str):
    """Same list as plume_deko3d's parseSpecDefaults: (id, value), sorted by id."""
    found = {}
    for m in re.finditer(r"#define SPIRV_CROSS_CONSTANT_ID_(\d+)\s+(0[xX][0-9A-Fa-f]+|\d+)u?", glsl):
        found.setdefault(int(m.group(1)), int(m.group(2), 0))
    return sorted(found.items())


def variant_source(glsl: str, defaults, values):
    defines = "".join(
        f"#define SPIRV_CROSS_CONSTANT_ID_{i} {values[i]}u\n"
        for i, default in defaults
        if i in values and values[i] != default
    )
    nl = glsl.find("\n")
    if not defines or nl < 0:
        return glsl
    return glsl[:nl + 1] + defines + glsl[nl + 1:]


def compile_one(job):
    key, stage, source, uam, flags = job
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, "v.glsl")
        out = os.path.join(tmp, "v.dksh")
        with open(src, "wb") as f:
            f.write(source.encode("utf-8"))
        env = dict(os.environ, UAM_BANJO_FLAGS=str(flags))
        r = subprocess.run([uam, "-s", stage, "-o", out, src], capture_output=True, text=True, env=env)
        if r.returncode != 0 or not os.path.isfile(out):
            return key, stage, None, (r.stdout + r.stderr).strip()[:600]
        data = open(out, "rb").read()
        if len(data) < 16 or data[:4] != b"DKSH":
            return key, stage, None, "uam output is not DKSH"
        return key, stage, data, ""


def main():
    root = pathlib.Path(__file__).resolve().parents[3]
    ap = argparse.ArgumentParser()
    ap.add_argument("--blobs", default=str(root / "repo/lib/rt64/src/shaders/deko3d"))
    ap.add_argument("--combos", default=str(root / "port/tools/d3d11/shader_combos.txt"))
    ap.add_argument("--uam", default=str(root / "tools/shader-tools/uam-build/uam"))
    ap.add_argument("--out", default=str(root / "repo/lib/rt64/src/shaders/deko3d/deko3d_raster_variants.h"))
    ap.add_argument("--uam-flags", type=int, default=1471)
    ap.add_argument("--jobs", type=int, default=min(16, os.cpu_count() or 4))
    args = ap.parse_args()

    blobs_dir = pathlib.Path(args.blobs)
    shader_names = [
        "RasterPSSpecConstantSlots",
        "RasterPSSpecConstantSlotsFlat",
        "RasterVSSpecConstant",
        "RasterVSSpecConstantFlat",
    ]
    shaders = {}
    for name in shader_names:
        stage, glsl, default_dksh = read_blob(blobs_dir, name)
        shaders[name] = (stage, glsl, spec_defaults(glsl))
        print(f"blob {name:34s} stage={stage} glsl={len(glsl)} defaultDksh={default_dksh} specIds={[i for i, _ in shaders[name][2]]}")

    combos = []
    for line in pathlib.Path(args.combos).read_text().splitlines():
        words = line.split()
        if len(words) >= 5:
            combos.append(tuple(int(w, 16) for w in words[:5]))
    if not combos:
        raise SystemExit("no combos read")

    jobs = {}
    combo_entries = []
    for om_l, om_h, cc_l, cc_h, flags in combos:
        smooth = (flags >> 3) & 1
        ps_name = "RasterPSSpecConstantSlots" + ("" if smooth else "Flat")
        vs_name = "RasterVSSpecConstant" + ("" if smooth else "Flat")
        values = {0: om_l, 1: om_h, 2: cc_l, 3: cc_h, 4: flags}
        keys = []
        for name, stage_name in ((ps_name, "frag"), (vs_name, "vert")):
            stage, glsl, defaults = shaders[name]
            source = variant_source(glsl, defaults, values)
            key = fnv1a64(source.encode("utf-8"))
            jobs.setdefault(key, (stage_name, source))
            keys.append((key, name, stage_name, source))
        combo_entries.append(((om_l, om_h, cc_l, cc_h, flags), keys))

    print(f"{len(combos)} combos, {len(jobs)} unique stage variants to compile (uam flags {args.uam_flags}, {args.jobs} jobs)")

    results = {}
    failures = []
    work = [(key, stage_name, source, args.uam, args.uam_flags) for key, (stage_name, source) in jobs.items()]
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        done = 0
        for key, stage, data, err in pool.map(compile_one, work):
            done += 1
            if data is None:
                failures.append((key, stage, err))
            else:
                results[key] = data
            if done % 25 == 0 or done == len(work):
                print(f"  compiled {done}/{len(work)}")
    if failures:
        for key, stage, err in failures[:10]:
            print(f"FAIL key={key:016x} stage={stage}: {err}", file=sys.stderr)
        raise SystemExit(f"{len(failures)} variant compiles failed")

    # Verify every combo's two stage keys compiled.
    for combo, keys in combo_entries:
        for key, name, stage_name, source in keys:
            if key not in results:
                raise SystemExit(f"missing compiled key {key:016x} for {name}")

    entries = sorted((key, data) for key, data in results.items())
    blob = bytearray()
    index = []
    for key, data in entries:
        index.append((key, len(blob), len(data)))
        blob.extend(data)

    out = pathlib.Path(args.out)
    lines = [
        "// Generated by port/tools/deko3d/build_raster_variants.py. Do not edit.",
        "#pragma once",
        "",
        "#include <stdint.h>",
        "",
        f"static const uint32_t rs64RasterVariantCombos[{len(combos)}][5] = {{",
    ]
    for combo in combos:
        lines.append("    { " + ", ".join(f"0x{w:08X}u" for w in combo) + " },")
    lines += [
        "};",
        "",
        f"struct Rs64RasterVariantEntry {{ uint64_t key; uint32_t offset; uint32_t size; }};",
        f"static const Rs64RasterVariantEntry rs64RasterVariantEntries[{len(index)}] = {{",
    ]
    for key, offset, size in index:
        lines.append(f"    {{ 0x{key:016X}ull, {offset}u, {size}u }},")
    lines += [
        "};",
        "",
        f"static const unsigned char rs64RasterVariantData[{len(blob)}] = {{",
    ]
    for i in range(0, len(blob), 32):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in blob[i:i + 32]) + ",")
    lines += [
        "};",
        "",
    ]
    out.write_text("\n".join(lines))
    print(f"wrote {out}: {len(combos)} combos, {len(index)} variants, {len(blob)} bytes DKSH, {out.stat().st_size} bytes source")


if __name__ == "__main__":
    main()
