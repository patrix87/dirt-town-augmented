"""Checks the mod's outline shader (src/stereo/outline.hlsl) against the game's, pixel for pixel, and makes its
compiled code (src/stereo/outline_shaders.cpp). Run it where the game is installed, when outline.hlsl or the game's
shader changes: the game's file is not ours to ship, so CI cannot.

  py -3.12 tools/outline_check.py           # the check
  py -3.12 tools/outline_check.py --write   # compiles outline.hlsl into outline_shaders.cpp first
  py -3.12 tools/outline_check.py --time 2016x2240   # also a rough cost of the pass with each choice

It compiles outline.hlsl with the Windows SDK's dxc and draws with Direct3D 12 through the SDL the build downloaded,
into float pictures, with the game's own vertex shader:

- **The same as the game's:** outline.hlsl with the game's ring and without the player's choices (RING_DIAGONAL=0.7071
  and GAME_CHOICES) beside the game's shaders/outline_fs.dxil, over made-up pictures of normals and depth with every
  kind of marked thing, sticks one and two pixels wide, steps in depth, things without normals and things that reach
  far, and one of noise, each with several sets of the game's constants and both ways of reading textures. Every pixel
  must be the same but for rounding; the largest difference is printed.
- **It would catch a fault:** copies of outline.hlsl with one number changed each, one for every part of the shader,
  must all fail that comparison.
- **One width:** what the mod ships, given one width for every type and the ink around grade sticks, or the game's
  own constants, draws what that shader does with the mod's ring (GAME_CHOICES alone).
- **The chain's spot:** the pixels whose place in the world is within it have its colour, on things of every kind, and
  every other pixel is as without it; the pixel's place is worked out here from the same matrix.
- **The choices:** for the black ink, the white edge and the coloured highlights each: it is on the pixels beside a
  stick and not on the stick, with a width of 0 nowhere, and then every pixel of the other types is as it was; with a
  width each, each type is where that width puts it; without the ink around grade sticks nothing is drawn beside them
  nor on them, every pixel that changes is next to one, and sticks of the other kinds are as they were; on things
  tagged as machines or as the ground and nature (a machine's normals 64 times as short, the others' depth negated),
  with no ink of their type
  no ink but the lines around marked things, their marks as before, and nothing changed beyond the reach of the ink;
  with a width of their own, the ink on them as on untagged things at that width, and with the same width as the rest
  no pixel changed, with either sampler (they are always tagged); each type at a quarter and at half
  of its strength (a width below a pixel), every pixel of it that share of the way from the picture to the line in
  full, every other pixel as before. Copies of outline.hlsl with one change each in those parts must fail these
  checks.
- **What the mod ships:** the bytes in outline_shaders.cpp are what dxc makes of outline.hlsl today.

It never starts the game.
"""

import argparse
import array
import ctypes
import math
import pathlib
import random
import re
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass

ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_GAME = pathlib.Path(r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town")
KITS = pathlib.Path(r"C:\Program Files (x86)\Windows Kits\10\bin")
HLSL = ROOT / "src" / "stereo" / "outline.hlsl"
SHADERS_CPP = ROOT / "src" / "stereo" / "outline_shaders.cpp"
ENTRY = b"outline_fs"
SHIPPED = "Outline"  # the array in outline_shaders.cpp, kOutline, and the name of that shader here
GAME_DIAGONAL = "0.7071"  # the game's kRingTaps, 0x3F350481

WIDTH = 96  # pixels, of the made-up pictures
HEIGHT = 72
SKY = 100000.0
VIEW_FLOATS = 532  # the game's view block, 2128 bytes
# A pixel is the same when it differs by no more than this, and this share of its value: rounding only. The game's
# compiler and ours order a few sums differently; a wrong number in any part of the shader changes a pixel by far more.
TOLERANCE = 2e-6

# Rows of 4 floats in the view block that outline_fs reads (dxc -dumpbin of the game's shader).
ROW_INVERSE = 4
ROW_VIEW = 12
ROW_GROUND = 20
ROW_OUTLINE = 25
ROW_INK = 26
ROW_PICTURE = 49
ROW_MARKS = 57
ROW_FAINT = 91
ROW_TOOL = 117
ROW_GATE = 118
ROW_DOT = 131
ROW_DOT_COLOUR = 132

# One number changed in a copy of outline.hlsl, for every part of the shader: each must fail the comparison.
FAULTS = (
    ("a marked thing's least length", "static const float kMarked = 1.25;", "static const float kMarked = 1.3;"),
    ("the ring's reach", "width * 2.0 / post01.xy", "width * 3.0 / post01.xy"),
    ("the ring's depth test", "static const float kNotBehind = 0.97;", "static const float kNotBehind = 0.9;"),
    ("kind 1 seen from kind 1", "found = placeKind < 2.5;", "found = placeKind < 3.5;"),
    (
        "white",
        "highlighted(lit, float3(1.0, 1.0, 1.0), choices.whiteStrength);",
        "highlighted(lit, float3(1.0, 1.0, 0.9), choices.whiteStrength);",
    ),
    ("the tool's colour", "if (strongest > 0.75) {", "if (strongest > 1.25) {"),
    ("the ink of kind 4", "return forInk ? 0.25 : 0.0;", "return forInk ? 0.5 : 0.0;"),
    ("the ink's depth on the ring", "nearest = min(nearest, place.w);", "nearest = max(nearest, place.w);"),
    ("the ink's fading", "exp(-lengthOf(to) * ground.x)", "exp(-lengthOf(to) * ground.x * 0.9)"),
    ("the ink's mix", "(ink.rgb + lit) * 0.35", "(ink.rgb + lit) * 0.36"),
    (
        "no ink on kind 4",
        "if (inkWidth < 0.5 || kind > 3.5) {",
        "if (inkWidth < 0.5 || kind > 4.5) {",
    ),
    ("no ink on short normals", "normalLength < 0.7)", "normalLength < 0.6)"),
    (
        "things that reach far",
        "normalLength > 1.02 && normalLength < kMarked;",
        "normalLength > 1.1 && normalLength < kMarked;",
    ),
    ("how far they reach", "(normalLength - 1.04) * 6.2499967", "(normalLength - 1.04) * 5.0"),
    ("things without a normal", "lengthOf(place.xyz) < 0.3 &&", "lengthOf(place.xyz) < 0.1 &&"),
    (
        "the depth's bend",
        "across = places[0].w - nd.w * 2.0 + places[1].w;",
        "across = places[0].w - nd.w * 2.0 + places[0].w;",
    ),
    ("the bend of far reaching things", "bend = bend / reachOf(normalLength);", "bend = bend * 0.5;"),
    ("where faint things start", "least = grainD.z;", "least = grainD.z * 4.0;"),
    ("where depth edges start", "float least = 0.004;", "float least = 0.008;"),
    ("the depth edge's strength", "(bend - least) * 60.0 * outline.z", "(bend - least) * 50.0 * outline.z"),
    ("the normals of far reaching things", "kBeside[i] * pixel + uv", "kBeside[i] * pixel * 2.0 + uv"),
    ("a marked thing's normal", "if (marked || reaches) {", "if (reaches) {"),
    ("the normal edge's start", "(turn - 0.25) * 3.0 * outline.w", "(turn - 0.2) * 3.0 * outline.w"),
    (
        "the fading beside far reaching things",
        "fade = max(fade, saturate(reachOf(placeLength)));",
        "fade = max(fade, 1.0);",
    ),
    (
        "the edge's strength",
        "saturate(outline.y * max(depthEdge, normalEdge))",
        "saturate(outline.y * 0.8 * max(depthEdge, normalEdge))",
    ),
)


# One change in a copy of outline.hlsl, for each part of the player's choices: each must fail the checks of the choices.
CHOICE_FAULTS = (
    (
        "the white edge's own ring",
        "                width = choices.white;",
        "                width = choices.sticks;",
    ),
    (
        "the coloured highlights' own ring",
        "                width = choices.colour;",
        "                width = choices.sticks;",
    ),
    (
        "the white edge without the ink",
        "const bool whiteWithInk = white && choices.white == choices.sticks;",
        "const bool whiteWithInk = white;",
    ),
    (
        "the ink around grade sticks at its own width",
        "            float width = choices.sticks;",
        "            float width = choices.ink;",
    ),
    (
        "no ink edges against grade sticks",
        "(choices.sticks < 0.5 && lengthOf(place.xyz) > 2.75);",
        "false;",
    ),
    (
        "a machine's normal made whole",
        "place.xyz = place.xyz * kMachineScale;",
        "place.xyz = place.xyz * 32.0;",
    ),
    (
        "a natural thing's depth made whole",
        "        place.w = -place.w;",
        "        place.w = place.w;",
    ),
    (
        "no ink against a thing whose type has none",
        "return hasNoNormal(place) || inkWidthOf(type, choices) < 0.5 ||",
        "return hasNoNormal(place) ||",
    ),
    (
        "tagged marks found on the ring",
        "const float4 place = ndAt(kRing[i] * ring + uv, tagged, type);",
        "const float4 place = ndAt(kRing[i] * ring + uv, false, type);",
    ),
    (
        "the bit of tagged things",
        "static const uint kTaggedBit = 20;",
        "static const uint kTaggedBit = 21;",
    ),
    (
        "machines and nature apart",
        "        return choices.machines;",
        "        return choices.nature;",
    ),
    (
        "a tagged thing's own width",
        "const float2 pixel = inkWidth / post01.xy;",
        "const float2 pixel = choices.ink / post01.xy;",
    ),
    (
        "the bits of the grade sticks' width",
        "choices.sticks = (float)((bits >> 8) & 15);",
        "choices.sticks = (float)((bits >> 12) & 15);",
    ),
    (
        "the strength of the ink on edges",
        "float amount = inkLeft(ndc, nd.w) * edge * inkStrengthOf(type, choices);",
        "float amount = inkLeft(ndc, nd.w) * edge;",
    ),
    (
        "the strength of the ink around grade sticks",
        "return inked(lit, inkLeft(ndc, nearest) * choices.sticksStrength);",
        "return inked(lit, inkLeft(ndc, nearest));",
    ),
    (
        "the white edge's strength",
        "choices.whiteStrength = strengthAt(strengths, 4);",
        "choices.whiteStrength = strengthAt(strengths, 8);",
    ),
    (
        "the coloured highlights' strength",
        "            return highlighted(lit, gateRing.rgb, choices.colourStrength);",
        "            return float4(gateRing.rgb, 1.0);",
    ),
)


def fail(message: str) -> None:
    sys.exit(f"outline_check: {message}")


# --- the compiler ---------------------------------------------------------------------------------------------------


def find_dxc() -> pathlib.Path:
    found = sorted(KITS.glob("10.*/x64/dxc.exe"))
    if not found:
        fail(f"no dxc.exe of a Windows SDK under {KITS}; give one with --dxc")
    return found[-1]


def compile_shader(dxc: pathlib.Path, source: pathlib.Path, out: pathlib.Path, defines: dict[str, str]) -> bytes:
    """As outline_shaders.cpp says its code is made, with these macros."""
    command = [str(dxc), "-T", "ps_6_0", "-E", ENTRY.decode(), "-Qstrip_debug", "-Qstrip_reflect"]
    for name, value in defines.items():
        command += ["-D", f"{name}={value}"]
    command += ["-Fo", str(out), str(source)]
    done = subprocess.run(command, capture_output=True, text=True, check=False)
    if done.returncode != 0:
        fail(f"dxc refused {source.name} with {defines}:\n{done.stdout}{done.stderr}")
    return out.read_bytes()


def dxc_version(dxc: pathlib.Path) -> str:
    done = subprocess.run([str(dxc), "--version"], capture_output=True, text=True, check=False)
    return (done.stdout + done.stderr).strip().splitlines()[0] if done.stdout or done.stderr else "unknown"


# --- outline_shaders.cpp --------------------------------------------------------------------------------------------


def array_text(name: str, code: bytes) -> str:
    rows = [", ".join(f"0x{byte:02X}" for byte in code[at : at + 16]) for at in range(0, len(code), 16)]
    body = ",\n".join("    " + row for row in rows)
    return f"constexpr std::array<std::uint8_t, {len(code)}> k{name}{{\n{body},\n}};\n"


def write_shader(code: bytes, version: str) -> None:
    """Puts the compiled shader, and the compiler it was made with, in outline_shaders.cpp."""
    text = SHADERS_CPP.read_text(encoding="utf-8")
    pattern = re.compile(rf"constexpr std::array<std::uint8_t, \d+> k{SHIPPED}\{{.*?\n\}};\n", re.DOTALL)
    if len(pattern.findall(text)) != 1:
        fail(f"{SHADERS_CPP.name} has no array k{SHIPPED} to fill")
    text = pattern.sub(lambda _match: array_text(SHIPPED, code), text)
    # The whole of what it was made with, over as many comment lines as the formatter wrapped it to.
    text, count = re.subn(
        r"\(made with: .*?\), which signs", f"(made with: {version}), which signs", text, flags=re.DOTALL
    )
    if count != 1:
        fail(f"{SHADERS_CPP.name} has no '(made with: ...)' to fill")
    SHADERS_CPP.write_text(text, encoding="utf-8", newline="\n")


def read_shader() -> bytes:
    text = SHADERS_CPP.read_text(encoding="utf-8")
    found = re.search(rf"constexpr std::array<std::uint8_t, \d+> k{SHIPPED}\{{(.*?)\n\}};", text, re.DOTALL)
    if found is None:
        sys.exit(f"outline_check: {SHADERS_CPP.name} has no array k{SHIPPED}")
    return bytes(int(byte, 16) for byte in re.findall(r"0x([0-9A-F]{2})", found.group(1)))


# --- Direct3D 12, through SDL ---------------------------------------------------------------------------------------

SDL_INIT_VIDEO = 0x20
SHADERFORMAT_DXIL = 1 << 3
STAGE_VERTEX = 0
STAGE_FRAGMENT = 1
FORMAT_FLOAT4 = 32  # SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT
USAGE_SAMPLER = 1
USAGE_COLOR_TARGET = 2
TRANSFER_UPLOAD = 0
TRANSFER_DOWNLOAD = 1
FILTER_NEAREST = 0
FILTER_LINEAR = 1
ADDRESS_CLAMP = 2
LOADOP_CLEAR = 1
STOREOP_STORE = 0
FLOAT4_BYTES = 16

u32 = ctypes.c_uint32
ptr = ctypes.c_void_p


class ShaderInfo(ctypes.Structure):
    _fields_ = (
        ("code_size", ctypes.c_size_t),
        ("code", ctypes.c_char_p),
        ("entrypoint", ctypes.c_char_p),
        ("format", u32),
        ("stage", u32),
        ("num_samplers", u32),
        ("num_storage_textures", u32),
        ("num_storage_buffers", u32),
        ("num_uniform_buffers", u32),
        ("props", u32),
    )


class TextureInfo(ctypes.Structure):
    _fields_ = (
        ("type", u32),
        ("format", u32),
        ("usage", u32),
        ("width", u32),
        ("height", u32),
        ("layer_count_or_depth", u32),
        ("num_levels", u32),
        ("sample_count", u32),
        ("props", u32),
    )


class SamplerInfo(ctypes.Structure):
    _fields_ = (
        ("min_filter", u32),
        ("mag_filter", u32),
        ("mipmap_mode", u32),
        ("address_mode_u", u32),
        ("address_mode_v", u32),
        ("address_mode_w", u32),
        ("mip_lod_bias", ctypes.c_float),
        ("max_anisotropy", ctypes.c_float),
        ("compare_op", u32),
        ("min_lod", ctypes.c_float),
        ("max_lod", ctypes.c_float),
        ("enable_anisotropy", ctypes.c_bool),
        ("enable_compare", ctypes.c_bool),
        ("padding1", ctypes.c_uint8),
        ("padding2", ctypes.c_uint8),
        ("props", u32),
    )


class VertexInput(ctypes.Structure):
    _fields_ = (("buffers", ptr), ("num_buffers", u32), ("attributes", ptr), ("num_attributes", u32))


class Rasterizer(ctypes.Structure):
    _fields_ = (
        ("fill_mode", u32),
        ("cull_mode", u32),
        ("front_face", u32),
        ("depth_bias_constant_factor", ctypes.c_float),
        ("depth_bias_clamp", ctypes.c_float),
        ("depth_bias_slope_factor", ctypes.c_float),
        ("enable_depth_bias", ctypes.c_bool),
        ("enable_depth_clip", ctypes.c_bool),
        ("padding", ctypes.c_uint8 * 2),
    )


class Multisample(ctypes.Structure):
    _fields_ = (
        ("sample_count", u32),
        ("sample_mask", u32),
        ("enable_mask", ctypes.c_bool),
        ("enable_alpha_to_coverage", ctypes.c_bool),
        ("padding", ctypes.c_uint8 * 2),
    )


class StencilOp(ctypes.Structure):
    _fields_ = (("fail_op", u32), ("pass_op", u32), ("depth_fail_op", u32), ("compare_op", u32))


class DepthStencil(ctypes.Structure):
    _fields_ = (
        ("compare_op", u32),
        ("back_stencil_state", StencilOp),
        ("front_stencil_state", StencilOp),
        ("compare_mask", ctypes.c_uint8),
        ("write_mask", ctypes.c_uint8),
        ("enable_depth_test", ctypes.c_bool),
        ("enable_depth_write", ctypes.c_bool),
        ("enable_stencil_test", ctypes.c_bool),
        ("padding", ctypes.c_uint8 * 3),
    )


class BlendState(ctypes.Structure):
    _fields_ = (
        ("src_color_blendfactor", u32),
        ("dst_color_blendfactor", u32),
        ("color_blend_op", u32),
        ("src_alpha_blendfactor", u32),
        ("dst_alpha_blendfactor", u32),
        ("alpha_blend_op", u32),
        ("color_write_mask", ctypes.c_uint8),
        ("enable_blend", ctypes.c_bool),
        ("enable_color_write_mask", ctypes.c_bool),
        ("padding", ctypes.c_uint8 * 2),
    )


class ColorTargetDescription(ctypes.Structure):
    _fields_ = (("format", u32), ("blend_state", BlendState))


class TargetInfo(ctypes.Structure):
    _fields_ = (
        ("color_target_descriptions", ctypes.POINTER(ColorTargetDescription)),
        ("num_color_targets", u32),
        ("depth_stencil_format", u32),
        ("has_depth_stencil_target", ctypes.c_bool),
        ("padding", ctypes.c_uint8 * 3),
    )


class PipelineInfo(ctypes.Structure):
    _fields_ = (
        ("vertex_shader", ptr),
        ("fragment_shader", ptr),
        ("vertex_input_state", VertexInput),
        ("primitive_type", u32),
        ("rasterizer_state", Rasterizer),
        ("multisample_state", Multisample),
        ("depth_stencil_state", DepthStencil),
        ("target_info", TargetInfo),
        ("props", u32),
    )


class ColorTargetInfo(ctypes.Structure):
    _fields_ = (
        ("texture", ptr),
        ("mip_level", u32),
        ("layer_or_depth_plane", u32),
        ("clear_color", ctypes.c_float * 4),
        ("load_op", u32),
        ("store_op", u32),
        ("resolve_texture", ptr),
        ("resolve_mip_level", u32),
        ("resolve_layer", u32),
        ("cycle", ctypes.c_bool),
        ("cycle_resolve_texture", ctypes.c_bool),
        ("padding", ctypes.c_uint8 * 2),
    )


class TransferBufferInfo(ctypes.Structure):
    _fields_ = (("usage", u32), ("size", u32), ("props", u32))


class TextureTransfer(ctypes.Structure):
    _fields_ = (("transfer_buffer", ptr), ("offset", u32), ("pixels_per_row", u32), ("rows_per_layer", u32))


class TextureRegion(ctypes.Structure):
    _fields_ = (
        ("texture", ptr),
        ("mip_level", u32),
        ("layer", u32),
        ("x", u32),
        ("y", u32),
        ("z", u32),
        ("w", u32),
        ("h", u32),
        ("d", u32),
    )


class SamplerBinding(ctypes.Structure):
    _fields_ = (("texture", ptr), ("sampler", ptr))


SDL_FUNCTIONS = {
    "SDL_Init": (ctypes.c_bool, (u32,)),
    "SDL_Quit": (None, ()),
    "SDL_GetError": (ctypes.c_char_p, ()),
    "SDL_CreateGPUDevice": (ptr, (u32, ctypes.c_bool, ctypes.c_char_p)),
    "SDL_DestroyGPUDevice": (None, (ptr,)),
    "SDL_CreateGPUShader": (ptr, (ptr, ctypes.POINTER(ShaderInfo))),
    "SDL_ReleaseGPUShader": (None, (ptr, ptr)),
    "SDL_CreateGPUTexture": (ptr, (ptr, ctypes.POINTER(TextureInfo))),
    "SDL_CreateGPUSampler": (ptr, (ptr, ctypes.POINTER(SamplerInfo))),
    "SDL_CreateGPUGraphicsPipeline": (ptr, (ptr, ctypes.POINTER(PipelineInfo))),
    "SDL_CreateGPUTransferBuffer": (ptr, (ptr, ctypes.POINTER(TransferBufferInfo))),
    "SDL_MapGPUTransferBuffer": (ptr, (ptr, ptr, ctypes.c_bool)),
    "SDL_UnmapGPUTransferBuffer": (None, (ptr, ptr)),
    "SDL_AcquireGPUCommandBuffer": (ptr, (ptr,)),
    "SDL_BeginGPUCopyPass": (ptr, (ptr,)),
    "SDL_UploadToGPUTexture": (
        None,
        (ptr, ctypes.POINTER(TextureTransfer), ctypes.POINTER(TextureRegion), ctypes.c_bool),
    ),
    "SDL_DownloadFromGPUTexture": (None, (ptr, ctypes.POINTER(TextureRegion), ctypes.POINTER(TextureTransfer))),
    "SDL_EndGPUCopyPass": (None, (ptr,)),
    "SDL_BeginGPURenderPass": (ptr, (ptr, ctypes.POINTER(ColorTargetInfo), u32, ptr)),
    "SDL_BindGPUGraphicsPipeline": (None, (ptr, ptr)),
    "SDL_BindGPUFragmentSamplers": (None, (ptr, u32, ctypes.POINTER(SamplerBinding), u32)),
    "SDL_PushGPUFragmentUniformData": (None, (ptr, u32, ptr, u32)),
    "SDL_DrawGPUPrimitives": (None, (ptr, u32, u32, u32, u32)),
    "SDL_EndGPURenderPass": (None, (ptr,)),
    "SDL_SubmitGPUCommandBufferAndAcquireFence": (ptr, (ptr,)),
    "SDL_WaitForGPUFences": (ctypes.c_bool, (ptr, ctypes.c_bool, ctypes.POINTER(ptr), u32)),
    "SDL_ReleaseGPUFence": (None, (ptr, ptr)),
}


class Gpu:
    """A Direct3D 12 device of SDL's, two pictures to read from, one to draw into, and the game's vertex shader."""

    def __init__(self, sdl_dll: pathlib.Path, vertex_code: bytes, width: int, height: int) -> None:
        self.sdl = ctypes.CDLL(str(sdl_dll))
        for name, (result, arguments) in SDL_FUNCTIONS.items():
            function = getattr(self.sdl, name)
            function.restype = result
            function.argtypes = arguments
        self.width = width
        self.height = height
        self.need(self.sdl.SDL_Init(SDL_INIT_VIDEO), "SDL_Init")
        self.device = self.need(self.sdl.SDL_CreateGPUDevice(SHADERFORMAT_DXIL, False, b"direct3d12"), "a device")
        self.vertex = self.shader(vertex_code, b"fullscreen_vs", STAGE_VERTEX)
        self.lit = self.texture(USAGE_SAMPLER)
        self.marks = self.texture(USAGE_SAMPLER)
        self.target = self.texture(USAGE_COLOR_TARGET)
        self.samplers = {
            name: self.sampler(kind) for name, kind in (("nearest", FILTER_NEAREST), ("linear", FILTER_LINEAR))
        }
        size = width * height * FLOAT4_BYTES
        self.upload = self.transfer(TRANSFER_UPLOAD, size)
        self.download = self.transfer(TRANSFER_DOWNLOAD, size)
        self.pipelines: dict[str, int] = {}

    def need(self, value, what: str):  # noqa: ANN001, ANN201: whatever SDL returned, when it is not nothing
        if not value:
            fail(f"SDL could not make {what}: {self.sdl.SDL_GetError().decode(errors='replace')}")
        return value

    def shader(self, code: bytes, entry: bytes, stage: int) -> int | None:
        """SDL's shader of this code; nothing when Direct3D refuses it."""
        info = ShaderInfo(code_size=len(code), code=code, entrypoint=entry, format=SHADERFORMAT_DXIL, stage=stage)
        if stage == STAGE_FRAGMENT:
            info.num_samplers = 2
            info.num_uniform_buffers = 1
        return self.sdl.SDL_CreateGPUShader(self.device, ctypes.byref(info))

    def texture(self, usage: int) -> int:
        info = TextureInfo(0, FORMAT_FLOAT4, usage, self.width, self.height, 1, 1, 0, 0)
        return self.need(self.sdl.SDL_CreateGPUTexture(self.device, ctypes.byref(info)), "a texture")

    def sampler(self, kind: int) -> int:
        info = SamplerInfo(min_filter=kind, mag_filter=kind, mipmap_mode=0)
        info.address_mode_u = info.address_mode_v = info.address_mode_w = ADDRESS_CLAMP
        return self.need(self.sdl.SDL_CreateGPUSampler(self.device, ctypes.byref(info)), "a sampler")

    def transfer(self, usage: int, size: int) -> int:
        info = TransferBufferInfo(usage, size, 0)
        return self.need(self.sdl.SDL_CreateGPUTransferBuffer(self.device, ctypes.byref(info)), "a transfer buffer")

    def add(self, name: str, code: bytes) -> None:
        """A pipeline of the game's vertex shader and this pixel shader, into a float picture."""
        pixel = self.shader(code, ENTRY, STAGE_FRAGMENT)
        if not pixel:
            fail(f"Direct3D refused the shader '{name}': {self.sdl.SDL_GetError().decode(errors='replace')}")
        description = ColorTargetDescription(format=FORMAT_FLOAT4)
        info = PipelineInfo(vertex_shader=self.vertex, fragment_shader=pixel)
        info.target_info.color_target_descriptions = ctypes.pointer(description)
        info.target_info.num_color_targets = 1
        pipeline = self.sdl.SDL_CreateGPUGraphicsPipeline(self.device, ctypes.byref(info))
        self.pipelines[name] = self.need(pipeline, f"a pipeline with the shader '{name}'")
        self.sdl.SDL_ReleaseGPUShader(self.device, pixel)

    def wait(self, commands: int) -> None:
        fence = ptr(self.need(self.sdl.SDL_SubmitGPUCommandBufferAndAcquireFence(commands), "a fence"))
        self.need(self.sdl.SDL_WaitForGPUFences(self.device, True, ctypes.byref(fence), 1), "the end of the drawing")
        self.sdl.SDL_ReleaseGPUFence(self.device, fence)

    def fill(self, texture: int, pixels: array.array) -> None:
        raw = pixels.tobytes()
        mapped = self.need(self.sdl.SDL_MapGPUTransferBuffer(self.device, self.upload, True), "a mapping")
        ctypes.memmove(mapped, raw, len(raw))
        self.sdl.SDL_UnmapGPUTransferBuffer(self.device, self.upload)
        commands = self.need(self.sdl.SDL_AcquireGPUCommandBuffer(self.device), "a command buffer")
        copy = self.sdl.SDL_BeginGPUCopyPass(commands)
        source = TextureTransfer(self.upload, 0, self.width, self.height)
        region = TextureRegion(texture, 0, 0, 0, 0, 0, self.width, self.height, 1)
        self.sdl.SDL_UploadToGPUTexture(copy, ctypes.byref(source), ctypes.byref(region), False)
        self.sdl.SDL_EndGPUCopyPass(copy)
        self.wait(commands)

    def pass_of(self, commands: int, name: str, sampler: str, view: array.array) -> None:
        target = ColorTargetInfo(texture=self.target, load_op=LOADOP_CLEAR, store_op=STOREOP_STORE)
        render = self.sdl.SDL_BeginGPURenderPass(commands, ctypes.byref(target), 1, None)
        self.sdl.SDL_BindGPUGraphicsPipeline(render, self.pipelines[name])
        bindings = (SamplerBinding * 2)(
            SamplerBinding(self.lit, self.samplers[sampler]), SamplerBinding(self.marks, self.samplers[sampler])
        )
        self.sdl.SDL_BindGPUFragmentSamplers(render, 0, bindings, 2)
        constants = view.tobytes()
        self.sdl.SDL_PushGPUFragmentUniformData(commands, 0, constants, len(constants))
        self.sdl.SDL_DrawGPUPrimitives(render, 3, 1, 0, 0)
        self.sdl.SDL_EndGPURenderPass(render)

    def draw(self, name: str, sampler: str, view: array.array) -> array.array:
        """The picture this shader draws, as floats: red, green, blue, alpha of each pixel, row by row."""
        commands = self.need(self.sdl.SDL_AcquireGPUCommandBuffer(self.device), "a command buffer")
        self.pass_of(commands, name, sampler, view)
        copy = self.sdl.SDL_BeginGPUCopyPass(commands)
        region = TextureRegion(self.target, 0, 0, 0, 0, 0, self.width, self.height, 1)
        to = TextureTransfer(self.download, 0, self.width, self.height)
        self.sdl.SDL_DownloadFromGPUTexture(copy, ctypes.byref(region), ctypes.byref(to))
        self.sdl.SDL_EndGPUCopyPass(copy)
        self.wait(commands)
        mapped = self.need(self.sdl.SDL_MapGPUTransferBuffer(self.device, self.download, False), "a mapping")
        picture = array.array("f")
        picture.frombytes(ctypes.string_at(mapped, self.width * self.height * FLOAT4_BYTES))
        self.sdl.SDL_UnmapGPUTransferBuffer(self.device, self.download)
        return picture

    def cost(self, name: str, sampler: str, view: array.array, draws: int) -> float:
        """Milliseconds for one drawing of this shader, from many in a row."""
        start = time.perf_counter()
        commands = self.need(self.sdl.SDL_AcquireGPUCommandBuffer(self.device), "a command buffer")
        for _ in range(draws):
            self.pass_of(commands, name, sampler, view)
        self.wait(commands)
        return (time.perf_counter() - start) * 1000.0 / draws

    def close(self) -> None:
        self.sdl.SDL_DestroyGPUDevice(self.device)
        self.sdl.SDL_Quit()


# --- the made-up pictures -------------------------------------------------------------------------------------------


@dataclass
class Scene:
    """A picture of the lit scene and one of normals and depth, as the game's outline pass gets them."""

    name: str
    lit: array.array
    marks: array.array
    width: int = WIDTH
    height: int = HEIGHT

    def put(self, x: int, y: int, normal: tuple[float, float, float], length: float, depth: float) -> None:
        if 0 <= x < self.width and 0 <= y < self.height:
            scale = length / math.sqrt(sum(part * part for part in normal))
            at = (y * self.width + x) * 4
            self.marks[at : at + 4] = array.array("f", [normal[0] * scale, normal[1] * scale, normal[2] * scale, depth])

    def box(
        self, at: tuple[int, int, int, int], normal: tuple[float, float, float], length: float, depth: float
    ) -> None:
        left, top, wide, high = at
        for y in range(top, top + high):
            for x in range(left, left + wide):
                self.put(x, y, normal, length, depth + 0.01 * (x - left) + 0.02 * (y - top))

    def is_kind(self, x: int, y: int, kind: int) -> bool:
        at = (y * self.width + x) * 4
        length = math.sqrt(sum(part * part for part in self.marks[at : at + 3]))
        return length > 1.25 and min(round((length - 1.0) * 2.0), 4) == kind  # noqa: PLR2004: as outline.hlsl


def kind_length(kind: int) -> float:
    return 1.0 + 0.5 * kind


def empty_scene(name: str, generator: random.Random, width: int = WIDTH, height: int = HEIGHT) -> Scene:
    """Ground that slopes away under a sky, in random colours."""
    lit = array.array("f", [generator.uniform(0.05, 1.5) for _ in range(width * height * 4)])
    scene = Scene(name, lit, array.array("f", bytes(width * height * FLOAT4_BYTES)), width, height)
    for y in range(height):
        for x in range(width):
            if y < height // 8:
                scene.marks[(y * width + x) * 4 + 3] = SKY
            else:
                scene.put(x, y, (0.05, 1.0, 0.1), 1.0, 400.0 / (y - height // 8 + 1) + 0.03 * x)
    return scene


def things_scene(generator: random.Random) -> Scene:
    """Every sort of thing the shader tells apart, as boxes and as sticks, in front of the ground and behind it."""
    scene = empty_scene("things", generator)
    normals = ((1.0, 0.2, 0.1), (0.0, 0.3, 1.0), (-0.6, 0.6, 0.3), (0.2, -0.1, -1.0))
    lengths = [0.2, 0.65, 0.8, 0.91, 1.0, 1.03, 1.06, 1.1, 1.15, 1.21, 1.24]
    lengths += [kind_length(kind) for kind in range(1, 7)]  # kinds 5 and 6 count as 4
    for index, length in enumerate(lengths):
        column = 2 + (index % 9) * 10
        row = 12 + (index // 9) * 14
        scene.box((column, row, 6, 8), normals[index % 4], length, 6.0 + 3.0 * index)
        scene.box((column + 3, row + 5, 5, 6), normals[(index + 1) % 4], 1.0, 4.0 + 2.0 * index)
    for kind in range(1, 5):  # sticks one and two pixels wide, upright, lying and slanted, near and far
        left = 2 + (kind - 1) * 23
        for y in range(42, 58):
            scene.put(left, y, normals[0], kind_length(kind), 5.0)
            scene.put(left + 5, y, normals[1], kind_length(kind), 300.0)
            scene.put(left + 9, y, normals[2], kind_length(kind), 9.0)
            scene.put(left + 10, y, normals[2], kind_length(kind), 9.0)
            scene.put(left + 14 + (y - 42) // 2, y, normals[3], kind_length(kind), 7.0)
        for x in range(left, left + 20):
            scene.put(x, 60 + kind % 2, normals[1], kind_length(kind), 3.0)
            scene.put(x, 64, normals[1], kind_length(kind), 3.0)
            scene.put(x, 65, normals[1], kind_length(kind), 3.0)
    for x in range(83, 95):  # a hollow whose depth bends a little, of a thing that reaches far, and an ordinary one
        for y in range(27, 33):
            scene.put(x, y, normals[1], 1.15, 10.0 + 0.018 * (x - 88) ** 2)
            scene.put(x, y + 6, normals[1], 1.0, 10.0 + 0.03 * (x - 88) ** 2)
    for kind in range(2, 5):  # a thing of kind 1 with each other kind beside it
        scene.box((4 + kind * 20, 67, 6, 4), normals[0], kind_length(1), 8.0)
        scene.box((10 + kind * 20, 67, 4, 4), normals[2], kind_length(kind), 8.0)
    return scene


SKY_SHARE = 0.05  # of the noise's pixels


def noise_scene(generator: random.Random) -> Scene:
    """Every pixel a sort of its own: what no picture of the game has, to try every pairing."""
    scene = empty_scene("noise", generator)
    lengths = [0.1, 0.29, 0.65, 0.75, 0.9, 0.95, 1.0, 1.0, 1.0, 1.03, 1.05, 1.1, 1.18, 1.22, 1.24, 1.3]
    lengths += [kind_length(kind) for kind in range(1, 6)]
    for y in range(scene.height):
        for x in range(scene.width):
            normal = (generator.uniform(-1, 1), generator.uniform(-1, 1), generator.uniform(0.1, 1))
            depth = SKY if generator.random() < SKY_SHARE else generator.choice((0.3, 2.0, 2.2, 8.0, 8.1, 50.0, 400.0))
            scene.put(x, y, normal, generator.choice(lengths), depth * generator.uniform(0.98, 1.02))
    return scene


STICK_DEPTH = 6.0
GROUND_DEPTH = 40.0
INK_KIND = 4
WHITE_KIND = 1
TOOL_KIND = 2
GATE_KIND = 3
STICK_ROWS = range(10, 60)
WHOLE_STICKS = (12, 28, 29)  # across: the upright sticks one and two pixels wide


def sticks_scene(generator: random.Random, kind: int) -> Scene:
    """Sticks of one kind, one to three pixels wide, far apart, in front of a flat wall: for where a type goes."""
    scene = empty_scene(f"sticks of kind {kind}", generator)
    for y in range(scene.height):
        for x in range(scene.width):
            scene.put(x, y, (0.0, 0.0, 1.0), 1.0, GROUND_DEPTH)
    for index, wide in enumerate((1, 2, 3, 1, 2)):
        for y in STICK_ROWS:
            for x in range(wide):
                lean = (y - 10) // 12 if index > 2 else 0  # noqa: PLR2004: the last two lean
                scene.put(12 + index * 16 + x + lean, y, (0.0, 0.0, 1.0), kind_length(kind), STICK_DEPTH)
    return scene


def view_block(generator: random.Random, width: float, marks: bool, size: tuple[float, float]) -> array.array:
    """The game's view block with random numbers everywhere, and likely ones in the rows outline_fs reads."""
    view = array.array("f", [generator.uniform(-2.0, 2.0) for _ in range(VIEW_FLOATS)])

    def row(index: int, values: tuple[float, ...]) -> None:
        view[index * 4 : index * 4 + len(values)] = array.array("f", values)

    def jitter() -> float:
        return generator.uniform(-0.05, 0.05)

    row(ROW_INVERSE, (1.3 + jitter(), jitter(), jitter(), jitter()))
    row(ROW_INVERSE + 1, (jitter(), 0.8 + jitter(), jitter(), jitter()))
    row(ROW_INVERSE + 2, (jitter(), jitter(), jitter(), generator.uniform(5.0, 10.0)))
    row(ROW_INVERSE + 3, (jitter(), jitter(), 1.0 + jitter(), 1.0 + jitter()))
    for column, ahead in enumerate((0.1, -0.15, 0.98)):
        view[(ROW_VIEW + column) * 4 + 2] = -ahead + jitter()
    row(ROW_GROUND, (generator.uniform(0.001, 0.02),))
    row(ROW_OUTLINE, (width, generator.uniform(0.6, 1.5), generator.uniform(0.5, 2.0), generator.uniform(0.5, 2.0)))
    row(ROW_INK, (generator.uniform(0.0, 0.3), generator.uniform(0.0, 0.3), generator.uniform(0.0, 0.3)))
    row(ROW_PICTURE, size)
    view[ROW_MARKS * 4 + 2] = 1.0 if marks else 0.0
    view[ROW_FAINT * 4 + 2] = generator.uniform(0.002, 0.03)
    row(ROW_TOOL, (0.9, 0.6, 0.1))
    row(ROW_GATE, (0.1, 0.5, 0.9))
    view[ROW_DOT * 4 + 3] = 0.0  # no spot of the chain
    return view


def view_blocks(generator: random.Random) -> list[tuple[str, array.array]]:
    whole = (float(WIDTH), float(HEIGHT))
    return [
        ("1 pixel", view_block(generator, 1.0, True, whole)),
        ("2 pixels", view_block(generator, 2.0, True, whole)),
        ("3 pixels", view_block(generator, 3.0, True, whole)),
        ("1.3 pixels", view_block(generator, 1.3, True, whole)),
        ("2.91 pixels, twice the size", view_block(generator, 2.91, True, (WIDTH * 2.0, HEIGHT * 2.0))),
        ("1 pixel, marks off", view_block(generator, 1.0, False, whole)),
        ("no width", view_block(generator, 0.0, True, whole)),
    ]


# The player's choices as the mod writes them for outline.hlsl (src/stereo/outline_choices.h has the same numbers).
CHOICES_AT = ROW_TOOL * 4 + 3  # a float no shader of the game reads
CHOICES_MARK = 8388608.0  # 2^23
WIDTH_PLACES = (
    1,
    16,
    256,
    4096,
    65536,
)  # of the widths after everything else's: white, colour, sticks, machines, nature
TAGGED = 1048576  # 2^20: some things tagged
STRENGTHS_AT = ROW_GATE * 4 + 3  # another float no shader of the game reads
SIXTEENTHS = 16  # a type's strength is 16 less that many sixteenths, 4 bits each, in the order of the widths
MACHINE_SCALE = 64.0  # a machine's normals are that much shorter in the normals image; the ground's and nature's depth
# is negated

# The widths in pixels of the black ink on everything else, the white edge, the coloured highlights, the black ink
# around grade sticks, on machines, and on the ground and nature.
Widths = tuple[int, int, int, int, int, int]


def w(
    ink: int, white: int, colour: int, sticks: int | None = None, machines: int | None = None, nature: int | None = None
) -> Widths:
    """The widths, the black ink's of each type as everything else's unless given."""
    return (
        ink,
        white,
        colour,
        ink if sticks is None else sticks,
        ink if machines is None else machines,
        ink if nature is None else nature,
    )


# How much of each type's line is drawn, 1/16 to 1, in the order of the widths.
Strengths = tuple[float, float, float, float, float, float]
FULL: Strengths = (1.0, 1.0, 1.0, 1.0, 1.0, 1.0)


def chosen(view: array.array, widths: Widths, tagged: bool = False, strengths: Strengths = FULL) -> array.array:
    """The view block with a width and a strength for each type, and whether some things are tagged."""
    with_choices = array.array("f", view)
    with_choices[ROW_OUTLINE * 4] = float(widths[0])
    number = sum(place * width for place, width in zip(WIDTH_PLACES, widths[1:], strict=True))
    with_choices[CHOICES_AT] = CHOICES_MARK + number + (TAGGED if tagged else 0)
    with_choices[STRENGTHS_AT] = float(
        sum(SIXTEENTHS**at * (SIXTEENTHS - round(strength * SIXTEENTHS)) for at, strength in enumerate(strengths))
    )
    return with_choices


# --- the comparisons ------------------------------------------------------------------------------------------------


@dataclass
class Difference:
    largest: float = 0.0  # between two pictures, over every float
    pixels: int = 0  # that differ by more than rounding
    where: str = ""

    def add(self, ours: array.array, theirs: array.array, where: str) -> None:
        for index, (a, b) in enumerate(zip(ours, theirs, strict=True)):
            apart = abs(a - b)
            if not apart <= TOLERANCE * max(1.0, abs(b)):  # also when one is not a number
                self.pixels += 1
            if apart > self.largest or apart != apart:  # noqa: PLR0124: not a number
                self.largest = apart
                self.where = f"{where}, pixel {index // 4 % WIDTH}, {index // 4 // WIDTH}"


def show(gpu: Gpu, scene: Scene) -> None:
    gpu.fill(gpu.lit, scene.lit)
    gpu.fill(gpu.marks, scene.marks)


def compare(gpu: Gpu, scenes: list[Scene], views: list[tuple[str, array.array]], ours: str, stop: bool) -> Difference:
    """How far the shader `ours` is from the game's, over every picture, set of constants and sampler."""
    difference = Difference()
    for scene in scenes:
        show(gpu, scene)
        for view_name, view in views:
            for sampler in gpu.samplers:
                where = f"{scene.name}, {view_name}, {sampler}"
                difference.add(gpu.draw(ours, sampler, view), gpu.draw("game", sampler, view), where)
                if stop and difference.pixels:
                    return difference
    return difference


def check_same(gpu: Gpu, scenes: list[Scene], views: list[tuple[str, array.array]]) -> bool:
    difference = compare(gpu, scenes, views, "as the game", stop=False)
    drawn = len(scenes) * len(views) * len(gpu.samplers)
    print(
        f"the same as the game's: {drawn} pictures of {WIDTH} x {HEIGHT}, largest difference {difference.largest:.3g}"
        f" ({difference.where}), {difference.pixels} floats beyond rounding ({TOLERANCE:g})"
    )
    return difference.pixels == 0


def check_faults(
    gpu: Gpu, scenes: list[Scene], views: list[tuple[str, array.array]], compiled: dict[str, bytes]
) -> bool:
    missed = []
    for what in compiled:
        gpu.add(what, compiled[what])
        difference = compare(gpu, scenes, views, what, stop=True)
        if difference.pixels == 0:
            missed.append(what)
    print(
        f"faults: {len(compiled) - len(missed)} of {len(compiled)} copies with one number changed fail the comparison"
    )
    for what in missed:
        print(f"  NOT caught: {what}")
    return not missed


def check_unchosen(gpu: Gpu, scenes: list[Scene], views: list[tuple[str, array.array]]) -> bool:
    """What the mod ships, with one width for every type and the ink around grade sticks, is the shader that
    was compared with the game's, with the mod's ring; and so it is with the game's own constants, without choices."""
    difference = Difference()
    drawn = 0
    for scene in scenes:
        show(gpu, scene)
        for sampler in gpu.samplers:
            for width in (1, 2, 3):
                plain = array.array("f", views[0][1])
                plain[ROW_OUTLINE * 4] = float(width)
                ours = gpu.draw(SHIPPED, sampler, chosen(plain, w(width, width, width)))
                difference.add(ours, gpu.draw("the mod's ring", sampler, plain), f"{scene.name}, {width} pixels")
                drawn += 1
            for view_name, view in views:  # the game's own constants: no mark of the mod's
                ours = gpu.draw(SHIPPED, sampler, view)
                difference.add(ours, gpu.draw("the mod's ring", sampler, view), f"{scene.name}, {view_name}")
                drawn += 1
    print(
        f"one width: {drawn} pictures of what the mod ships, largest difference from that shader with "
        f"the mod's ring {difference.largest:.3g}, {difference.pixels} floats beyond rounding"
    )
    return difference.pixels == 0


WHITE = (1.0, 1.0, 1.0)


def colour_at(picture: array.array, x: int, y: int) -> tuple[float, ...]:
    at = (y * WIDTH + x) * 4
    return tuple(picture[at : at + 3])


def differs(picture: array.array, other: array.array, x: int, y: int) -> bool:
    at = (y * WIDTH + x) * 4
    return any(abs(picture[at + part] - other[at + part]) > TOLERANCE for part in range(3))


def everywhere() -> list[tuple[int, int]]:
    return [(x, y) for y in range(HEIGHT) for x in range(WIDTH)]


@dataclass
class Type:
    """One of the types of outline the player sets: the black ink as a whole (every type of it), the white edge, the
    coloured highlights."""

    name: str
    kinds: tuple[int, ...]  # of the marked things it is drawn for
    at: tuple[int, ...]  # in the widths

    def widths(self, width: int) -> Widths:
        """This width for the type, a pixel for the others."""
        each = [width if index in self.at else 1 for index in range(6)]
        return (each[0], each[1], each[2], each[3], each[4], each[5])


INK = Type("the black ink", (INK_KIND,), (0, 3, 4, 5))
WHITE_EDGE = Type("the white edge", (WHITE_KIND,), (1,))
HIGHLIGHTS = Type("the coloured highlights", (TOOL_KIND, GATE_KIND), (2,))
TYPES = (INK, WHITE_EDGE, HIGHLIGHTS)


class Choices:
    """What the player's choices do, drawn with one shader: what the mod ships, or a copy with a fault."""

    def __init__(self, gpu: Gpu, shader: str, view: array.array, tell: bool) -> None:
        self.gpu = gpu
        self.shader = shader
        self.view = view  # outlines a pixel wide
        self.generator = random.Random(2)  # the same pictures for every shader
        self.tell = tell
        self.tool = tuple(view[ROW_TOOL * 4 : ROW_TOOL * 4 + 3])
        self.gate = tuple(view[ROW_GATE * 4 : ROW_GATE * 4 + 3])

    def say(self, text: str) -> None:
        if self.tell:
            print(text)

    def draw(self, widths: Widths, tagged: bool = False, strengths: Strengths = FULL) -> array.array:
        return self.gpu.draw(self.shader, "nearest", chosen(self.view, widths, tagged, strengths))

    def drawn(self, picture: array.array, lit: array.array, kind: int, x: int, y: int) -> bool:
        """Whether this pixel shows the line of a marked thing of this kind: its colour, or for the ink any change."""
        if kind == INK_KIND:
            return differs(picture, lit, x, y)
        return colour_at(picture, x, y) == {WHITE_KIND: WHITE, TOOL_KIND: self.tool, GATE_KIND: self.gate}[kind]

    def where(self, outline: Type, kind: int) -> bool:
        """A type is on the pixels beside a stick and not on the stick; with a width of 0 it is nowhere."""
        sticks = sticks_scene(self.generator, kind)
        show(self.gpu, sticks)
        pictures = {"a width": self.draw(w(1, 1, 1)), "no width": self.draw(outline.widths(0))}
        counts = {name: {"stick": 0, "beside": 0} for name in pictures}
        stick_pixels = 0
        for x, y in everywhere():
            stick = sticks.is_kind(x, y, kind)
            stick_pixels += stick
            for name, picture in pictures.items():
                counts[name]["stick" if stick else "beside"] += self.drawn(picture, sticks.lit, kind, x, y)
        self.say(
            f"  {outline.name}, kind {kind}, {stick_pixels} pixels of sticks: "
            + "; ".join(f"{name}: {count['stick']} of them, {count['beside']} beside" for name, count in counts.items())
        )
        good = counts["a width"]["stick"] == 0 and counts["a width"]["beside"] > stick_pixels
        return good and counts["no width"] == {"stick": 0, "beside": 0}

    def kept(self, scenes: list[Scene]) -> bool:
        """A type with a width of 0 is gone, and every pixel of another type is as it was: the white and the coloured
        ones when the ink goes, the coloured ones and every pixel that was not white when the white edge goes, the
        white ones and every pixel that was not coloured when the coloured highlights go."""
        good = True
        counts = {outline.name: [0, 0] for outline in TYPES}  # pixels gone, pixels kept
        for scene in scenes:
            show(self.gpu, scene)
            before = self.draw(w(1, 1, 1))
            for outline in TYPES:
                after = self.draw(outline.widths(0))
                for x, y in everywhere():
                    was = colour_at(before, x, y)
                    if outline is INK:
                        own = was not in (WHITE, self.tool, self.gate)
                    else:
                        own = was == WHITE if outline is WHITE_EDGE else was in (self.tool, self.gate)
                    counts[outline.name][0 if own else 1] += 1
                    if not own:
                        good = good and colour_at(after, x, y) == was
                    elif outline is INK:
                        good = good and colour_at(after, x, y) == colour_at(scene.lit, x, y)
                    else:
                        good = good and colour_at(after, x, y) != was
        self.say(
            "  a width of 0: "
            + "; ".join(
                f"{name}: {gone} pixels of it gone, {kept} others as before" for name, (gone, kept) in counts.items()
            )
        )
        return good and all(gone > 0 and kept > 0 for gone, kept in counts.values())

    def rings(self, scenes: list[Scene]) -> bool:
        """With a width for each type, each type is where it is when every type has that width: the white edge of 2
        pixels over the highlights of 3 over the rest with the ink of 1."""
        good = True
        pixels = {"white": 0, "coloured": 0, "the rest": 0}
        for scene in scenes:
            show(self.gpu, scene)
            mixed = self.draw(w(1, 2, 3))
            white = self.draw(w(2, 2, 2))
            coloured = self.draw(w(3, 0, 3))
            rest = self.draw(w(1, 0, 0))
            for x, y in everywhere():
                if colour_at(white, x, y) == WHITE:
                    expected = WHITE
                    pixels["white"] += 1
                elif colour_at(coloured, x, y) in (self.tool, self.gate):
                    expected = colour_at(coloured, x, y)
                    pixels["coloured"] += 1
                else:
                    expected = colour_at(rest, x, y)
                    pixels["the rest"] += 1
                good = good and colour_at(mixed, x, y) == expected
        self.say(
            "  a width each (the ink 1 pixel, the white edge 2, the highlights 3): "
            + ", ".join(f"{count} pixels {name}" for name, count in pixels.items())
            + ", each as with that width for every type"
        )
        return good and all(count > 0 for count in pixels.values())

    def tagged_half(self, scene: Scene, machine: bool) -> Scene:
        """The scene with the things in the left half of the picture tagged: as machines, their normals
        MACHINE_SCALE times as short; as the ground and nature, their depth negated."""
        tagged = Scene(f"{scene.name}, tagged", scene.lit, array.array("f", scene.marks))
        for y in range(HEIGHT):
            for x in range(WIDTH // 2):
                at = (y * WIDTH + x) * 4
                if machine:
                    for part in range(3):
                        tagged.marks[at + part] = scene.marks[at + part] / MACHINE_SCALE
                else:
                    tagged.marks[at + 3] = -scene.marks[at + 3]
        return tagged

    def without_ink(self, scenes: list[Scene], machine: bool, widths: Widths) -> dict[str, int] | None:
        """Things tagged, the left half of each picture, their type without ink: no ink is drawn on them but the lines
        around marked things, their marks are as before (every white and coloured pixel), the right half beyond the
        reach of the ink is as before, and next to the left half a pixel has as much ink as before or less (edges
        against such a thing are not counted). The bit alone, with nothing tagged, changes nothing. None: wrong."""
        good = True
        counts = {"gone on them": 0, "gone beside them": 0, "marks kept": 0}
        half = WIDTH // 2
        for scene in scenes:
            show(self.gpu, scene)
            before = self.draw(w(1, 1, 1))
            good = good and self.draw(widths, tagged=True) == before
            show(self.gpu, self.tagged_half(scene, machine))
            after = self.draw(widths, tagged=True)
            for x, y in everywhere():
                was = colour_at(before, x, y)
                now = colour_at(after, x, y)
                lit = colour_at(scene.lit, x, y)
                if was in (WHITE, self.tool, self.gate):
                    good = good and now == was
                    counts["marks kept"] += 1
                elif x < half:
                    good = good and now in (was, lit)
                    counts["gone on them"] += now != was
                elif x >= half + 4:  # noqa: PLR2004: the farthest the ink looks, 4 widths
                    good = good and now == was
                else:
                    good = good and all(
                        min(a, b) - TOLERANCE <= c <= max(a, b) + TOLERANCE
                        for a, b, c in zip(lit, was, now, strict=True)
                    )
                    counts["gone beside them"] += now != was
        return counts if good else None

    def own_width(self, scenes: list[Scene], machine: bool, widths: Widths) -> int | None:
        """Things tagged, the left half of each picture, their type's ink 2 pixels wide, the other tagged type's none:
        away from the middle (twice the farthest the ink looks) the left half is as the untagged picture with all of
        the ink 2 pixels wide but around grade sticks, the right half as with 1. How many pixels of ink are in the left
        half; None: wrong."""
        good = True
        inked = 0
        half = WIDTH // 2
        margin = 2 * 4 * 2  # twice 4 widths of 2 pixels
        for scene in scenes:
            show(self.gpu, scene)
            narrow = self.draw(w(1, 1, 1))
            wide = self.draw(w(2, 1, 1, sticks=1))
            show(self.gpu, self.tagged_half(scene, machine))
            after = self.draw(widths, tagged=True)
            for x, y in everywhere():
                if x < half - margin:
                    good = good and colour_at(after, x, y) == colour_at(wide, x, y)
                    inked += differs(wide, scene.lit, x, y)
                elif x >= half + margin:
                    good = good and colour_at(after, x, y) == colour_at(narrow, x, y)
        return inked if good else None

    def tagged(self, scenes: list[Scene]) -> bool:
        """For each tag, machines and the ground and nature: without ink, and with a width of their own."""
        good = True
        for name, machine, none, own in (
            ("machines", True, w(1, 1, 1, machines=0), w(1, 1, 1, machines=2, nature=0)),
            ("the ground and nature", False, w(1, 1, 1, nature=0), w(1, 1, 1, machines=0, nature=2)),
        ):
            counts = self.without_ink(scenes, machine, none)
            inked = self.own_width(scenes, machine, own)
            good = good and counts is not None and all(count > 0 for count in counts.values())
            good = good and inked is not None and inked > 0
            if counts is None:
                self.say(f"  {name} without ink: WRONG")
            else:
                self.say(
                    f"  {name} without ink: " + ", ".join(f"{count} pixels {what}" for what, count in counts.items())
                )
            self.say(f"  {name} 2 pixels wide: {inked} pixels of ink on them as at that width elsewhere")
        return good

    def same_width(self, scenes: list[Scene]) -> bool:
        """Machines, and the ground and nature, are always tagged: with the same width as everything else, the picture
        is the same as untagged, with either sampler (a filtered read between a tagged thing and its neighbour would
        show along their border)."""
        changed = 0
        for sampler in self.gpu.samplers:
            for machine in (True, False):
                for scene in scenes:
                    show(self.gpu, scene)
                    before = self.gpu.draw(self.shader, sampler, chosen(self.view, w(1, 1, 1)))
                    show(self.gpu, self.tagged_half(scene, machine))
                    after = self.gpu.draw(self.shader, sampler, chosen(self.view, w(1, 1, 1), tagged=True))
                    changed += sum(differs(after, before, x, y) for x, y in everywhere())
        self.say(f"  tagged at the same width as the rest, both samplers: {changed} pixels changed")
        return changed == 0

    def no_sticks(self, scenes: list[Scene]) -> bool:
        """Without the black ink around grade sticks nothing is drawn on them or beside them, in front of a wall; in
        the other pictures every pixel that changes is next to a grade stick (within the farthest the ink looks, 4
        widths); and sticks of the other kinds are as they were."""
        sticks = sticks_scene(self.generator, INK_KIND)
        show(self.gpu, sticks)
        with_sticks = self.draw(w(1, 1, 1))
        without = self.draw(w(1, 1, 1, sticks=0))
        drawn = sum(differs(without, sticks.lit, x, y) for x, y in everywhere())
        were = sum(differs(with_sticks, sticks.lit, x, y) for x, y in everywhere())
        good = drawn == 0 and were > 0
        changed = 0
        far = 0
        for scene in scenes:
            show(self.gpu, scene)
            before = self.draw(w(1, 1, 1))
            after = self.draw(w(1, 1, 1, sticks=0))
            near = {
                (x + dx, y + dy)
                for x, y in everywhere()
                if scene.is_kind(x, y, INK_KIND)
                for dx in range(-4, 5)
                for dy in range(-4, 5)
            }
            for x, y in everywhere():
                if colour_at(before, x, y) != colour_at(after, x, y):
                    changed += 1
                    far += (x, y) not in near
        others = 0
        for kind in (WHITE_KIND, TOOL_KIND, GATE_KIND):
            show(self.gpu, sticks_scene(self.generator, kind))
            before = self.draw(w(1, 1, 1))
            after = self.draw(w(1, 1, 1, sticks=0))
            others += sum(colour_at(before, x, y) != colour_at(after, x, y) for x, y in everywhere())
        self.say(
            f"  no black ink around grade sticks: {drawn} pixels drawn in front of the wall, {were} with it; "
            f"{changed} pixels changed in the other pictures, {far} of them away from a grade stick; {others} pixels "
            "changed around sticks of the other kinds"
        )
        return good and changed > 0 and far == 0 and others == 0

    def strengths(self, scenes: list[Scene]) -> bool:
        """A type drawn at a share of its strength, a quarter and a half: every pixel of it is that share of the way
        from the picture to the line drawn in full, and every pixel of the other types is as it was."""
        good = True
        counts = {outline.name: 0 for outline in TYPES}
        for scene in scenes:
            show(self.gpu, scene)
            full = self.draw(w(1, 1, 1))
            for outline in TYPES:
                for share in (0.25, 0.5):
                    each = [share if index in outline.at else 1.0 for index in range(6)]
                    faint = self.draw(w(1, 1, 1), strengths=(each[0], each[1], each[2], each[3], each[4], each[5]))
                    for x, y in everywhere():
                        was = colour_at(full, x, y)
                        if outline is INK:
                            own = was not in (WHITE, self.tool, self.gate)
                        else:
                            own = was == WHITE if outline is WHITE_EDGE else was in (self.tool, self.gate)
                        lit = colour_at(scene.lit, x, y)
                        now = colour_at(faint, x, y)
                        expected = tuple(b + (a - b) * share for a, b in zip(was, lit, strict=True)) if own else was
                        good = good and all(abs(a - b) <= 1e-5 for a, b in zip(now, expected, strict=True))
                        counts[outline.name] += own and was != lit
        self.say(
            "  a quarter and half of the strength: "
            + "; ".join(f"{name}: {count} pixels that share of the way" for name, count in counts.items())
            + ", every other pixel as before"
        )
        return good and all(count > 0 for count in counts.values())

    def good(self, scenes: list[Scene]) -> bool:
        good = True
        for outline in TYPES:
            for kind in outline.kinds:
                good = self.where(outline, kind) and good
        good = self.kept(scenes) and good
        good = self.rings(scenes) and good
        good = self.strengths(scenes) and good
        good = self.tagged(scenes) and good
        good = self.same_width(scenes) and good
        return self.no_sticks(scenes) and good


DOT_COLOUR = (0.2, 0.7, 0.3)


def world_at(view: array.array, scene: Scene, x: int, y: int) -> tuple[float, float, float]:
    """Where what a pixel shows is, from the camera, by the matrix from the picture to the world: the place on the
    pixel's ray whose fourth number is 1 over the depth, as a projection has it."""
    depth = scene.marks[(y * scene.width + x) * 4 + 3]
    across = (x + 0.5) / scene.width * 2.0 - 1.0
    up = 1.0 - (y + 0.5) / scene.height * 2.0
    rows = [view[(ROW_INVERSE + row) * 4 : (ROW_INVERSE + row) * 4 + 4] for row in range(4)]
    middle = [rows[0][part] * across + rows[1][part] * up + rows[3][part] for part in range(4)]
    along = (1.0 / depth - middle[3]) / rows[2][3]
    place = [(middle[part] + rows[2][part] * along) * depth for part in range(3)]
    return (place[0], place[1], place[2])


def dot_drawn(gpu: Gpu, scene: Scene, view: array.array, shader: str, at: tuple[int, int]) -> int | None:
    """How many pixels have the chain's spot, put where the pixel there is; none when one has it that should not, one
    lacks it that should have it, or another pixel is not as without the spot."""
    middle = world_at(view, scene, *at)
    depth = scene.marks[(at[1] * scene.width + at[0]) * 4 + 3]
    radius = 0.06 * depth  # some pixels wide
    dotted = array.array("f", view)
    dotted[ROW_DOT * 4 : ROW_DOT * 4 + 4] = array.array("f", (*middle, radius))
    dotted[ROW_DOT_COLOUR * 4 : ROW_DOT_COLOUR * 4 + 3] = array.array("f", DOT_COLOUR)
    show(gpu, scene)
    without = gpu.draw(shader, "nearest", view)
    drawn = gpu.draw(shader, "nearest", dotted)
    count = 0
    for x, y in everywhere():
        away = math.dist(world_at(view, scene, x, y), middle)
        sky = scene.marks[(y * scene.width + x) * 4 + 3] >= SKY
        if abs(away - radius) < radius * 1e-3 and not sky:
            continue  # on the rim, where rounding decides
        inside = away < radius and not sky
        is_dot = all(abs(a - b) <= TOLERANCE for a, b in zip(colour_at(drawn, x, y), DOT_COLOUR, strict=True))
        if inside != is_dot or (not inside and differs(drawn, without, x, y)):
            return None
        count += inside
    return count


def check_dot(gpu: Gpu, scenes: list[Scene], view: array.array) -> bool:
    """The spot where the chain would hook on is on everything near enough to it, of every kind, and nowhere else."""
    counts = [
        dot_drawn(gpu, scene, view, SHIPPED, at)
        for scene in scenes[:1]
        for at in ((5, 15), (25, 15), (45, 30), (60, 60), (90, 29))
    ]
    good = all(count is not None and count > 1 for count in counts)
    print(f"the chain's spot: {'the pixels near it and no other' if good else 'WRONG'} ({counts} pixels at 5 places)")
    return good


def check_choices(gpu: Gpu, scenes: list[Scene], view: array.array, faults: dict[str, bytes]) -> bool:
    print("the choices:")
    good = Choices(gpu, SHIPPED, view, tell=True).good(scenes)
    missed = []
    for what, code in faults.items():
        gpu.add(what, code)
        if Choices(gpu, what, view, tell=False).good(scenes):
            missed.append(what)
    print(
        f"faults in the choices: {len(faults) - len(missed)} of {len(faults)} copies with one change fail those checks"
    )
    for what in missed:
        print(f"  NOT caught: {what}")
    return good and not missed


def check_shipped(fresh: bytes) -> bool:
    same = read_shader() == fresh
    print(
        f"{SHADERS_CPP.name}: "
        + (
            "the code of outline.hlsl as dxc makes it today"
            if same
            else "NOT what dxc makes of outline.hlsl: run with --write"
        )
    )
    return same


# What to time: a name, the widths, and whether some things are tagged.
TIMED: tuple[tuple[str, Widths, bool], ...] = (
    ("one width (the default)", w(1, 1, 1), False),
    ("no black ink around grade sticks", w(1, 1, 1, sticks=0), False),
    ("things tagged (none in the picture)", w(1, 1, 1, machines=2), True),
    ("no ink", w(0, 1, 1, sticks=0, machines=0, nature=0), False),
    ("no outlines", w(0, 0, 0), False),
    ("two widths (the white edge 2 pixels)", w(1, 2, 1), False),
    ("three widths (1, 2 and 3 pixels)", w(1, 2, 3), False),
    ("four widths (and grade sticks 4 pixels)", w(1, 2, 3, sticks=4), False),
)


def time_shaders(args: argparse.Namespace, game_code: bytes, vertex_code: bytes, fresh: bytes) -> None:
    """A rough cost of the pass at an eye's size, over the things picture, tiled; the clock is not held still."""
    width, height = (int(side) for side in args.time.split("x"))
    generator = random.Random(3)
    tile = things_scene(generator)
    scene = Scene("tiled", array.array("f"), array.array("f"), width, height)
    for name in ("lit", "marks"):
        pixels: array.array = getattr(tile, name)
        rows = [
            (pixels[y * WIDTH * 4 : (y + 1) * WIDTH * 4] * (width // WIDTH + 1))[: width * 4] for y in range(HEIGHT)
        ]
        getattr(scene, name).extend(array.array("f", b"".join(rows[y % HEIGHT].tobytes() for y in range(height))))
    gpu = Gpu(args.sdl, vertex_code, width, height)
    gpu.add("game", game_code)
    gpu.add(SHIPPED, fresh)
    show(gpu, scene)
    view = view_block(generator, 1.0, True, (float(width), float(height)))
    draws = 200
    timed = [("the game's shader", "game", view)]
    timed += [(name, SHIPPED, chosen(view, widths, tagged)) for name, widths, tagged in TIMED]
    print(f"cost at {width} x {height}, one drawing, the best of 5 runs of {draws}:")
    for name, shader, constants in timed:
        gpu.cost(shader, "linear", constants, draws)
        best = min(gpu.cost(shader, "linear", constants, draws) for _ in range(5))
        print(f"  {name}: {best:.3f} ms")
    gpu.close()


def faulty_sources(folder: pathlib.Path, faults: tuple[tuple[str, str, str], ...]) -> dict[str, pathlib.Path]:
    source = HLSL.read_text(encoding="utf-8")
    copies = {}
    for index, (what, was, becomes) in enumerate(faults):
        if source.count(was) != 1:
            fail(f"the fault '{what}' is in outline.hlsl {source.count(was)} times, not once: {was!r}")
        copies[f"fault: {what}"] = folder / f"fault_{len(faults)}_{index}.hlsl"
        copies[f"fault: {what}"].write_text(source.replace(was, becomes), encoding="utf-8")
    return copies


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", type=pathlib.Path, default=DEFAULT_GAME, help="folder of dirttown.exe")
    parser.add_argument("--sdl", type=pathlib.Path, default=ROOT / "build" / "Release" / "SDL3.dll", help="the build's")
    parser.add_argument("--dxc", type=pathlib.Path, help="the Windows SDK's dxc.exe; the newest installed if not given")
    parser.add_argument("--write", action="store_true", help="compile outline.hlsl into outline_shaders.cpp first")
    parser.add_argument("--time", metavar="WxH", help="also a rough cost of the pass at this size")
    args = parser.parse_args()
    dxc = args.dxc or find_dxc()
    shaders = args.game / "shaders"
    if not (shaders / "outline_fs.dxil").is_file():
        fail(f"no game in {args.game}; give its folder with --game")
    if not args.sdl.is_file():
        fail(f"no {args.sdl}: build first")
    game_code = (shaders / "outline_fs.dxil").read_bytes()
    vertex_code = (shaders / "fullscreen_vs.dxil").read_bytes()

    as_the_game = {"GAME_CHOICES": "1", "RING_DIAGONAL": GAME_DIAGONAL}
    with tempfile.TemporaryDirectory() as temporary:
        folder = pathlib.Path(temporary)
        fresh = compile_shader(dxc, HLSL, folder / "outline.dxil", {})
        as_game = compile_shader(dxc, HLSL, folder / "as_game.dxil", as_the_game)
        mod_ring = compile_shader(dxc, HLSL, folder / "mod_ring.dxil", {"GAME_CHOICES": "1"})
        faults = {
            what: compile_shader(dxc, source, folder / "fault.dxil", as_the_game)
            for what, source in faulty_sources(folder, FAULTS).items()
        }
        choice_faults = {
            what: compile_shader(dxc, source, folder / "fault.dxil", {})
            for what, source in faulty_sources(folder, CHOICE_FAULTS).items()
        }
    if args.write:
        write_shader(fresh, dxc_version(dxc))

    generator = random.Random(1)
    scenes = [things_scene(generator), noise_scene(generator)]
    views = view_blocks(generator)
    gpu = Gpu(args.sdl, vertex_code, WIDTH, HEIGHT)
    gpu.add("game", game_code)
    gpu.add("as the game", as_game)
    gpu.add("the mod's ring", mod_ring)
    gpu.add(SHIPPED, fresh)
    good = check_same(gpu, scenes, views)
    good = check_faults(gpu, scenes, views, faults) and good
    good = check_unchosen(gpu, scenes, views) and good
    good = check_choices(gpu, scenes, views[0][1], choice_faults) and good
    good = check_dot(gpu, scenes, views[0][1]) and good
    gpu.close()
    good = check_shipped(fresh) and good
    if args.time:
        time_shaders(args, game_code, vertex_code, fresh)
    print("outline_check: " + ("ok" if good else "FAILED"))
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
