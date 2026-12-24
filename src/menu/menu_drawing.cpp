// menu_drawing.cpp - the menu's textures, buffers and pipelines, and its copy and render passes.
#include "menu/menu_drawing.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include "menu/menu_shaders.h"
#include "mod/log.h"

namespace dtvr::menu {
namespace {

// Dear ImGui asks for textures no larger: the atlas of the letters at the sizes drawn is some 1024 x 1024.
constexpr int kLargestTexture = 8192;  // pixels; Direct3D 12 takes 16384

// The buffers start at this size and double as the menu needs: one tab is some 20 000 vertices.
constexpr std::uint32_t kLeastBuffer = 256U * 1024U;  // bytes
constexpr std::uint32_t kPixelBytes = 4;              // Dear ImGui's RGBA32 textures

SDL_GPUShaderCreateInfo shaderInfo(std::span<const std::uint8_t> code, const char *entry, SDL_GPUShaderStage stage) {
    const bool pixels = stage == SDL_GPU_SHADERSTAGE_FRAGMENT;
    return {.code_size = code.size(),
            .code = code.data(),
            .entrypoint = entry,
            .format = SDL_GPU_SHADERFORMAT_DXIL,
            .stage = stage,
            .num_samplers = pixels ? 1U : 0U,
            .num_storage_textures = 0,
            .num_storage_buffers = 0,
            .num_uniform_buffers = pixels ? 0U : 1U,
            .props = 0};
}

// The texture a command of Dear ImGui draws with: the mod's own SDL texture, which it named it by.
SDL_GPUTexture *textureOf(ImTextureID identifier) {
    // NOLINTNEXTLINE(performance-no-int-to-ptr): Dear ImGui keeps a backend's texture as an integer
    return reinterpret_cast<SDL_GPUTexture *>(static_cast<std::uintptr_t>(identifier));
}

ImTextureID idOf(const SDL_GPUTexture *texture) {
    return static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(texture));
}

// From the menu's pixels to the viewport's -1 to 1, y up: the scale, then what is added.
struct Transform {
    std::array<float, 2> scale{};
    std::array<float, 2> translate{};
};

}  // namespace

void MenuDrawing::prepareContext() {
    ImGuiIO &input = ImGui::GetIO();
    input.IniFilename = nullptr;
    input.LogFilename = nullptr;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    input.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    input.BackendRendererName = "dirt-town-augmented";
    ImGui::GetPlatformIO().Renderer_TextureMaxWidth = kLargestTexture;
    ImGui::GetPlatformIO().Renderer_TextureMaxHeight = kLargestTexture;
}

void MenuDrawing::start(SDL_GPUDevice *device, const SdlTable &sdl, const char *name) {
    device_ = device;
    sdl_ = sdl;
    name_ = name;
}

void MenuDrawing::stop() {
    if (device_ == nullptr) {
        return;
    }
    if (ImGui::GetCurrentContext() != nullptr) {
        for (ImTextureData *texture : ImGui::GetPlatformIO().Textures) {
            if (texture->GetTexID() != ImTextureID_Invalid) {
                sdl_.SDL_ReleaseGPUTexture(device_, textureOf(texture->GetTexID()));
            }
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        }
    }
    for (Pipeline &pipeline : pipelines_) {
        if (pipeline.pipeline != nullptr) {
            sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, pipeline.pipeline);
        }
        pipeline = {};
    }
    for (SDL_GPUBuffer *buffer : {vertices_, indices_}) {
        if (buffer != nullptr) {
            sdl_.SDL_ReleaseGPUBuffer(device_, buffer);
        }
    }
    if (transfer_ != nullptr) {
        sdl_.SDL_ReleaseGPUTransferBuffer(device_, transfer_);
    }
    if (sampler_ != nullptr) {
        sdl_.SDL_ReleaseGPUSampler(device_, sampler_);
    }
    vertices_ = nullptr;
    indices_ = nullptr;
    transfer_ = nullptr;
    sampler_ = nullptr;
    verticesSize_ = 0;
    indicesSize_ = 0;
    transferSize_ = 0;
    device_ = nullptr;
}

bool MenuDrawing::draw(SDL_GPUCommandBuffer *commands, ImDrawData &data, const MenuTarget &target, bool fresh) {
    if (device_ == nullptr || off_ || target.image == nullptr || target.width < 1.0f || target.height < 1.0f ||
        !prepare(target.format) || (fresh && !send(commands, data))) {
        return false;
    }
    SDL_GPUColorTargetInfo info{};
    info.texture = target.image;
    info.load_op = target.clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    info.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = sdl_.SDL_BeginGPURenderPass(commands, &info, 1, nullptr);
    if (pass == nullptr) {
        turnOff("no render pass");
        return false;
    }
    render(commands, pass, data, target);
    sdl_.SDL_EndGPURenderPass(pass);
    return true;
}

// The textures' changes and the triangles, in a copy pass. Whether they were sent.
bool MenuDrawing::send(SDL_GPUCommandBuffer *commands, ImDrawData &data) {
    SDL_GPUCopyPass *const copy = sdl_.SDL_BeginGPUCopyPass(commands);
    if (copy == nullptr) {
        turnOff("no copy pass");
        return false;
    }
    bool uploaded = true;
    if (data.Textures != nullptr) {
        for (ImTextureData *texture : *data.Textures) {
            uploaded = uploaded && (texture->Status == ImTextureStatus_OK || updateTexture(copy, *texture));
        }
    }
    uploaded = uploaded && upload(copy, data);
    sdl_.SDL_EndGPUCopyPass(copy);
    if (!uploaded) {
        turnOff("its textures or triangles could not be sent to the graphics card");
    }
    return uploaded;
}

// A texture Dear ImGui made or changed, such as its atlas when it adds letters: made, filled or given back. Rare: the
// atlas when the menu first opens, and when a new size or letter is first drawn.
bool MenuDrawing::updateTexture(SDL_GPUCopyPass *pass, ImTextureData &texture) {
    if (texture.Status == ImTextureStatus_WantDestroy) {
        if (texture.UnusedFrames > 0) {  // the graphics card may still read it in a frame in flight otherwise
            sdl_.SDL_ReleaseGPUTexture(device_, textureOf(texture.GetTexID()));
            texture.SetTexID(ImTextureID_Invalid);
            texture.SetStatus(ImTextureStatus_Destroyed);
        }
        return true;
    }
    if (texture.Format != ImTextureFormat_RGBA32) {
        return false;  // the mod never asks for another
    }
    const bool create = texture.Status == ImTextureStatus_WantCreate;
    if (create) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = static_cast<Uint32>(texture.Width);
        info.height = static_cast<Uint32>(texture.Height);
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        const SDL_GPUTexture *const made = sdl_.SDL_CreateGPUTexture(device_, &info);
        if (made == nullptr) {
            return false;
        }
        texture.SetTexID(idOf(made));
    }
    const ImTextureRect whole{.x = 0,
                              .y = 0,
                              .w = static_cast<unsigned short>(texture.Width),
                              .h = static_cast<unsigned short>(texture.Height)};
    const ImTextureRect &part = create ? whole : texture.UpdateRect;
    const auto rowBytes = static_cast<std::uint32_t>(part.w) * kPixelBytes;
    const std::uint32_t bytes = rowBytes * part.h;
    if (bytes == 0) {
        texture.SetStatus(ImTextureStatus_OK);
        return true;
    }
    // Its own transfer buffer, given back at once: SDL keeps it until the copy is done.
    const SDL_GPUTransferBufferCreateInfo transferInfo{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = bytes, .props = 0};
    SDL_GPUTransferBuffer *const transfer = sdl_.SDL_CreateGPUTransferBuffer(device_, &transferInfo);
    auto *const mapped = transfer != nullptr
                             ? static_cast<std::byte *>(sdl_.SDL_MapGPUTransferBuffer(device_, transfer, false))
                             : nullptr;
    if (mapped == nullptr) {
        if (transfer != nullptr) {
            sdl_.SDL_ReleaseGPUTransferBuffer(device_, transfer);
        }
        return false;
    }
    for (int row = 0; row < part.h; row++) {
        std::memcpy(mapped + static_cast<std::size_t>(row) * rowBytes, texture.GetPixelsAt(part.x, part.y + row),
                    rowBytes);
    }
    sdl_.SDL_UnmapGPUTransferBuffer(device_, transfer);
    const SDL_GPUTextureTransferInfo source{
        .transfer_buffer = transfer, .offset = 0, .pixels_per_row = part.w, .rows_per_layer = part.h};
    SDL_GPUTextureRegion destination{};
    destination.texture = textureOf(texture.GetTexID());
    destination.x = part.x;
    destination.y = part.y;
    destination.w = part.w;
    destination.h = part.h;
    destination.d = 1;
    sdl_.SDL_UploadToGPUTexture(pass, &source, &destination, false);
    sdl_.SDL_ReleaseGPUTransferBuffer(device_, transfer);
    texture.SetStatus(ImTextureStatus_OK);
    return true;
}

// The buffer of at least this size, doubled from the one there was when it is too small.
bool MenuDrawing::fit(SDL_GPUBuffer *&buffer, std::uint32_t &size, std::uint32_t wanted,
                      SDL_GPUBufferUsageFlags usage) {
    if (buffer != nullptr && size >= wanted) {
        return true;
    }
    std::uint32_t grown = std::max(size, kLeastBuffer);
    while (grown < wanted) {
        grown *= 2U;
    }
    if (buffer != nullptr) {
        sdl_.SDL_ReleaseGPUBuffer(device_, buffer);  // SDL keeps it while a frame in flight reads it
    }
    const SDL_GPUBufferCreateInfo info{.usage = usage, .size = grown, .props = 0};
    buffer = sdl_.SDL_CreateGPUBuffer(device_, &info);
    size = buffer != nullptr ? grown : 0;
    return buffer != nullptr;
}

// This frame's vertices and indices into the graphics card's buffers, through one transfer buffer that SDL cycles, so
// that a frame in flight keeps its own.
bool MenuDrawing::upload(SDL_GPUCopyPass *pass, const ImDrawData &data) {
    const auto vertexBytes =
        static_cast<std::uint32_t>(static_cast<std::size_t>(data.TotalVtxCount) * sizeof(ImDrawVert));
    const auto indexBytes =
        static_cast<std::uint32_t>(static_cast<std::size_t>(data.TotalIdxCount) * sizeof(ImDrawIdx));
    if (vertexBytes == 0 || indexBytes == 0) {
        return true;
    }
    if (!fit(vertices_, verticesSize_, vertexBytes, SDL_GPU_BUFFERUSAGE_VERTEX) ||
        !fit(indices_, indicesSize_, indexBytes, SDL_GPU_BUFFERUSAGE_INDEX)) {
        return false;
    }
    if (transfer_ == nullptr || transferSize_ < verticesSize_ + indicesSize_) {
        if (transfer_ != nullptr) {
            sdl_.SDL_ReleaseGPUTransferBuffer(device_, transfer_);
        }
        const SDL_GPUTransferBufferCreateInfo info{
            .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = verticesSize_ + indicesSize_, .props = 0};
        transfer_ = sdl_.SDL_CreateGPUTransferBuffer(device_, &info);
        transferSize_ = transfer_ != nullptr ? info.size : 0;
    }
    auto *const mapped = transfer_ != nullptr
                             ? static_cast<std::byte *>(sdl_.SDL_MapGPUTransferBuffer(device_, transfer_, true))
                             : nullptr;
    if (mapped == nullptr) {
        return false;
    }
    std::size_t vertexAt = 0;
    std::size_t indexAt = vertexBytes;
    for (const ImDrawList *list : data.CmdLists) {
        const std::size_t vertexSize = static_cast<std::size_t>(list->VtxBuffer.Size) * sizeof(ImDrawVert);
        const std::size_t indexSize = static_cast<std::size_t>(list->IdxBuffer.Size) * sizeof(ImDrawIdx);
        std::memcpy(mapped + vertexAt, list->VtxBuffer.Data, vertexSize);
        std::memcpy(mapped + indexAt, list->IdxBuffer.Data, indexSize);
        vertexAt += vertexSize;
        indexAt += indexSize;
    }
    sdl_.SDL_UnmapGPUTransferBuffer(device_, transfer_);
    const SDL_GPUTransferBufferLocation vertexSource{.transfer_buffer = transfer_, .offset = 0};
    const SDL_GPUBufferRegion vertexDestination{.buffer = vertices_, .offset = 0, .size = vertexBytes};
    const SDL_GPUTransferBufferLocation indexSource{.transfer_buffer = transfer_, .offset = vertexBytes};
    const SDL_GPUBufferRegion indexDestination{.buffer = indices_, .offset = 0, .size = indexBytes};
    sdl_.SDL_UploadToGPUBuffer(pass, &vertexSource, &vertexDestination, true);
    sdl_.SDL_UploadToGPUBuffer(pass, &indexSource, &indexDestination, true);
    return true;
}

// The sampler once; a pipeline once for each format drawn into.
bool MenuDrawing::prepare(SDL_GPUTextureFormat format) {
    if (format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return false;  // the window is gone: nothing to draw on, and nothing wrong with the menu
    }
    if (sampler_ == nullptr) {
        SDL_GPUSamplerCreateInfo info{};
        info.min_filter = SDL_GPU_FILTER_LINEAR;
        info.mag_filter = SDL_GPU_FILTER_LINEAR;
        info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler_ = sdl_.SDL_CreateGPUSampler(device_, &info);
        if (sampler_ == nullptr) {
            turnOff("no sampler");
            return false;
        }
    }
    if (std::ranges::any_of(pipelines_, [format](const Pipeline &one) { return one.format == format; })) {
        return true;
    }
    const auto free = std::ranges::find(pipelines_, nullptr, &Pipeline::pipeline);
    Pipeline &slot = free != pipelines_.end() ? *free : pipelines_.back();
    if (slot.pipeline != nullptr) {
        sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, slot.pipeline);
    }
    slot = {.format = format, .pipeline = createPipeline(format)};
    if (slot.pipeline == nullptr) {
        turnOff("no shaders or pipeline");
        return false;
    }
    log::info("{}: drawn with a pipeline of the mod's own, into format {}", name_, static_cast<int>(format));
    return true;
}

// Dear ImGui's vertices, its colours mixed over what is there by their alpha, and the alpha kept for a picture of
// premultiplied colours, which the headset takes.
SDL_GPUGraphicsPipeline *MenuDrawing::createPipeline(SDL_GPUTextureFormat format) {
    if ((sdl_.SDL_GetGPUShaderFormats(device_) & SDL_GPU_SHADERFORMAT_DXIL) == 0) {
        return nullptr;
    }
    const SDL_GPUShaderCreateInfo vertexInfo = shaderInfo(menuVertexShader(), "vertexMain", SDL_GPU_SHADERSTAGE_VERTEX);
    const SDL_GPUShaderCreateInfo pixelInfo = shaderInfo(menuPixelShader(), "pixelMain", SDL_GPU_SHADERSTAGE_FRAGMENT);
    SDL_GPUShader *const vertexShader = sdl_.SDL_CreateGPUShader(device_, &vertexInfo);
    SDL_GPUShader *const pixelShader = sdl_.SDL_CreateGPUShader(device_, &pixelInfo);
    SDL_GPUGraphicsPipeline *pipeline = nullptr;
    if (vertexShader != nullptr && pixelShader != nullptr) {
        const SDL_GPUVertexBufferDescription buffer{.slot = 0,
                                                    .pitch = static_cast<Uint32>(sizeof(ImDrawVert)),
                                                    .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
                                                    .instance_step_rate = 0};
        const std::array<SDL_GPUVertexAttribute, 3> attributes{{
            {.location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = 0},
            {.location = 1,
             .buffer_slot = 0,
             .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
             .offset = static_cast<Uint32>(offsetof(ImDrawVert, uv))},
            {.location = 2,
             .buffer_slot = 0,
             .format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
             .offset = static_cast<Uint32>(offsetof(ImDrawVert, col))},
        }};
        SDL_GPUColorTargetDescription colour{};
        colour.format = format;
        colour.blend_state.enable_blend = true;
        colour.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        colour.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colour.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colour.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colour.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colour.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vertexShader;
        info.fragment_shader = pixelShader;
        info.vertex_input_state.vertex_buffer_descriptions = &buffer;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = attributes.data();
        info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(attributes.size());
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        info.target_info.color_target_descriptions = &colour;
        info.target_info.num_color_targets = 1;
        pipeline = sdl_.SDL_CreateGPUGraphicsPipeline(device_, &info);
    }
    for (SDL_GPUShader *const shader : {vertexShader, pixelShader}) {
        if (shader != nullptr) {
            sdl_.SDL_ReleaseGPUShader(device_, shader);  // the pipeline keeps what it needs of them
        }
    }
    return pipeline;
}

// Each of Dear ImGui's commands: its part of the triangles, cut to its rectangle, with its texture.
void MenuDrawing::render(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const ImDrawData &data,
                         const MenuTarget &target) {
    const auto pipeline = std::ranges::find(pipelines_, target.format, &Pipeline::format);
    const SDL_GPUViewport viewport{
        .x = target.x, .y = target.y, .w = target.width, .h = target.height, .min_depth = 0.0f, .max_depth = 1.0f};
    const ImVec2 origin = data.DisplayPos;
    const ImVec2 size = data.DisplaySize;
    if (pipeline == pipelines_.end() || size.x <= 0.0f || size.y <= 0.0f || data.TotalIdxCount == 0) {
        return;
    }
    const Transform transform{.scale = {2.0f / size.x, -2.0f / size.y},
                              .translate = {-1.0f - origin.x * 2.0f / size.x, 1.0f + origin.y * 2.0f / size.y}};
    sdl_.SDL_BindGPUGraphicsPipeline(pass, pipeline->pipeline);
    sdl_.SDL_SetGPUViewport(pass, &viewport);
    const SDL_GPUBufferBinding vertexBinding{.buffer = vertices_, .offset = 0};
    const SDL_GPUBufferBinding indexBinding{.buffer = indices_, .offset = 0};
    sdl_.SDL_BindGPUVertexBuffers(pass, 0, &vertexBinding, 1);
    sdl_.SDL_BindGPUIndexBuffer(
        pass, &indexBinding, sizeof(ImDrawIdx) == 2 ? SDL_GPU_INDEXELEMENTSIZE_16BIT : SDL_GPU_INDEXELEMENTSIZE_32BIT);
    sdl_.SDL_PushGPUVertexUniformData(commands, 0, &transform, sizeof transform);
    const float across = target.width / size.x;  // the target's pixels for each of the menu's
    const float down = target.height / size.y;
    Uint32 listIndices = 0;
    Sint32 listVertices = 0;
    for (const ImDrawList *list : data.CmdLists) {
        for (const ImDrawCmd &command : list->CmdBuffer) {
            const float left = std::clamp(command.ClipRect.x - origin.x, 0.0f, size.x);
            const float top = std::clamp(command.ClipRect.y - origin.y, 0.0f, size.y);
            const float right = std::clamp(command.ClipRect.z - origin.x, 0.0f, size.x);
            const float bottom = std::clamp(command.ClipRect.w - origin.y, 0.0f, size.y);
            if (command.UserCallback != nullptr || right <= left || bottom <= top || command.ElemCount == 0) {
                continue;
            }
            // In the target's pixels: the same as the menu's but where a picture made for the headset is drawn on
            // the monitor, at another size.
            const SDL_Rect scissor{.x = static_cast<int>(target.x + left * across),
                                   .y = static_cast<int>(target.y + top * down),
                                   .w = static_cast<int>((right - left) * across),
                                   .h = static_cast<int>((bottom - top) * down)};
            const SDL_GPUTextureSamplerBinding texture{.texture = textureOf(command.GetTexID()), .sampler = sampler_};
            sdl_.SDL_SetGPUScissor(pass, &scissor);
            sdl_.SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);
            sdl_.SDL_DrawGPUIndexedPrimitives(pass, command.ElemCount, 1, listIndices + command.IdxOffset,
                                              listVertices + static_cast<Sint32>(command.VtxOffset), 0);
        }
        listIndices += static_cast<Uint32>(list->IdxBuffer.Size);
        listVertices += list->VtxBuffer.Size;
    }
}

// Logged once; the game goes on, without the menu.
void MenuDrawing::turnOff(const char *why) {
    log::info("{}: it cannot be drawn: {}: {}", name_, why, sdl_.SDL_GetError());
    off_ = true;
}

}  // namespace dtvr::menu
