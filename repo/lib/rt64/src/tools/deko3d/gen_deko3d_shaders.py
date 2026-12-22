#!/usr/bin/env python3
"""Generate RT64's Switch/deko3d shader blobs.

Compiles every shader the Switch renderer needs through:
    HLSL -> DXC (SPIR-V) -> SPIRV-Cross (GLSL 4.60 + reflection) -> rewrite -> uam (validation)

The rewrite maps every resource to the bindings plume_deko3d's Deko3DPipelineLayout
assigns (sequential UBO/SSBO slots across the pipeline's descriptor sets, push
constants at UBO slot 5), turns sampled image + sampler pairs into bindless
texture handle macros (image id | sampler id << 20), and writes the
"// banjo-dk ubo=.. ssbo=.. tex=.." usage line plume_deko3d parses.

Output: one C header per shader (<Stem>BlobDEKO3D.h) with the Deko3DShaderBlob
header expected by createShader:
    magic 0x334B4442, DkStage, glslSize, dkshSize (0: compiled by the backend).
"""
import argparse
import json
import os
import pathlib
import re
import shlex
import struct
import subprocess
import sys

DXC_COMMON = ["-I", "src"]

# kind -> DXC stage options. Vertex shaders are compiled WITHOUT -fvk-invert-y:
# deko3d uses the top-left origin and D3D clip space.
OPT_SETS = {
    "PS": ["-E", "PSMain", "-T", "ps_6_3"],
    "VS": ["-E", "VSMain", "-T", "vs_6_3"],
    "CS": ["-E", "CSMain", "-T", "cs_6_3"],
    "EXPLICIT_PS": ["-E", "PSMain", "-T", "ps_6_3"],
    "EXPLICIT_VS": ["-E", "VSMain", "-T", "vs_6_3"],
    "EXPLICIT_CS": ["-E", "CSMain", "-T", "cs_6_3"],
}
UAM_STAGE = {"PS": "frag", "VS": "vert", "CS": "comp",
             "EXPLICIT_PS": "frag", "EXPLICIT_VS": "vert", "EXPLICIT_CS": "comp"}
DK_STAGE = {"VS": 0, "EXPLICIT_VS": 0, "PS": 4, "EXPLICIT_PS": 4, "CS": 5, "EXPLICIT_CS": 5}

MAGIC = 0x334B4442

# Shader -> descriptor set layout (list of descriptor set specs in set order).
# A set spec is either a struct name or a (struct name, kwargs) tuple.
RASTER = "RASTER"

COMMON_SET = ("FramebufferRendererDescriptorCommonSet", {})
TEX_SET = ("FramebufferRendererDescriptorTextureSet", {"textureCacheSize": 8, "slots": True})
TMEM_SET = ("FramebufferRendererDescriptorTextureSet", {"textureCacheSize": 4, "slots": True})
FB_SET = ("FramebufferRendererDescriptorFramebufferSet", {})
RASTER_SETS = [COMMON_SET, TEX_SET, TMEM_SET, FB_SET]

SWITCH_SHADERS = {
    "FullScreenVS": [],
    "IdleCS": [],
    "FbChangesClearCS": ["FramebufferClearChangesDescriptorSet"],
    "FbChangesDrawColorPS": ["FramebufferDrawChangesDescriptorSet"],
    "FbChangesDrawDepthPS": ["FramebufferDrawChangesDescriptorSet"],
    "FbReadAnyChangesCS": ["FramebufferReadChangesDescriptorBufferSet", "FramebufferReadChangesDescriptorChangesSet"],
    "FbReadAnyFullCS": ["FramebufferReadChangesDescriptorBufferSet", "FramebufferReadChangesDescriptorChangesSet"],
    "FbReinterpretCS": ["ReinterpretDescriptorSet"],
    "FbReinterpretCSHDR": ["ReinterpretDescriptorSet"],
    "FbWriteColorCS": ["FramebufferWriteDescriptorBufferSet", "FramebufferWriteDescriptorTextureSet"],
    "FbWriteDepthCS": ["FramebufferWriteDescriptorBufferSet", "FramebufferWriteDescriptorTextureSet"],
    "FbWriteDepthCSMS": ["FramebufferWriteDescriptorBufferSet", "FramebufferWriteDescriptorTextureSet"],
    "GaussianFilterRGB3x3CS": ["GaussianFilterDescriptorSet"],
    "BoxFilterCS": ["BoxFilterDescriptorSet"],
    "BoxFilterCSHDR": ["BoxFilterDescriptorSet"],
    "BicubicScalingCS": ["BicubicScalingDescriptorSet"],
    "HistogramAverageCS": ["HistogramAverageDescriptorSet"],
    "HistogramClearCS": ["HistogramClearDescriptorSet"],
    "HistogramSetCS": ["HistogramSetDescriptorSet"],
    "LuminanceHistogramCS": ["LuminanceHistogramDescriptorSet"],
    "RSPModifyCS": ["RSPModifyDescriptorSet"],
    "RSPWorldCS": ["RSPWorldDescriptorSet"],
    "RSPSmoothNormalCS": ["RSPSmoothNormalDescriptorSet"],
    "RSPVertexTestZCS": ["RSPVertexTestZDescriptorSet", "FramebufferRendererDescriptorFramebufferSet"],
    "RSPVertexTestZCSMS": ["RSPVertexTestZDescriptorSet", "FramebufferRendererDescriptorFramebufferSet"],
    "RtCopyColorToDepthPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyColorToDepth2XPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyColorToDepth4XPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyColorToDepth8XPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyDepthToColorPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyDepthToColor2XPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyDepthToColor4XPS": ["RenderTargetCopyDescriptorSet"],
    "RtCopyDepthToColor8XPS": ["RenderTargetCopyDescriptorSet"],
    "RS64LightsPS": ["RS64LightsDescriptorSet"],
    "RS64LightsUpsamplePS": ["RS64LightsUpsampleDescriptorSet"],
    "RS64HdrEncodePS": ["RS64HdrEncodeDescriptorSet"],
    "RS64DepthResolvePS": ["RenderTargetCopyDescriptorSet"],
    "RS64DepthCopyPS": ["RenderTargetCopyDescriptorSet"],
    "RS64TerrainVS": ["RS64TerrainDescriptorSet"],
    "RS64TerrainPS": ["RS64TerrainDescriptorSet"],
    "RS64VrHandsVS": ["RS64VrHandsDescriptorSet"],
    "RS64VrHandsMeshVS": ["RS64VrHandsDescriptorSet"],
    "RS64VrHandsPS": ["RS64VrHandsDescriptorSet"],
    "TextureCopyPS": ["TextureCopyDescriptorSet"],
    "TextureDecodeCS": ["TextureDecodeDescriptorSet"],
    "TextureResolveSamples2XPS": ["TextureCopyDescriptorSet"],
    "TextureResolveSamples4XPS": ["TextureCopyDescriptorSet"],
    "TextureResolveSamples8XPS": ["TextureCopyDescriptorSet"],
    "VideoInterfacePSRegular": ["VideoInterfaceDescriptorSet"],
    "VideoInterfacePSPixel": ["VideoInterfaceDescriptorSet"],
    "FxaaPS": ["VideoInterfaceDescriptorSet"],
    "RS64FsrEasuPS": ["VideoInterfaceDescriptorSet"],
    "RS64FsrRcasPS": ["VideoInterfaceDescriptorSet"],
    "RS64MakoPS": ["VideoInterfaceDescriptorSet"],
    "RS64SmaaEdgePS": ["VideoInterfaceDescriptorSet"],
    "RS64SmaaWeightsPS": ["RS64PostSmaaDescriptorSet"],
    "RS64SmaaBlendPS": ["RS64PostSmaaDescriptorSet"],
    "PostProcessPS": ["PostProcessDescriptorSet"],
    "ComposePS": ["RaytracingComposeDescriptorSet"],
    "RasterVSDynamic": RASTER,
    "RasterPSDynamicSlots": RASTER,
    "RasterVSSpecConstant": RASTER,
    "RasterVSSpecConstantFlat": RASTER,
    "RasterPSSpecConstantSlots": RASTER,
    "RasterPSSpecConstantSlotsMS": RASTER,
    "RasterPSSpecConstantSlotsFlat": RASTER,
    "RasterPSSpecConstantSlotsFlatMS": RASTER,
    "PostBlendDitherNoiseAddPS": RASTER,
    "PostBlendDitherNoiseSubPS": RASTER,
    "PostBlendDitherNoiseSubNegativePS": RASTER,
}

# RT64 descriptor range types (names as in RenderDescriptorRangeType).
CONSTANT_BUFFER = "CONSTANT_BUFFER"
CONSTANT_BUFFER_DYNAMIC = "CONSTANT_BUFFER_DYNAMIC"
FORMATTED_BUFFER = "FORMATTED_BUFFER"
READ_WRITE_FORMATTED_BUFFER = "READ_WRITE_FORMATTED_BUFFER"
TEXTURE = "TEXTURE"
READ_WRITE_TEXTURE = "READ_WRITE_TEXTURE"
SAMPLER = "SAMPLER"
STRUCTURED_BUFFER = "STRUCTURED_BUFFER"
READ_WRITE_STRUCTURED_BUFFER = "READ_WRITE_STRUCTURED_BUFFER"
BYTE_ADDRESS_BUFFER = "BYTE_ADDRESS_BUFFER"
READ_WRITE_BYTE_ADDRESS_BUFFER = "READ_WRITE_BYTE_ADDRESS_BUFFER"

CALL_TYPES = {
    "addConstantBuffer": CONSTANT_BUFFER,
    "addFormattedBuffer": FORMATTED_BUFFER,
    "addReadWriteFormattedBuffer": READ_WRITE_FORMATTED_BUFFER,
    "addTexture": TEXTURE,
    "addReadWriteTexture": READ_WRITE_TEXTURE,
    "addImmutableSampler": SAMPLER,
    "addSampler": SAMPLER,
    "addStructuredBuffer": STRUCTURED_BUFFER,
    "addReadWriteStructuredBuffer": READ_WRITE_STRUCTURED_BUFFER,
    "addByteAddressBuffer": BYTE_ADDRESS_BUFFER,
    "addReadWriteByteAddressBuffer": READ_WRITE_BYTE_ADDRESS_BUFFER,
}
UBO_TYPES = {CONSTANT_BUFFER, CONSTANT_BUFFER_DYNAMIC}
SSBO_TYPES = {STRUCTURED_BUFFER, READ_WRITE_STRUCTURED_BUFFER, BYTE_ADDRESS_BUFFER,
              READ_WRITE_BYTE_ADDRESS_BUFFER, FORMATTED_BUFFER, READ_WRITE_FORMATTED_BUFFER}
IMAGE_TYPES = {TEXTURE, READ_WRITE_TEXTURE}

# Formatted buffers (Buffer<T> / RWBuffer<T>) are bound as storage buffers by plume_deko3d.
# SPIRV-Cross emits them as samplerBuffer/uimageBuffer, so rewrite them into SSBO arrays
# with the element type of the underlying buffer format.
# name -> (glsl scalar/vector type, is vec4 array)
FORMATTED_BUFFER_TYPES = {
    "srcPos": ("float", False),
    "srcVel": ("float", False),
    "srcNorm": ("int", False),
    "srcIndices": ("uint", False),
    "srcModifyPos": ("uint", False),
    "gNewInput": ("uint", False),
    "gCurInput": ("uint", False),
    "gOutput": ("uint", False),
    "gWorldTransforms": ("vec4", True),
    "gViewProjTransforms": ("vec4", True),
}

# Formatted buffers whose view format is chosen at runtime by gConstants.siz (R8/R16/R32_UINT),
# as in RT64's native target. Read/write them by byte offset like the WebGPU TypedLoads helpers.
DYNAMIC_FORMATTED_BUFFERS = {
    "gNewInput": ("uint", False),
    "gCurInput": ("uint", False),
    "gOutput": ("uint", False),
}


def split_top_level_args(text, start):
    """Parse a call's arguments from just after '('; return (args, end_index_after_close)."""
    args = []
    depth = 1
    cur = []
    i = start
    while i < len(text):
        ch = text[i]
        if ch == "(":
            depth += 1
            cur.append(ch)
        elif ch == ")":
            depth -= 1
            if depth == 0:
                args.append("".join(cur).strip())
                return args, i + 1
            cur.append(ch)
        elif ch == "," and depth == 1:
            args.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
        i += 1
    raise RuntimeError("unbalanced call parentheses")


def rewrite_buffer_calls(text, call_name, var_name, transform):
    """Replace call_name(var_name, ...) calls with transform(args)."""
    needle = call_name + "("
    out = []
    i = 0
    changed = 0
    while True:
        k = text.find(needle, i)
        if k < 0:
            out.append(text[i:])
            break
        # Only rewrite calls whose first argument is exactly var_name.
        arg_start = k + len(needle)
        args, end = split_top_level_args(text, arg_start)
        if args and args[0] == var_name:
            out.append(text[i:k])
            out.append(transform(args))
            i = end
            changed += 1
        else:
            out.append(text[i:arg_start])
            i = arg_start
    result = "".join(out)
    if changed == 0:
        raise RuntimeError(f"no {call_name} calls for {var_name}")
    if f"{call_name}({var_name}," in result or f"{call_name}({var_name})" in result:
        raise RuntimeError(f"remaining {call_name} calls for {var_name}")
    return result


def parse_descriptor_sets(rt64):
    """Parse the builder.add*() calls of each RenderDescriptorSetBase struct."""
    sets = {}
    for rel in ("src/render/rt64_descriptor_sets.h", "src/render/rt64_rs64_descriptor_sets.h"):
        text = (rt64 / rel).read_text()
        for m in re.finditer(r"struct\s+(\w+)\s*:\s*RenderDescriptorSetBase\s*\{(.*?)\n    \};", text, re.S):
            name, body = m.group(1), m.group(2)
            if name == "FramebufferRendererDescriptorTextureSet":
                continue  # generated per layout below
            ranges = []
            pp_skip = 0
            for line in body.splitlines():
                stripped = line.strip()
                if pp_skip > 0:
                    if stripped.startswith("#if"):
                        pp_skip += 1
                    elif stripped.startswith("#endif"):
                        pp_skip -= 1
                    continue
                if stripped.startswith("#ifdef PLUME_WEBGPU_ENABLED"):
                    pp_skip = 1
                    continue
                # Everything after the raytracing branch is not in the Switch layout.
                if stripped.startswith("if (raytracing)"):
                    break
                cm = re.search(r"builder\.(add\w+)\s*\(([^)]*)\)", stripped)
                if not cm:
                    continue
                call, args = cm.group(1), cm.group(2)
                if call not in CALL_TYPES:
                    continue
                parts = [a.strip() for a in args.split(",")]
                binding = int(parts[0])
                count = 1
                if call in ("addTexture", "addReadWriteTexture") and len(parts) > 1 and parts[1].isdigit():
                    count = int(parts[1])
                ranges.append({"type": CALL_TYPES[call], "binding": binding, "count": count})
            sets[name] = ranges
    return sets


def make_texture_set_ranges(spec):
    count = int(spec.get("textureCacheSize", 0))
    if spec.get("slots", False):
        return [{"type": TEXTURE, "binding": k, "count": 1} for k in range(count)]
    return [{"type": TEXTURE, "binding": 0, "count": count}]


class Layout:
    def __init__(self, shader_name, spec, descriptor_sets):
        self.shader = shader_name
        self.raster = (spec == RASTER)
        self.specs = RASTER_SETS if self.raster else [(s, {}) if isinstance(s, str) else s for s in spec]
        self.ranges = []  # per set: list of ranges with descriptorIndex
        ubo_slot = 0
        ssbo_slot = 0
        self.by_key = {}  # (set, binding) -> range dict
        for set_index, (set_name, kwargs) in enumerate(self.specs):
            if set_name == "FramebufferRendererDescriptorTextureSet":
                ranges = make_texture_set_ranges(kwargs)
            elif set_name not in descriptor_sets:
                raise RuntimeError(f"{shader_name}: unknown descriptor set {set_name}")
            else:
                ranges = [dict(r) for r in descriptor_sets[set_name]]
            index = 0
            image_first = None
            sampler_first = None
            for r in ranges:
                r["set"] = set_index
                r["descriptorIndex"] = index
                r["slot"] = None
                if r["type"] in UBO_TYPES:
                    r["slot"] = ubo_slot
                    ubo_slot += r["count"]
                elif r["type"] in SSBO_TYPES:
                    r["slot"] = ssbo_slot
                    ssbo_slot += r["count"]
                elif r["type"] in IMAGE_TYPES:
                    if image_first is None:
                        image_first = index
                    r["imageFirst"] = image_first
                elif r["type"] == SAMPLER:
                    if sampler_first is None:
                        sampler_first = index
                    r["samplerFirst"] = sampler_first
                self.by_key[(set_index, r["binding"])] = r
                index += r["count"]
            self.ranges.append(ranges)

    def range_for(self, set_index, binding):
        return self.by_key.get((set_index, binding))

    def ubo_slot(self, set_index, binding):
        r = self.range_for(set_index, binding)
        if not r or r["type"] not in UBO_TYPES:
            raise KeyError(f"{self.shader}: no UBO at set {set_index} binding {binding}")
        return r["slot"]

    def ssbo_slot(self, set_index, binding):
        r = self.range_for(set_index, binding)
        if not r or r["type"] not in SSBO_TYPES:
            raise KeyError(f"{self.shader}: no SSBO at set {set_index} binding {binding}")
        return r["slot"]

    def image_id(self, set_index, binding):
        r = self.range_for(set_index, binding)
        if not r or r["type"] not in IMAGE_TYPES:
            raise KeyError(f"{self.shader}: no image at set {set_index} binding {binding}")
        if self.raster:
            # Merged raster image table: textures 0..7, TMEM 8..11, background color 12, depth 13.
            if set_index == 1:
                return binding
            if set_index == 2:
                return 8 + binding
            if set_index == 3:
                if binding == 1:
                    return 12  # gBackgroundColor
                if binding == 2:
                    return 13  # gBackgroundDepth
            raise KeyError(f"{self.shader}: unexpected raster image at set {set_index} binding {binding}")
        return r["descriptorIndex"] - r.get("imageFirst", r["descriptorIndex"])

    def sampler_id(self, set_index, binding):
        r = self.range_for(set_index, binding)
        if not r or r["type"] != SAMPLER:
            raise KeyError(f"{self.shader}: no sampler at set {set_index} binding {binding}")
        return r["descriptorIndex"] - r.get("samplerFirst", r["descriptorIndex"])


def parse_calls(rt64):
    text = (rt64 / "CMakeLists.txt").read_text()
    calls = []
    in_shaders = False
    for raw in text.splitlines():
        line = raw.split("#")[0].strip()
        if line.startswith("preprocess_shader("):
            in_shaders = True
        if not in_shaders:
            continue
        m = re.match(r"^(build_\w+)\s*\((.*)\)\s*$", line)
        if not m:
            continue
        func, rest = m.group(1), m.group(2)
        if not func.startswith("build_"):
            continue
        try:
            args = shlex.split(rest)
        except ValueError:
            continue
        if not args or args[0] != "rt64":
            continue
        args = args[1:]
        if len(args) < 1 or not args[0].startswith("src/shaders/"):
            continue
        source = args[0]
        extra = args[1:]
        kind = None
        outname = source
        if func == "build_shader_spirv":
            if not extra:
                continue
            optvar = extra[0]
            extra = extra[1:]
            kind = {"${DXC_PS_OPTS}": "EXPLICIT_PS", "${DXC_VS_OPTS}": "EXPLICIT_VS",
                    "${DXC_CS_OPTS}": "EXPLICIT_CS"}.get(optvar)
            if extra and extra[0].startswith("src/shaders/"):
                outname = extra[0]
                extra = extra[1:]
        else:
            kind = {
                "build_pixel_shader": "PS",
                "build_pixel_shader_spec_constants": "PS",
                "build_vertex_shader": "VS",
                "build_vertex_shader_spec_constants": "VS",
                "build_compute_shader": "CS",
            }.get(func)
            if extra and extra[0].startswith("src/shaders/") and extra[0].endswith(".hlsl"):
                outname = extra[0]
                extra = extra[1:]
            elif extra and not extra[0].startswith("-"):
                outname = extra[0]
                extra = extra[1:]
        if kind is None:
            continue
        name = pathlib.Path(outname).name
        stem = name[:-5] if name.endswith(".hlsl") else name
        calls.append({"stem": stem, "kind": kind, "source": source, "extra": extra, "func": func})
    return calls


def run(cmd, env=None, timeout=300):
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, env=env, timeout=timeout)
        return p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired:
        return 124, "", "TIMEOUT"


def reflection_type_name(refl, entry):
    tid = str(entry.get("type"))
    t = refl.get("types", {}).get(tid)
    if not t:
        return None
    name = t.get("name")
    return name.replace(".", "_") if name else name


def set_binding_in_line(line, binding):
    """Replace/add a binding qualifier on a layout(...) declaration line."""
    m = re.match(r"^layout\(([^)]*)\)\s*(.*)$", line)
    if m:
        parts = [p.strip() for p in m.group(1).split(",") if p.strip()]
        parts = [p for p in parts if not p.startswith("binding")]
        parts.insert(0, f"binding = {binding}")
        return f"layout({', '.join(parts)}) {m.group(2)}"
    # No layout qualifier (push constant block): add one.
    return f"layout(binding = {binding}, std140) {line}"


def rewrite_shader(shader_name, glsl, refl, layout, kind=None):
    lines = glsl.replace("\r\n", "\n").splitlines()
    ubo_mask = 0
    ssbo_mask = 0
    tex_used = False
    types = refl.get("types", {})
    separate_images = refl.get("separate_images", [])
    separate_samplers = refl.get("separate_samplers", [])
    images = refl.get("images", [])
    ubos = refl.get("ubos", [])
    ssbos = refl.get("ssbos", [])
    push_constants = refl.get("push_constants", [])

    # Fix vertex/instance builtins for uam.
    text = "\n".join(lines) + "\n"
    text = text.replace("gl_VertexIndex", "gl_VertexID").replace("gl_InstanceIndex", "gl_InstanceID")
    lines = text.splitlines()

    # Vertex shader input locations: plume_deko3d needs them to bind vertex attributes.
    vertex_inputs = []
    for ln in lines:
        m = re.match(r"^layout\(location\s*=\s*(\d+)[^)]*\)\s*(?:(?:flat|noperspective|smooth|centroid|sample|patch)\s+)*in\s+", ln.strip())
        if m:
            vertex_inputs.append(int(m.group(1)))
    vertex_inputs = sorted(set(vertex_inputs))

    # Drop extension requests uam does not have.
    lines = [ln for ln in lines
             if not ln.strip().startswith("#extension GL_NV_gpu_shader5")
             and not ln.strip().startswith("#extension GL_EXT_nonuniform_qualifier")]

    # Collect every uniform/buffer block declaration. Several buffers can share one reflection
    # type name (e.g. three mat4 arrays in RSPWorldCS), so each reflection entry must claim its
    # own declaration by instance name (SPIRV-Cross appends _1, _2 when the block name repeats).
    blocks = []
    open_i = None
    for i, ln in enumerate(lines):
        s = ln.strip()
        if open_i is None:
            if (re.match(r"^(?:layout\([^)]*\)\s+)?(?:(?:readonly|writeonly|coherent|volatile|restrict)\s+)*(?:uniform|buffer)\b", s)
                    and not s.endswith(";") and "{" not in s):
                open_i = i
        else:
            m = re.match(r"^\}\s*(\w+)\s*;$", s)
            if m:
                hm = re.search(r"\b(?:uniform|buffer)\s+(\w+)", lines[open_i].strip())
                blocks.append({"open": open_i, "block": hm.group(1) if hm else "", "inst": m.group(1), "used": False})
                open_i = None

    def claim_block(e, tname):
        ename = e.get("name") or ""
        def free(b):
            return not b["used"]
        for b in blocks:
            if free(b) and (b["inst"] == ename or (ename and re.fullmatch(re.escape(ename) + r"_\d+", b["inst"]))):
                b["used"] = True
                return b["open"]
        ename_san = ename.replace(".", "_")
        for b in blocks:
            if free(b) and tname and (b["block"] == tname or b["inst"] == tname or b["block"] == ename_san or b["inst"] == ename_san):
                b["used"] = True
                return b["open"]
        raise RuntimeError(f"{shader_name}: declaration for {tname} (variable {ename}) not found")

    def rewrite_by_type(entries, expected_types, slot_fn, mask_kind):
        nonlocal ubo_mask, ssbo_mask
        for e in entries:
            set_i = e.get("set")
            binding = e.get("binding")
            if set_i is None or binding is None:
                continue
            tname = reflection_type_name(refl, e)
            if not tname:
                raise RuntimeError(f"{shader_name}: cannot resolve type for {e.get('name')}")
            i = claim_block(e, tname)
            slot = slot_fn(set_i, binding)
            lines[i] = set_binding_in_line(lines[i].strip(), slot)
            if mask_kind == "ubo":
                ubo_mask |= 1 << slot
            else:
                ssbo_mask |= 1 << slot

    rewrite_by_type(ubos, UBO_TYPES, layout.ubo_slot, "ubo")
    # Push constants live at UBO slot 5.
    for p in push_constants:
        tname = reflection_type_name(refl, p)
        if not tname:
            raise RuntimeError(f"{shader_name}: cannot resolve push constant type")
        i = claim_block(p, tname)
        lines[i] = set_binding_in_line(lines[i].strip(), 5)
        ubo_mask |= 1 << 5

    rewrite_by_type(ssbos, SSBO_TYPES, layout.ssbo_slot, "ssbo")

    # Sampled resources that are really texel buffers (formatted buffers).
    # plume_deko3d binds FORMATTED_BUFFER ranges as SSBOs, so turn them into SSBO arrays.
    formatted_buffer_names = set()
    formatted_reads = []  # (name, elem_type, is_vec4)
    for e in separate_images:
        t = e.get("type", "")
        if "Buffer" in t:
            set_i, binding, name = e.get("set"), e.get("binding"), e.get("name")
            slot = layout.ssbo_slot(set_i, binding)
            if name not in FORMATTED_BUFFER_TYPES:
                raise RuntimeError(f"{shader_name}: unknown formatted buffer element type for {name}")
            elem, is_vec4 = FORMATTED_BUFFER_TYPES[name]
            pattern = re.compile(r"^layout\([^)]*\)\s+uniform\s+(?:u|i)?samplerBuffer\s+" + re.escape(name) + r"\s*;$")
            found = False
            for i, ln in enumerate(lines):
                if pattern.match(ln.strip()):
                    lines[i] = (f"layout(binding = {slot}, std430) readonly buffer fmt_{name}\n{{\n"
                                 f"    {elem} _data[];\n}} {name};")
                    if name in DYNAMIC_FORMATTED_BUFFERS:
                        lines[i] += (f"\n\nuint rs64_fb_load_{name}(uint index, uint siz) {{\n"
                                     f"    const uint width = (siz == 3u) ? 4u : ((siz == 2u) ? 2u : 1u);\n"
                                     f"    const uint offset = index * width;\n"
                                     f"    const uint word = {name}._data[offset >> 2u];\n"
                                     f"    if (width >= 4u) {{ return word; }}\n"
                                     f"    return (word >> ((offset & 3u) * 8u)) & ((1u << (width * 8u)) - 1u);\n"
                                     f"}}")
                    found = True
                    break
            if not found:
                raise RuntimeError(f"{shader_name}: samplerBuffer declaration {name} not found")
            ssbo_mask |= 1 << slot
            formatted_buffer_names.add(name)
            formatted_reads.append((name, elem, is_vec4))
    formatted_writes = []

    # Storage images.
    for e in images:
        t = e.get("type", "")
        set_i, binding, name = e.get("set"), e.get("binding"), e.get("name")
        decl_re = re.compile(r"^layout\([^)]*\)\s+uniform\s+(?:(?:readonly|writeonly|coherent|volatile|restrict)\s+)*(?:u|i)?image\w+\s+" + re.escape(name) + r"\s*;$")
        if "Buffer" in t:
            # Read-write formatted buffer: bound as an SSBO slot (RWBuffer<T> is 32-bit words).
            slot = layout.ssbo_slot(set_i, binding)
            found = False
            for i, ln in enumerate(lines):
                if decl_re.match(ln.strip()):
                    lines[i] = (f"layout(binding = {slot}, std430) buffer fmt_{name}\n{{\n"
                                 f"    uint _data[];\n}} {name};")
                    if name in DYNAMIC_FORMATTED_BUFFERS:
                        lines[i] += (f"\n\nvoid rs64_fb_store_{name}(uint index, uint siz, uint value) {{\n"
                                     f"    const uint width = (siz == 3u) ? 4u : ((siz == 2u) ? 2u : 1u);\n"
                                     f"    const uint offset = index * width;\n"
                                     f"    const uint wordIndex = offset >> 2u;\n"
                                     f"    if (width >= 4u) {{ {name}._data[wordIndex] = value; return; }}\n"
                                     f"    const uint shift = (offset & 3u) * 8u;\n"
                                     f"    const uint mask = ((1u << (width * 8u)) - 1u) << shift;\n"
                                     f"    atomicAnd({name}._data[wordIndex], ~mask);\n"
                                     f"    atomicOr({name}._data[wordIndex], (value << shift) & mask);\n"
                                     f"}}")
                    found = True
                    break
            if not found:
                raise RuntimeError(f"{shader_name}: storage imageBuffer declaration {name} not found")
            ssbo_mask |= 1 << slot
            formatted_writes.append(name)
        else:
            image_id = layout.image_id(set_i, binding)
            found = False
            for i, ln in enumerate(lines):
                if decl_re.match(ln.strip()):
                    lines[i] = set_binding_in_line(ln.strip(), image_id)
                    found = True
                    break
            if not found:
                raise RuntimeError(f"{shader_name}: storage image declaration {name} not found")
            tex_used = True

    # Combined sampler declarations become bindless handle macros.
    sampled_images = [(e["name"], e.get("set"), e.get("binding")) for e in separate_images
                      if "Buffer" not in e.get("type", "")]
    samplers = [(e["name"], e.get("set"), e.get("binding")) for e in separate_samplers]
    sampled_images.sort(key=lambda x: -len(x[0]))
    samplers.sort(key=lambda x: -len(x[0]))

    combined_re = re.compile(r"^layout\([^)]*\)\s+uniform\s+((?:u|i)?sampler\w+)\s+(SPIRV_Cross_Combined\w+)(\[\d+\])?\s*;$")
    resolved_combined = 0
    for i, ln in enumerate(lines):
        m = combined_re.match(ln.strip())
        if not m:
            continue
        base_type, var, arr = m.group(1), m.group(2), m.group(3)
        if arr:
            raise RuntimeError(f"{shader_name}: sampler arrays not supported ({var})")
        suffix = var[len("SPIRV_Cross_Combined"):]
        img_entry = None
        for name, s, b in sampled_images:
            if suffix.startswith(name):
                img_entry = (name, s, b)
                rest = suffix[len(name):]
                if rest == "SPIRV_Cross_DummySampler":
                    break
                if any(rest == sn for sn, _, _ in samplers):
                    break
        if img_entry is None:
            raise RuntimeError(f"{shader_name}: cannot match combined sampler {var}")
        name, s_img, b_img = img_entry
        rest = suffix[len(name):]
        image_id = layout.image_id(s_img, b_img)
        if rest == "SPIRV_Cross_DummySampler":
            sampler_id = 0
        else:
            found_s = None
            for sn, s_s, b_s in samplers:
                if rest == sn:
                    found_s = (sn, s_s, b_s)
                    break
            if found_s is None:
                raise RuntimeError(f"{shader_name}: cannot match sampler part of {var}")
            sampler_id = layout.sampler_id(found_s[1], found_s[2])
        low = (image_id & 0xFFFFF) | ((sampler_id & 0xFFF) << 20)
        lines[i] = f"#define {var} {base_type}(uvec2(0x{low:08X}u, 0u))"
        tex_used = True
        resolved_combined += 1

    if combined_re and resolved_combined == 0 and any(combined_re.match(l.strip()) for l in lines):
        raise RuntimeError(f"{shader_name}: unresolved combined samplers remain")

    # Any remaining opaque sampler/image declarations that are not handled?
    leftover = []
    for ln in lines:
        s = ln.strip()
        if re.match(r"^layout\([^)]*\)\s+uniform\s+(?:u|i)?sampler(?!Buffer)", s) or \
           re.match(r"^layout\([^)]*\)\s+uniform\s+texture", s):
            leftover.append(s)
    if leftover:
        raise RuntimeError(f"{shader_name}: unhandled opaque declarations: {leftover[:3]}")

    # Rewrite texelFetch/imageStore of formatted buffers into SSBO array accesses.
    body = "\n".join(lines)
    for name, elem, is_vec4 in formatted_reads:
        def make_fetch(n=name, e=elem, v4=is_vec4):
            def fetch(args):
                if len(args) != 2:
                    raise RuntimeError(f"{shader_name}: texelFetch {n} expects 2 args")
                idx = args[1]
                if n in DYNAMIC_FORMATTED_BUFFERS:
                    return f"uvec4(rs64_fb_load_{n}(uint({idx}), gConstants.siz), 0u, 0u, 0u)"
                if v4:
                    return f"{n}._data[{idx}]"
                if e == "float":
                    return f"vec4({n}._data[{idx}], 0.0, 0.0, 0.0)"
                if e == "int":
                    return f"ivec4({n}._data[{idx}], 0, 0, 0)"
                return f"uvec4({n}._data[{idx}], 0u, 0u, 0u)"
            return fetch
        body = rewrite_buffer_calls(body, "texelFetch", name, make_fetch())
    for name in formatted_writes:
        def make_store(n=name):
            def store(args):
                if len(args) != 3:
                    raise RuntimeError(f"{shader_name}: imageStore {n} expects 3 args")
                if n in DYNAMIC_FORMATTED_BUFFERS:
                    return f"rs64_fb_store_{n}(uint({args[1]}), gConstants.siz, ({args[2]}).x)"
                return f"{n}._data[{args[1]}] = ({args[2]}).x"
            return store
        body = rewrite_buffer_calls(body, "imageStore", name, make_store())
    lines = body.splitlines()

    # Assemble the final text.
    if not lines or not lines[0].startswith("#version"):
        raise RuntimeError(f"{shader_name}: GLSL does not start with #version")
    usage = f"// banjo-dk ubo={ubo_mask:x} ssbo={ssbo_mask:x} tex={1 if tex_used else 0}"
    if kind in ("VS", "EXPLICIT_VS") and vertex_inputs:
        usage += " vin=" + ",".join(str(x) for x in vertex_inputs)
    out = [lines[0], usage, "#extension GL_ARB_bindless_texture : enable"]
    out.extend(lines[1:])
    return "\n".join(out) + "\n", {"ubo_mask": ubo_mask, "ssbo_mask": ssbo_mask, "tex": tex_used,
                                   "combined": resolved_combined,
                                   "formatted_buffers": sorted(formatted_buffer_names)}


def c_array(name, data):
    lines = [f"static const unsigned char {name}[{len(data)}] = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def write_header(path, shader_name, source, db_stage, glsl_text, dksh=b""):
    data = glsl_text.encode("utf-8")
    blob = struct.pack("<IIII", MAGIC, db_stage, len(data), len(dksh)) + data + dksh
    text = "\n".join([
        f"// Generated by tools/deko3d/gen_deko3d_shaders.py from {source}. Do not edit.",
        "#pragma once",
        "",
        f"static const unsigned char {shader_name}BlobDEKO3D[{len(blob)}] = {{",
        *["    " + ", ".join(f"0x{b:02X}" for b in blob[i:i + 16]) + ","
          for i in range(0, len(blob), 16)],
        "};",
        "",
    ])
    path.write_text(text)
    return len(blob)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rt64", default="repo/lib/rt64")
    ap.add_argument("--dxc", default="shader-spike/tools/dxc/bin/dxc")
    ap.add_argument("--dxc-lib", default="shader-spike/tools/dxc/lib")
    ap.add_argument("--spirv-cross", default="shader-spike/tools/spirv-cross/build/spirv-cross")
    ap.add_argument("--uam", default="shader-spike/tools/uam-install/bin/uam")
    ap.add_argument("--out", default="repo/lib/rt64/src/shaders/deko3d")
    ap.add_argument("--debug-dir", default="shader-spike/build/deko3d")
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--skip-uam", action="store_true")
    args = ap.parse_args()

    rt64 = pathlib.Path(args.rt64)
    out_dir = pathlib.Path(args.out)
    debug_dir = pathlib.Path(args.debug_dir)
    for d in (out_dir, debug_dir / "glsl", debug_dir / "spirv", debug_dir / "dksh"):
        d.mkdir(parents=True, exist_ok=True)

    descriptor_sets = parse_descriptor_sets(rt64)
    calls = {c["stem"]: c for c in parse_calls(rt64)}
    # Dynamic-parameter pixel shader with texture slots: the deko3d ubershader.
    calls.setdefault("RasterPSDynamicSlots", {"stem": "RasterPSDynamicSlots", "kind": "PS", "source": "src/shaders/RasterPS.hlsl",
                                             "extra": ["-D", "DYNAMIC_RENDER_PARAMS", "-D", "RT64_TEXTURE_SLOTS", "-D", "RT64_TMEM_SLOTS=4"],
                                             "func": "build_pixel_shader"})
    names = list(SWITCH_SHADERS.keys())
    if args.only:
        names = [n for n in names if any(o in n for o in args.only)]

    env = dict(os.environ, LD_LIBRARY_PATH=str(pathlib.Path(args.dxc_lib).resolve()))
    results = []
    ok_count = 0

    for name in names:
        res = {"name": name, "ok": False}
        results.append(res)
        try:
            if name not in calls:
                raise RuntimeError("shader not found in RT64 CMakeLists.txt")
            call = calls[name]
            kind = call["kind"]
            if kind not in OPT_SETS:
                raise RuntimeError(f"unsupported shader kind {kind}")
            layout = Layout(name, SWITCH_SHADERS[name], descriptor_sets)

            spv = debug_dir / "spirv" / (name + ".spv")
            extra = list(call["extra"])
            if name.startswith("RasterPS") and "NO_DUAL_SRC_BLEND" not in extra:
                extra += ["-D", "NO_DUAL_SRC_BLEND"]
            dxc_cmd = [args.dxc, "-spirv", "-fspv-target-env=vulkan1.0", "-fvk-use-dx-layout"]
            dxc_cmd += OPT_SETS[kind] + ["-I", str((rt64 / "src").resolve())] + extra
            dxc_cmd += [str(rt64 / call["source"]), "-Fo", str(spv)]
            rc, out, err = run(dxc_cmd, env=env)
            if rc != 0 or not spv.exists():
                raise RuntimeError(f"dxc failed: {(err or out).strip()[:500]}")

            sc_cmd = [args.spirv_cross, str(spv), "--version", "460", "--no-es",
                      "--combined-samplers-inherit-bindings", "--glsl-emit-push-constant-as-ubo"]
            rc, glsl, err = run(sc_cmd)
            if rc != 0:
                raise RuntimeError(f"spirv-cross failed: {(err or glsl).strip()[:500]}")
            rc, refl_text, err = run(sc_cmd + ["--reflect"])
            if rc != 0:
                raise RuntimeError(f"spirv-cross --reflect failed: {err.strip()[:500]}")
            refl = json.loads(refl_text)

            rewritten, info = rewrite_shader(name, glsl, refl, layout, kind)
            res.update(info)
            (debug_dir / "glsl" / (name + ".glsl")).write_text(rewritten)

            dksh_bytes = b""
            if not args.skip_uam:
                dksh = debug_dir / "dksh" / (name + ".dksh")
                rc, uout, uerr = run([args.uam, "-s", UAM_STAGE[kind], "-o", str(dksh),
                                      str(debug_dir / "glsl" / (name + ".glsl"))])
                combined = ((uout or "") + "\n" + (uerr or "")).strip()
                if rc != 0 or not dksh.exists():
                    raise RuntimeError(f"uam failed: {combined[:800]}")
                res["uam_warnings"] = combined[:400]
                dksh_bytes = dksh.read_bytes()

            db_stage = DK_STAGE[kind]
            blob_size = write_header(out_dir / f"{name}BlobDEKO3D.h", name, call["source"],
                                     db_stage, rewritten, dksh_bytes)
            res.update(ok=True, glsl_size=len(rewritten.encode("utf-8")), blob_size=blob_size)
            ok_count += 1
            print(f"OK   {name:38s} glsl={res['glsl_size']:6d} blob={blob_size:6d} {info}")
        except Exception as e:
            res["error"] = str(e)
            print(f"FAIL {name:38s} {e}")

    # Umbrella headers (only if every shader generated, so the includes stay complete).
    generated = [r["name"] for r in results if r["ok"]]
    raster_prefixes = ("RasterVS", "RasterPS", "PostBlendDitherNoise")
    if generated and not args.only:
        lib_names = [n for n in generated if not n.startswith(raster_prefixes)]
        raster_names = [n for n in generated if n.startswith(raster_prefixes)]
        if lib_names:
            (out_dir / "deko3d_shader_library.h").write_text(
                "// Generated by tools/deko3d/gen_deko3d_shaders.py. Do not edit.\n#pragma once\n\n" +
                "".join(f'#include "{n}BlobDEKO3D.h"\n' for n in sorted(lib_names)))
        if raster_names:
            (out_dir / "deko3d_raster.h").write_text(
                "// Generated by tools/deko3d/gen_deko3d_shaders.py. Do not edit.\n#pragma once\n\n" +
                "".join(f'#include "{n}BlobDEKO3D.h"\n' for n in sorted(raster_names)))

    report = debug_dir / "report.json"
    report.write_text(json.dumps(results, indent=1))
    print(f"\n{ok_count}/{len(results)} generated; report: {report}")
    return 0 if ok_count == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
