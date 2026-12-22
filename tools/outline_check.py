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
- **One width, around things:** what the mod ships, given one width for every type, all around things, none of real
  size, or the game's own constants, draws what that shader does with the mod's ring (GAME_CHOICES alone).
- **The choices:** for the black ink, the white edge and the coloured highlights each: around things it is on the
  pixels beside a stick and not on the stick, on the edge on the stick and not beside it, with a width of 0 nowhere,
  and then every pixel of the other types is as it was; with a width each, each type is where that width puts it; a
  type of real size is as many pixels wide as its millimetres are where they are seen, whole up to 8 pixels, and under
  a pixel as faint as it is thinner, around things also beside a near stick in front of a far wall, by its own choice
  only. Copies of outline.hlsl with one change each in those parts must fail these checks.
- **What the mod ships:** the bytes in outline_shaders.cpp are what dxc makes of outline.hlsl today.

It never starts the game.
"""

import argparse
import array
import ctypes
import itertools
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

# One number changed in a copy of outline.hlsl, for every part of the shader: each must fail the comparison.
FAULTS = (
    ("a marked thing's least length", "static const float kMarked = 1.25;", "static const float kMarked = 1.3;"),
    ("the ring's reach", "width * 2.0 / post01.xy", "width * 3.0 / post01.xy"),
    ("the ring's depth test", "static const float kNotBehind = 0.97;", "static const float kNotBehind = 0.9;"),
    ("kind 1 seen from kind 1", "found = placeKind < 2.5;", "found = placeKind < 3.5;"),
    (
        "white",
        "return coloured(lit, float3(1.0, 1.0, 1.0), shareAt(choices.white, choices.whiteReal, ndc, nearest));",
        "return coloured(lit, float3(1.0, 1.0, 0.9), shareAt(choices.white, choices.whiteReal, ndc, nearest));",
    ),
    ("the tool's colour", "if (strongest > 0.75) {", "if (strongest > 1.25) {"),
    ("the ink of kind 4", "return forInk ? 0.25 : 0.0;", "return forInk ? 0.5 : 0.0;"),
    ("the ink's depth on the ring", "nearest = min(nearest, place.w);", "nearest = max(nearest, place.w);"),
    ("the ink's fading", "exp(-lengthOf(to) * ground.x)", "exp(-lengthOf(to) * ground.x * 0.9)"),
    ("the ink's mix", "(ink.rgb + lit) * 0.35", "(ink.rgb + lit) * 0.36"),
    (
        "no ink on kind 4",
        "    if (kind > 3.5) {\n        [branch] if (choices.inkOnEdge",
        "    if (kind > 4.5) {\n        [branch] if (choices.inkOnEdge",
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
        "                width = whiteWidth;",
        "                width = inkWidth;",
    ),
    (
        "the coloured highlights' own ring",
        "                width = colourWidth;",
        "                width = inkWidth;",
    ),
    (
        "the white edge without the ink",
        "const bool whiteWithInk = white && whiteWidth == inkWidth;",
        "const bool whiteWithInk = white;",
    ),
    (
        "the white edge on the edge",
        "onOwnEdge(uv, nd, whiteWidth, 0.5, 1.5)",
        "onOwnEdge(uv, nd, whiteWidth, 1.5, 2.5)",
    ),
    (
        "the coloured highlights on the edge",
        "onOwnEdge(uv, nd, colourWidth, kind - 0.5, kind + 0.5)",
        "onOwnEdge(uv, nd, colourWidth, kind + 0.5, kind + 1.5)",
    ),
    (
        "the ink on the edge by its own choice",
        "    if (choices.inkOnEdge) {\n        // Only where",
        "    if (choices.whiteOnEdge) {\n        // Only where",
    ),
    (
        "the pixels of a real size",
        "return millimetres * 0.001 / (along * pixelAngle);",
        "return millimetres * 0.0012 / (along * pixelAngle);",
    ),
    (
        "the distance along the pixel's way",
        "const float along = max(depth / max(dot(ray, ahead), 0.001), 0.001);",
        "const float along = max(depth, 0.001);",
    ),
    (
        "a real size under a pixel fainter",
        "        return saturate(realPixels(value, ndc, depth));",
        "        return 1.0;",
    ),
    (
        "the coloured highlights of real size by their own choice",
        "const float share = shareAt(choices.colour, choices.colourReal, ndc, nearest);",
        "const float share = shareAt(choices.colour, choices.whiteReal, ndc, nearest);",
    ),
    (
        "the ink's own edges of real size",
        "float amount = inkLeft(ndc, nd.w) * edge * shareAt(choices.ink, choices.inkReal, ndc, nd.w);",
        "float amount = inkLeft(ndc, nd.w) * edge;",
    ),
    (
        "the ring at a near thing's own width",
        "            } else if (farStrongest > 0.0 && reach > own) {",
        "            } else if (false) {",
    ),
    (
        "the most width of a real size",
        "static const float kMostPixels = 8.0;",
        "static const float kMostPixels = 6.0;",
    ),
    (
        "the ink's millimetres",
        "            choices.ink = (float)((bits >> 10) & 31);",
        "            choices.ink = (float)((bits >> 11) & 31);",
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
    text, count = re.subn(r"\(made with: [^\n]*\)", f"(made with: {version})", text)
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


FAR_DEPTHS = (3.0, 6.0, 10.0, 14.0, 20.0, 30.0, 50.0, 80.0)  # metres ahead, of the sticks and boxes of far_scene
FAR_WALL = 400.0
FAR_STEP = 11  # pixels between two sticks
FAR_STICK_ROW = 20  # a row all the sticks cross
FAR_BOX_ROW = 50  # and one all the boxes do
# The real size of the checks, in millimetres, and how much narrower their view is than the others': with it a pixel
# is about 2 mm across at a metre, as in a headset, so the line is 4 pixels wide at 3 m and under one from 14 m.
REAL_MM = 30
REAL_NARROWING = 0.1
REAL_TOLERANCE = 0.01  # of a line's share: the pixel's way worked out here and on the graphics card


def far_stick(index: int) -> int:
    return 6 + index * FAR_STEP


def far_scene(generator: random.Random, kind: int) -> Scene:
    """Sticks of one kind, a pixel wide, and boxes of ordinary things under them, each farther away than the one
    before, in front of a far wall: for lines of real size."""
    scene = empty_scene(f"far sticks of kind {kind}", generator)
    for y in range(scene.height):
        for x in range(scene.width):
            scene.put(x, y, (0.0, 0.0, 1.0), 1.0, FAR_WALL)
    for index, depth in enumerate(FAR_DEPTHS):
        for y in range(8, 34):
            scene.put(far_stick(index), y, (0.0, 0.0, 1.0), kind_length(kind), depth)
        for y in range(44, 58):
            for x in range(far_stick(index), far_stick(index) + 5):
                scene.put(x, y, (0.0, 0.0, 1.0), 1.0, depth)
    return scene


NEAR_BOX = (10, 40, 16, 56)  # left, right (past it), top and bottom (past it) of the near box of near_scene
NEAR_DEPTHS = (3.0, 1.5)  # metres: a line of 5 pixels there, and of the most
NEAR_ROW = 36  # a row it crosses
MOST_PIXELS = 8  # kMostPixels of outline.hlsl


def near_scene(generator: random.Random, kind: int, depth: float) -> Scene:
    """A wide box of one kind, near, in front of a far wall: around it a line of real size is wider than a pixel's."""
    scene = empty_scene(f"a box of kind {kind} {depth:g} m away", generator)
    left, right, top, bottom = NEAR_BOX
    for y in range(scene.height):
        for x in range(scene.width):
            inside = left <= x < right and top <= y < bottom
            scene.put(x, y, (0.0, 0.0, 1.0), kind_length(kind) if inside else 1.0, depth if inside else FAR_WALL)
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
    return view


def narrower(view: array.array) -> array.array:
    """The view block with a view REAL_NARROWING as wide: of the inverse view-projection, the columns of x and y."""
    narrow = array.array("f", view)
    for at in range(ROW_INVERSE * 4, (ROW_INVERSE + 2) * 4):
        narrow[at] = view[at] * REAL_NARROWING
    return narrow


def ndc_of(x: int, y: int) -> tuple[float, float]:
    """A pixel's middle in the picture's own units, from -1 to 1, up the picture, as the game's vertex shader gives."""
    return ((x + 0.5) / WIDTH * 2.0 - 1.0, 1.0 - (y + 0.5) / HEIGHT * 2.0)


def ray_at(view: array.array, ndc: tuple[float, float]) -> tuple[float, ...]:
    """rayAt of outline.hlsl: the way a pixel looks, from the inverse view-projection."""

    def column(index: int) -> list[float]:
        return list(view[(ROW_INVERSE + index) * 4 : (ROW_INVERSE + index) * 4 + 4])

    across, up, place = column(0), column(1), column(3)
    point = [up[i] * ndc[1] + across[i] * ndc[0] + place[i] for i in range(4)]
    way = [point[i] / point[3] for i in range(3)]
    size = math.sqrt(sum(part * part for part in way))
    return tuple(part / size for part in way)


def real_pixels(view: array.array, x: int, y: int, depth: float, millimetres: float) -> float:
    """realPixels of outline.hlsl: how many pixels wide a line of real size is on a thing this far ahead."""
    ndc = ndc_of(x, y)
    ray = ray_at(view, ndc)
    above = ray_at(view, (ndc[0], ndc[1] + 2.0 / view[ROW_PICTURE * 4 + 1]))
    angle = max(math.dist(above, ray), 1e-6)
    ahead = [-view[(ROW_VIEW + column) * 4 + 2] for column in range(3)]
    along = max(depth / max(sum(ray[i] * ahead[i] for i in range(3)), 0.001), 0.001)
    return millimetres * 0.001 / (along * angle)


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
CHOICES_MARK = 4194304.0
COLOUR_TIMES = 32
INK_MM_TIMES = 1024
FLAGS_TIMES = 32768
INK_ON_EDGE = 1
WHITE_ON_EDGE = 2
COLOUR_ON_EDGE = 4
INK_REAL = 8
WHITE_REAL = 16
COLOUR_REAL = 32
ALL_ON_EDGE = INK_ON_EDGE | WHITE_ON_EDGE | COLOUR_ON_EDGE
ALL_REAL = INK_REAL | WHITE_REAL | COLOUR_REAL

# Of the ink, the white edge and the coloured highlights: in pixels, or in millimetres for a type of real size.
Widths = tuple[int, int, int]


def chosen(view: array.array, widths: Widths, flags: int = 0) -> array.array:
    """The view block with a width for each type and the choices of where they go and which have a real size. The
    ink of real size keeps a pixel in the game's width, which the game's ground shaders read."""
    ink, white, colour = widths
    ink_mm = ink if flags & INK_REAL else 0
    with_choices = array.array("f", view)
    with_choices[ROW_OUTLINE * 4] = 1.0 if flags & INK_REAL else float(ink)
    with_choices[CHOICES_AT] = (
        CHOICES_MARK + white + COLOUR_TIMES * colour + INK_MM_TIMES * ink_mm + FLAGS_TIMES * flags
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
    """What the mod ships, with one width for every type, around things, none of real size, is the shader that
    was compared with the game's, with the mod's ring; and so it is with the game's own constants, without choices."""
    difference = Difference()
    drawn = 0
    for scene in scenes:
        show(gpu, scene)
        for sampler in gpu.samplers:
            for width in (1, 2, 3):
                plain = array.array("f", views[0][1])
                plain[ROW_OUTLINE * 4] = float(width)
                ours = gpu.draw(SHIPPED, sampler, chosen(plain, (width, width, width)))
                difference.add(ours, gpu.draw("the mod's ring", sampler, plain), f"{scene.name}, {width} pixels")
                drawn += 1
            for view_name, view in views:  # the game's own constants: no mark of the mod's
                ours = gpu.draw(SHIPPED, sampler, view)
                difference.add(ours, gpu.draw("the mod's ring", sampler, view), f"{scene.name}, {view_name}")
                drawn += 1
    print(
        f"one width, around things: {drawn} pictures of what the mod ships, largest difference from that shader with "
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
    """One of the three types of outline the player sets."""

    name: str
    kinds: tuple[int, ...]  # of the marked things it is drawn for
    at: int  # in the widths
    on_edge: int  # its choices
    real: int

    def widths(self, width: int) -> Widths:
        """This width for the type, a pixel for the others."""
        return (
            width if self.at == 0 else 1,
            width if self.at == 1 else 1,
            width if self.at == 2 else 1,  # noqa: PLR2004: the third
        )


INK = Type("the black ink", (INK_KIND,), 0, INK_ON_EDGE, INK_REAL)
WHITE_EDGE = Type("the white edge", (WHITE_KIND,), 1, WHITE_ON_EDGE, WHITE_REAL)
HIGHLIGHTS = Type("the coloured highlights", (TOOL_KIND, GATE_KIND), 2, COLOUR_ON_EDGE, COLOUR_REAL)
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

    def draw(self, widths: Widths, flags: int = 0, view: array.array | None = None) -> array.array:
        return self.gpu.draw(self.shader, "nearest", chosen(self.view if view is None else view, widths, flags))

    def drawn(self, picture: array.array, lit: array.array, kind: int, x: int, y: int) -> bool:
        """Whether this pixel shows the line of a marked thing of this kind: its colour, or for the ink any change."""
        if kind == INK_KIND:
            return differs(picture, lit, x, y)
        return colour_at(picture, x, y) == {WHITE_KIND: WHITE, TOOL_KIND: self.tool, GATE_KIND: self.gate}[kind]

    def where(self, outline: Type, kind: int) -> bool:
        """Around things a type is on the pixels beside a stick and not on the stick, on the edge on the stick and
        not beside it, sticks one and two pixels wide whole and wider ones not; with a width of 0 it is nowhere."""
        sticks = sticks_scene(self.generator, kind)
        show(self.gpu, sticks)
        pictures = {
            "around": self.draw((1, 1, 1)),
            "on the edge": self.draw((1, 1, 1), outline.on_edge),
            "no width": self.draw(outline.widths(0)),
        }
        counts = {name: {"stick": 0, "beside": 0} for name in pictures}
        stick_pixels = 0
        for x, y in everywhere():
            stick = sticks.is_kind(x, y, kind)
            stick_pixels += stick
            for name, picture in pictures.items():
                counts[name]["stick" if stick else "beside"] += self.drawn(picture, sticks.lit, kind, x, y)
        whole = [(x, y) for y in STICK_ROWS for x in WHOLE_STICKS]
        whole_drawn = sum(self.drawn(pictures["on the edge"], sticks.lit, kind, x, y) for x, y in whole)
        self.say(
            f"  {outline.name}, kind {kind}, {stick_pixels} pixels of sticks: "
            + "; ".join(f"{name}: {count['stick']} of them, {count['beside']} beside" for name, count in counts.items())
            + f"; on the edge {whole_drawn} of the {len(whole)} pixels of the sticks one and two pixels wide"
        )
        good = counts["around"]["stick"] == 0 and counts["around"]["beside"] > stick_pixels
        good = good and counts["on the edge"]["beside"] == 0 and whole_drawn == len(whole)
        good = good and counts["on the edge"]["stick"] < stick_pixels  # not the middle of a stick three pixels wide
        return good and counts["no width"] == {"stick": 0, "beside": 0}

    def kept(self, scenes: list[Scene]) -> bool:
        """A type with a width of 0 is gone, and every pixel of another type is as it was: the white and the coloured
        ones when the ink goes, the coloured ones and every pixel that was not white when the white edge goes, the
        white ones and every pixel that was not coloured when the coloured highlights go."""
        good = True
        counts = {outline.name: [0, 0] for outline in TYPES}  # pixels gone, pixels kept
        for scene in scenes:
            show(self.gpu, scene)
            before = self.draw((1, 1, 1))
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
            mixed = self.draw((1, 2, 3))
            white = self.draw((2, 2, 2))
            coloured = self.draw((3, 0, 3))
            rest = self.draw((1, 0, 0))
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

    @staticmethod
    def left(on: array.array, off: array.array, lit: array.array, x: int, y: int) -> float:
        """How much of a line is left at a pixel when its type has a real size: of what the line of a pixel adds to the
        picture; -1 where there is no line."""
        at = (y * WIDTH + x) * 4
        part = max(range(3), key=lambda index: abs(off[at + index] - lit[at + index]))
        if abs(off[at + part] - lit[at + part]) <= TOLERANCE:
            return -1.0
        return (on[at + part] - lit[at + part]) / (off[at + part] - lit[at + part])

    def real(self, outline: Type, kind: int) -> bool:
        """A type of real size is whole where its millimetres are a pixel or more and as much less as they are less,
        the farther the less, around things and on the edge, and for the ink also the edges of ordinary things; around
        a near stick in front of a far wall it is wider than a pixel's line; and the other types' choices do not
        change it."""
        far = far_scene(self.generator, kind)
        show(self.gpu, far)
        view = narrower(self.view)
        widths: Widths = (
            REAL_MM if outline.at == 0 else 1,
            REAL_MM if outline.at == 1 else 1,
            REAL_MM if outline.at == 2 else 1,
        )  # noqa: PLR2004: the third
        worst = 0.0
        good = True
        shown = []
        for on_edge, across in ((0, 1), (outline.on_edge, 0)):  # the pixel beside the stick, or the stick's own
            off = self.draw((1, 1, 1), on_edge, view)
            real = self.draw(widths, on_edge | outline.real, view)
            others = self.draw((1, 1, 1), on_edge | (ALL_REAL & ~outline.real), view)
            rows = [(FAR_STICK_ROW, across)]
            if outline is INK and on_edge == 0:
                rows.append((FAR_BOX_ROW, 0))  # the side of a box: an edge of an ordinary thing, on the box
            for y, aside in rows:
                places = [far_stick(index) + aside for index in range(len(FAR_DEPTHS))]
                shares = [self.left(real, off, far.lit, x, y) for x in places]
                for share, x, depth in zip(shares, places, FAR_DEPTHS, strict=True):
                    worst = max(worst, abs(share - min(1.0, real_pixels(view, x, y, depth, REAL_MM))))
                good = good and all(later <= earlier for earlier, later in itertools.pairwise(shares))
                good = good and all(colour_at(others, x, y) == colour_at(off, x, y) for x in places)
                if not shown:
                    shown = [f"{share:.2f}" for share in shares]
        self.say(
            f"  {outline.name}, kind {kind}, {REAL_MM} mm, at {', '.join(f'{depth:g}' for depth in FAR_DEPTHS)} m: "
            f"{', '.join(shown)}; farthest from its pixels: {worst:.2g}"
        )
        return good and worst < REAL_TOLERANCE and self.wider(outline, kind, widths)

    def wider(self, outline: Type, kind: int, widths: Widths) -> bool:
        """Around a near box in front of a far wall, a line of real size reaches as far from the box as twice its
        pixels there, whole, up to MOST_PIXELS, as the game's ring does with a width: farther than a pixel's line."""
        view = narrower(self.view)
        right = NEAR_BOX[1] - 1
        good = True
        for depth in NEAR_DEPTHS:
            near = near_scene(self.generator, kind, depth)
            show(self.gpu, near)
            real = self.draw(widths, outline.real, view)
            wrong = 0
            reached = 0
            for x in range(NEAR_BOX[1], WIDTH):
                reach = min(max(round(real_pixels(view, x, NEAR_ROW, depth, REAL_MM)), 1), MOST_PIXELS)
                drawn = self.drawn(real, near.lit, kind, x, NEAR_ROW)
                wrong += drawn != (x - right <= 2 * reach)
                reached += drawn
            self.say(
                f"    around a box {depth:g} m away: {reached} pixels of the line, {wrong} where they should not be"
            )
            good = good and wrong == 0 and reached > 2  # noqa: PLR2004: a pixel's line is two pixels wide around a box
        return good

    def good(self, scenes: list[Scene]) -> bool:
        good = True
        for outline in TYPES:
            for kind in outline.kinds:
                good = self.where(outline, kind) and good
        good = self.kept(scenes) and good
        good = self.rings(scenes) and good
        for outline in TYPES:
            for kind in outline.kinds:
                good = self.real(outline, kind) and good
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


# What to time: a name, the widths of the ink, the white edge and the coloured highlights, and the choices.
TIMED: tuple[tuple[str, Widths, int], ...] = (
    ("one width, around things (the default)", (1, 1, 1), 0),
    ("the ink on the edge", (1, 1, 1), INK_ON_EDGE),
    ("every type on the edge", (1, 1, 1), ALL_ON_EDGE),
    ("every type of real size, 10 mm", (10, 10, 10), ALL_REAL),
    ("no ink", (0, 1, 1), 0),
    ("no outlines", (0, 0, 0), 0),
    ("two widths (the white edge 2 pixels)", (1, 2, 1), 0),
    ("three widths (1, 2 and 3 pixels)", (1, 2, 3), 0),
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
    timed += [(name, SHIPPED, chosen(view, widths, flags)) for name, widths, flags in TIMED]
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
    gpu.close()
    good = check_shipped(fresh) and good
    if args.time:
        time_shaders(args, game_code, vertex_code, fresh)
    print("outline_check: " + ("ok" if good else "FAILED"))
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
