"""Checks the mod's outline shader (src/stereo/outline.hlsl) against the game's, pixel for pixel, and makes its
compiled code (src/stereo/outline_shaders.cpp). Run it where the game is installed, when outline.hlsl or the game's
shader changes: the game's file is not ours to ship, so CI cannot.

  py -3.12 tools/outline_check.py           # the check
  py -3.12 tools/outline_check.py --write   # compiles outline.hlsl into outline_shaders.cpp first
  py -3.12 tools/outline_check.py --time 2016x2240   # also a rough cost of each shader at an eye's size

It compiles outline.hlsl with the Windows SDK's dxc, once for each choice of the ink, and draws with Direct3D 12
through the SDL the build downloaded, into float pictures, with the game's own vertex shader:

- **The same as the game's:** outline.hlsl with the game's ring (RING_DIAGONAL=0.7071, the only difference from what
  the mod ships as "around") beside the game's shaders/outline_fs.dxil, over made-up pictures of normals and depth
  with every kind of marked thing, sticks one and two pixels wide, steps in depth, things without normals and things
  that reach far, and one of noise, each with several sets of the game's constants and both ways of reading textures.
  Every pixel must be the same but for rounding; the largest difference is printed.
- **It would catch a fault:** copies of outline.hlsl with one number changed each, one for every part of the shader,
  must all fail that comparison.
- **The choices:** over a picture of sticks, "around" inks the pixels beside a stick and not the stick, "on the edge"
  the stick and not the pixels beside it, "off" nothing; and "off" keeps white and the two colours where the game
  draws them.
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
INKS = ("Around", "OnEdge", "Off")  # the names of the arrays in outline_shaders.cpp, by OUTLINE_INK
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
    ("the ring's reach", "outline.x * 2.0 / post01.xy", "outline.x * 3.0 / post01.xy"),
    ("the ring's depth test", "static const float kNotBehind = 0.97;", "static const float kNotBehind = 0.9;"),
    ("kind 1 seen from kind 1", "found = placeKind < 2.5;", "found = placeKind < 3.5;"),
    ("white", "return float4(1.0, 1.0, 1.0, 1.0);", "return float4(1.0, 1.0, 0.9, 1.0);"),
    ("the tool's colour", "if (strongest > 0.75) {", "if (strongest > 1.25) {"),
    ("the ink of kind 4", "        return 0.25;", "        return 0.5;"),
    ("the ink's depth on the ring", "nearest = min(nearest, place.w);", "nearest = max(nearest, place.w);"),
    ("the ink's fading", "exp(-lengthOf(to) * ground.x)", "exp(-lengthOf(to) * ground.x * 0.9)"),
    ("the ink's mix", "(ink.rgb + lit) * 0.35", "(ink.rgb + lit) * 0.36"),
    (
        "no ink on kind 4",
        "    if (kind > 3.5) {\n#if OUTLINE_INK == INK_ON_EDGE",
        "    if (kind > 4.5) {\n#if OUTLINE_INK == INK_ON_EDGE",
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


def write_shaders(codes: dict[str, bytes], version: str) -> None:
    """Puts the compiled shaders, and the compiler they were made with, in outline_shaders.cpp."""
    text = SHADERS_CPP.read_text(encoding="utf-8")
    for name, code in codes.items():
        pattern = re.compile(rf"constexpr std::array<std::uint8_t, \d+> k{name}\{{.*?\n\}};\n", re.DOTALL)
        if len(pattern.findall(text)) != 1:
            fail(f"{SHADERS_CPP.name} has no array k{name} to fill")
        text = pattern.sub(lambda _match, name=name, code=code: array_text(name, code), text)
    text, count = re.subn(r"\(made with: [^\n]*\)", f"(made with: {version})", text)
    if count != 1:
        fail(f"{SHADERS_CPP.name} has no '(made with: ...)' to fill")
    SHADERS_CPP.write_text(text, encoding="utf-8", newline="\n")


def read_shaders() -> dict[str, bytes]:
    text = SHADERS_CPP.read_text(encoding="utf-8")
    codes = {}
    for name in INKS:
        found = re.search(rf"constexpr std::array<std::uint8_t, \d+> k{name}\{{(.*?)\n\}};", text, re.DOTALL)
        if found is None:
            sys.exit(f"outline_check: {SHADERS_CPP.name} has no array k{name}")
        codes[name] = bytes(int(byte, 16) for byte in re.findall(r"0x([0-9A-F]{2})", found.group(1)))
    return codes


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


STICK_KIND = 4
STICK_DEPTH = 6.0
GROUND_DEPTH = 40.0


def sticks_scene(generator: random.Random) -> Scene:
    """Sticks of kind 4, one to three pixels wide, far apart, in front of a flat wall: for the choices of the ink."""
    scene = empty_scene("sticks", generator)
    for y in range(scene.height):
        for x in range(scene.width):
            scene.put(x, y, (0.0, 0.0, 1.0), 1.0, GROUND_DEPTH)
    for index, wide in enumerate((1, 2, 3, 1, 2)):
        for y in range(10, 60):
            for x in range(wide):
                lean = (y - 10) // 12 if index > 2 else 0  # noqa: PLR2004: the last two lean
                scene.put(12 + index * 16 + x + lean, y, (0.0, 0.0, 1.0), kind_length(STICK_KIND), STICK_DEPTH)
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


def compare(gpu: Gpu, scenes: list[Scene], views: list[tuple[str, array.array]], ours: str, stop: bool) -> Difference:
    """How far the shader `ours` is from the game's, over every picture, set of constants and sampler."""
    difference = Difference()
    for scene in scenes:
        gpu.fill(gpu.lit, scene.lit)
        gpu.fill(gpu.marks, scene.marks)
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


def check_choices(gpu: Gpu, sticks: Scene, things: Scene, views: list[tuple[str, array.array]]) -> bool:
    """What each choice of the ink does to sticks of kind 4, and that "off" keeps white and the colours."""
    view = views[0][1]  # 1 pixel wide
    gpu.fill(gpu.lit, sticks.lit)
    gpu.fill(gpu.marks, sticks.marks)
    pictures = {name: gpu.draw(name, "nearest", view) for name in INKS}
    counts = {name: {"stick": 0, "beside": 0} for name in INKS}
    sticks_pixels = 0
    for y in range(HEIGHT):
        for x in range(WIDTH):
            at = (y * WIDTH + x) * 4
            stick = sticks.is_kind(x, y, STICK_KIND)
            sticks_pixels += stick
            for name in INKS:
                changed = any(abs(pictures[name][at + part] - sticks.lit[at + part]) > TOLERANCE for part in range(3))
                counts[name]["stick" if stick else "beside"] += changed
    print(
        f"the choices, over {sticks_pixels} pixels of sticks of kind 4: "
        + "; ".join(
            f"{name}: {count['stick']} of them inked, {count['beside']} beside them" for name, count in counts.items()
        )
    )
    good = counts["Around"]["stick"] == 0 and counts["Around"]["beside"] > sticks_pixels
    good = good and counts["OnEdge"]["beside"] == 0
    good = good and counts["Off"] == {"stick": 0, "beside": 0}

    # Sticks one and two pixels wide are inked whole; three wide, their two sides.
    whole = sum(1 for y in range(10, 60) for x in (12, 28, 29) if sticks.is_kind(x, y, STICK_KIND))
    inked = sum(
        1
        for y in range(10, 60)
        for x in (12, 28, 29)
        if any(
            abs(pictures["OnEdge"][(y * WIDTH + x) * 4 + part] - sticks.lit[(y * WIDTH + x) * 4 + part]) > TOLERANCE
            for part in range(3)
        )
    )
    print(f"on the edge: {inked} of the {whole} pixels of the upright sticks one and two pixels wide are inked")
    good = good and inked == whole

    gpu.fill(gpu.lit, things.lit)
    gpu.fill(gpu.marks, things.marks)
    around = gpu.draw("Around", "nearest", view)
    kept = 0
    for name in ("OnEdge", "Off"):
        picture = gpu.draw(name, "nearest", view)
        for at in range(0, len(around), 4):
            colour = tuple(around[at : at + 3])
            if colour in (
                (1.0, 1.0, 1.0),
                tuple(view[ROW_TOOL * 4 : ROW_TOOL * 4 + 3]),
                tuple(view[ROW_GATE * 4 : ROW_GATE * 4 + 3]),
            ):
                kept += 1
                good = good and tuple(picture[at : at + 3]) == colour
            elif name == "Off":
                good = good and tuple(picture[at : at + 3]) == tuple(things.lit[at : at + 3])
    print(f"white and the two colours: {kept // 2} pixels, the same with every choice; 'off' changes no other pixel")
    return good and kept > 0


def check_shipped(fresh: dict[str, bytes]) -> bool:
    shipped = read_shaders()
    same = all(shipped[name] == fresh[name] for name in INKS)
    print(
        f"{SHADERS_CPP.name}: "
        + (
            "the code of outline.hlsl as dxc makes it today"
            if same
            else "NOT what dxc makes of outline.hlsl: run with --write"
        )
    )
    return same


def time_shaders(args: argparse.Namespace, game_code: bytes, vertex_code: bytes, fresh: dict[str, bytes]) -> None:
    """A rough cost of each shader at an eye's size, over the things picture, tiled; the clock is not held still."""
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
    for name in INKS:
        gpu.add(name, fresh[name])
    gpu.fill(gpu.lit, scene.lit)
    gpu.fill(gpu.marks, scene.marks)
    view = view_block(generator, 1.0, True, (float(width), float(height)))
    draws = 200
    print(f"cost at {width} x {height}, one drawing, the best of 5 runs of {draws}:")
    for name in ("game", *INKS):
        gpu.cost(name, "linear", view, draws)
        best = min(gpu.cost(name, "linear", view, draws) for _ in range(5))
        print(f"  {name}: {best:.3f} ms")
    gpu.close()


def faulty_sources(folder: pathlib.Path) -> dict[str, pathlib.Path]:
    source = HLSL.read_text(encoding="utf-8")
    copies = {}
    for index, (what, was, becomes) in enumerate(FAULTS):
        if source.count(was) != 1:
            fail(f"the fault '{what}' is in outline.hlsl {source.count(was)} times, not once: {was!r}")
        copies[f"fault: {what}"] = folder / f"fault_{index}.hlsl"
        copies[f"fault: {what}"].write_text(source.replace(was, becomes), encoding="utf-8")
    return copies


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", type=pathlib.Path, default=DEFAULT_GAME, help="folder of dirttown.exe")
    parser.add_argument("--sdl", type=pathlib.Path, default=ROOT / "build" / "Release" / "SDL3.dll", help="the build's")
    parser.add_argument("--dxc", type=pathlib.Path, help="the Windows SDK's dxc.exe; the newest installed if not given")
    parser.add_argument("--write", action="store_true", help="compile outline.hlsl into outline_shaders.cpp first")
    parser.add_argument("--time", metavar="WxH", help="also a rough cost of each shader at this size")
    args = parser.parse_args()
    dxc = args.dxc or find_dxc()
    shaders = args.game / "shaders"
    if not (shaders / "outline_fs.dxil").is_file():
        fail(f"no game in {args.game}; give its folder with --game")
    if not args.sdl.is_file():
        fail(f"no {args.sdl}: build first")
    game_code = (shaders / "outline_fs.dxil").read_bytes()
    vertex_code = (shaders / "fullscreen_vs.dxil").read_bytes()

    with tempfile.TemporaryDirectory() as temporary:
        folder = pathlib.Path(temporary)
        fresh = {
            name: compile_shader(dxc, HLSL, folder / f"{name}.dxil", {"OUTLINE_INK": str(ink)})
            for ink, name in enumerate(INKS)
        }
        as_game = compile_shader(dxc, HLSL, folder / "as_game.dxil", {"RING_DIAGONAL": GAME_DIAGONAL})
        faults = {
            what: compile_shader(dxc, source, folder / "fault.dxil", {"RING_DIAGONAL": GAME_DIAGONAL})
            for what, source in faulty_sources(folder).items()
        }
    if args.write:
        write_shaders(fresh, dxc_version(dxc))

    generator = random.Random(1)
    scenes = [things_scene(generator), noise_scene(generator)]
    views = view_blocks(generator)
    gpu = Gpu(args.sdl, vertex_code, WIDTH, HEIGHT)
    gpu.add("game", game_code)
    gpu.add("as the game", as_game)
    for name in INKS:
        gpu.add(name, fresh[name])
    good = check_same(gpu, scenes, views)
    good = check_faults(gpu, scenes, views, faults) and good
    good = check_choices(gpu, sticks_scene(generator), scenes[0], views) and good
    gpu.close()
    good = check_shipped(fresh) and good
    if args.time:
        time_shaders(args, game_code, vertex_code, fresh)
    print("outline_check: " + ("ok" if good else "FAILED"))
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
