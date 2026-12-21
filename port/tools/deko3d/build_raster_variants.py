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
import json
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

# Diagnostic test only (--trivial-ps): every combo uses this constant-color pixel shader.
TRIVIAL_PS_GLSL = (
    "#version 460\n"
    "layout(location = 0) out vec4 out_var_SV_TARGET0;\n"
    "void main() { out_var_SV_TARGET0 = vec4(0.0, 1.0, 0.0, 1.0); }\n"
)

# Minimal driver for re-spirv's optimizer: <in.spv> <out.spv> <spec0> <spec1> <spec2> <spec3> <spec4>.
RESPIRV_DRIVER_CPP = r'''
#include "re-spirv.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
int main(int argc, char **argv) {
    if (argc != 8) { fprintf(stderr, "usage: respirv-spec in.spv out.spv v0 v1 v2 v3 v4\n"); return 1; }
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    respv::Shader shader;
    if (!shader.parse(data.data(), data.size())) { fprintf(stderr, "parse failed\n"); return 1; }
    std::vector<respv::SpecConstant> specs;
    for (int i = 0; i < 5; i++) specs.emplace_back((uint32_t)i, std::vector<uint32_t>{(uint32_t)strtoul(argv[3 + i], nullptr, 0)});
    std::vector<uint8_t> out;
    if (!respv::Optimizer::run(shader, specs.data(), specs.size(), out)) { fprintf(stderr, "optimizer failed\n"); return 1; }
    std::ofstream f(argv[2], std::ios::binary);
    f.write((const char *)out.data(), (std::streamsize)out.size());
    fprintf(stdout, "%zu\n", out.size());
    return 0;
}
'''


def build_respirv_spec(root: pathlib.Path) -> pathlib.Path:
    """Build a small re-spirv tool that keeps OpName/OpMemberName, so SPIRV-Cross keeps the
    original resource names for the combined-sampler rewrite."""
    respv_dir = root / "repo/lib/rt64/src/contrib/re-spirv"
    headers_dir = respv_dir / "external/SPIRV-Headers/include"
    source_path = respv_dir / "re-spirv.cpp"
    if not source_path.is_file() or not headers_dir.is_dir():
        raise SystemExit("re-spirv source or SPIRV-Headers not found under repo/lib/rt64/src/contrib/re-spirv")
    build_dir = pathlib.Path(tempfile.gettempdir()) / "rs64-respirv-spec-build"
    build_dir.mkdir(parents=True, exist_ok=True)
    exe = build_dir / "respirv-spec"
    driver = build_dir / "spec_main.cpp"
    patched = build_dir / "re-spirv-names.cpp"
    source = source_path.read_text()
    old_ignore = """        case SpvOpSource:
        case SpvOpName:
        case SpvOpMemberName:
            return true;"""
    new_ignore = """        case SpvOpSource:
            return true;"""
    old_copy = """            SpvOp opCode = SpvOp(optimizedWords[wordIndex] & 0xFFFFU);
            if (rContext.options.removeDeadCode && SpvIsIgnored(opCode)) {
                continue;
            }"""
    new_copy = old_copy + """
            if ((opCode == SpvOpName) || (opCode == SpvOpMemberName)) {
                if (wordIndex + 1 >= rContext.shader.spirvWordCount) continue;
                uint32_t targetId = optimizedWords[wordIndex + 1];
                if (targetId < rContext.shader.results.size()) {
                    uint32_t targetInstr = rContext.shader.results[targetId].instructionIndex;
                    if (targetInstr != UINT32_MAX) {
                        uint32_t targetWord = rContext.shader.instructions[targetInstr].wordIndex;
                        if (optimizedWords[targetWord] == UINT32_MAX) continue;
                    }
                }
            }"""
    if old_ignore not in source or old_copy not in source:
        raise SystemExit("re-spirv.cpp changed: cannot apply the keep-names patch")
    patched_text = source.replace(old_ignore, new_ignore).replace(old_copy, new_copy)
    if not exe.is_file() or patched.read_text() != patched_text:
        patched.write_text(patched_text)
        driver.write_text(RESPIRV_DRIVER_CPP)
        cmd = ["g++", "-O2", "-std=c++17", "-I", str(respv_dir.parent), "-I", str(respv_dir), "-I", str(headers_dir),
               str(patched), str(driver), "-o", str(exe)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0 or not exe.is_file():
            raise SystemExit("failed to build respirv-spec: " + (r.stderr or r.stdout)[-800:])
    return exe


def compile_special_ps(key, stage_name, ps_name, values, real_source, cfg):
    """Compile one pixel shader from SPIR-V specialized and cleaned by re-spirv, then
    SPIRV-Cross GLSL and the deko3d rewrite. Falls back to the generic GLSL on any failure."""
    tmp = None
    try:
        tmp = tempfile.TemporaryDirectory()
        tdir = pathlib.Path(tmp.name)
        opt = tdir / "opt.spv"
        r = subprocess.run([str(cfg["respirv"]), str(cfg["spv"]), str(opt)] + [f"{v:#x}" for v in values],
                           capture_output=True, text=True)
        if r.returncode != 0 or not opt.is_file():
            raise RuntimeError("re-spirv failed: " + (r.stderr or r.stdout).strip()[:200])
        sc_base = [str(cfg["spirv_cross"]), str(opt), "--version", "460", "--no-es",
                   "--combined-samplers-inherit-bindings", "--glsl-emit-push-constant-as-ubo"]
        r = subprocess.run(sc_base, capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError("spirv-cross failed: " + (r.stderr or r.stdout).strip()[:200])
        r2 = subprocess.run(sc_base + ["--reflect"], capture_output=True, text=True)
        if r2.returncode != 0:
            raise RuntimeError("spirv-cross --reflect failed: " + (r2.stderr or r2.stdout).strip()[:200])
        refl = json.loads(r2.stdout)
        rewritten, _info = cfg["g"].rewrite_shader(ps_name, r.stdout, refl, cfg["layouts"][ps_name], "PS")
        src = tdir / "v.glsl"
        out = tdir / "v.dksh"
        src.write_text(rewritten)
        env = dict(os.environ, UAM_BANJO_FLAGS=str(cfg["uam_flags"]))
        rr = subprocess.run([str(cfg["uam"]), "-s", "frag", "-o", str(out), str(src)], capture_output=True, text=True, env=env)
        if rr.returncode != 0 or not out.is_file():
            raise RuntimeError("uam failed: " + ((rr.stdout or "") + (rr.stderr or "")).strip()[-200:])
        data = out.read_bytes()
        if len(data) < 16 or data[:4] != b"DKSH":
            raise RuntimeError("uam output is not DKSH")
        return key, stage_name, data, ""
    except Exception as exc:
        k, st, data, err = compile_one((key, "frag", real_source, cfg["uam"], cfg["uam_flags"]))
        if data is not None:
            return k, st, data, ""
        return key, stage_name, None, f"{exc}; generic compile failed: {err}"
    finally:
        if tmp is not None:
            tmp.cleanup()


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
    ap.add_argument("--trivial-ps", action="store_true", help="diagnostic: constant-color pixel shader for every combo")
    ap.add_argument("--specialize-ps", dest="specialize_ps", action="store_true", default=True,
                    help="specialize the pixel shader SPIR-V with re-spirv before compiling (default)")
    ap.add_argument("--no-specialize-ps", dest="specialize_ps", action="store_false")
    ap.add_argument("--spirv-dir", default=str(root / "tools/shader-tools/gen-1.0.5/spirv"))
    ap.add_argument("--spirv-cross", default=str(root / "tools/shader-tools/spirv-cross-build/spirv-cross"))
    ap.add_argument("--respirv", default="", help="prebuilt respirv-spec tool (built automatically when empty)")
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

    special_cfg = None
    if args.specialize_ps and not args.trivial_ps:
        sys.path.insert(0, str(root / "repo/lib/rt64/src/tools/deko3d"))
        import gen_deko3d_shaders as g
        sets = g.parse_descriptor_sets(root / "repo/lib/rt64")
        ps_names = ("RasterPSSpecConstantSlots", "RasterPSSpecConstantSlotsFlat")
        layouts = {name: g.Layout(name, g.RASTER, sets) for name in ps_names}
        spv_dir = pathlib.Path(args.spirv_dir)
        for name in ps_names:
            if not (spv_dir / (name + ".spv")).is_file():
                raise SystemExit(f"missing {spv_dir / (name + '.spv')}; pass --no-specialize-ps to skip")
        special_cfg = {
            "g": g,
            "layouts": layouts,
            "spv_dir": spv_dir,
            "spirv_cross": pathlib.Path(args.spirv_cross),
            "respirv": pathlib.Path(args.respirv) if args.respirv else build_respirv_spec(root),
            "uam": args.uam,
            "uam_flags": args.uam_flags,
        }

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
            real_source = variant_source(glsl, defaults, values)
            # The runtime looks variants up by the hash of the real source text.
            key = fnv1a64(real_source.encode("utf-8"))
            if args.trivial_ps and stage_name == "frag":
                jobs.setdefault(key, ("source", stage_name, TRIVIAL_PS_GLSL))
            elif stage_name == "frag" and special_cfg is not None:
                jobs.setdefault(key, ("special", stage_name, name, (om_l, om_h, cc_l, cc_h, flags), real_source))
            else:
                jobs.setdefault(key, ("source", stage_name, real_source))
            keys.append((key, name, stage_name, real_source))
        combo_entries.append(((om_l, om_h, cc_l, cc_h, flags), keys))

    print(f"{len(combos)} combos, {len(jobs)} unique stage variants to compile (uam flags {args.uam_flags}, {args.jobs} jobs, specialize_ps={special_cfg is not None})")

    results = {}
    failures = []
    # Compile each distinct source once (the diagnostic trivial PS is the same for every combo).
    by_source = {}
    tasks = []
    for key, job in jobs.items():
        if job[0] == "source":
            by_source.setdefault((job[1], job[2]), []).append(key)
        else:
            tasks.append(("special", [key], job))
    for group, group_keys in by_source.items():
        tasks.append(("source", group_keys, (group[0], group[1])))

    def run_task(task):
        kind, task_keys, payload = task
        if kind == "source":
            stage_name, source = payload
            k, st, data, err = compile_one((task_keys[0], stage_name, source, args.uam, args.uam_flags))
            return task_keys, data, err
        _, stage_name, ps_name, values, real_source = payload
        cfg = dict(special_cfg)
        cfg["spv"] = special_cfg["spv_dir"] / (ps_name + ".spv")
        k, st, data, err = compile_special_ps(task_keys[0], stage_name, ps_name, values, real_source, cfg)
        return task_keys, data, err

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        done = 0
        for task_keys, data, err in pool.map(run_task, tasks):
            done += 1
            if data is None:
                failures.append((task_keys[0], jobs[task_keys[0]][1], err))
            else:
                for key in task_keys:
                    results[key] = data
            if done % 25 == 0 or done == len(tasks):
                print(f"  compiled {done}/{len(tasks)}")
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
