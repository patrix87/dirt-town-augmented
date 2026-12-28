// window_message.cpp - one pipeline and one sampler of the mod's own, and the pass that puts the message on the window.
#include "ui/window_message.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <utility>
#include "mod/log.h"
#include "ui/window_message_shaders.h"

namespace dtvr::ui {
namespace {

constexpr Uint32 kCorners = 3;  // of the one triangle

SDL_GPUShaderCreateInfo shaderInfo(std::span<const std::uint8_t> code, const char *entry, SDL_GPUShaderStage stage,
                                   Uint32 samplers) {
    return {.code_size = code.size(),
            .code = code.data(),
            .entrypoint = entry,
            .format = SDL_GPU_SHADERFORMAT_DXIL,
            .stage = stage,
            .num_samplers = samplers,
            .num_storage_textures = 0,
            .num_storage_buffers = 0,
            .num_uniform_buffers = 0,
            .props = 0};
}

}  // namespace

void WindowMessage::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void WindowMessage::stop() {
    if (device_ == nullptr) {
        return;
    }
    releasePipeline();
    if (sampler_ != nullptr) {
        sdl_.SDL_ReleaseGPUSampler(device_, sampler_);
        sampler_ = nullptr;
    }
    commands_ = nullptr;
    image_ = nullptr;
    device_ = nullptr;
}

void WindowMessage::windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image,
                                   Uint32 width, Uint32 height) {
    commands_ = commands;
    window_ = window;
    image_ = width != 0 && height != 0 ? image : nullptr;
    width_ = width;
    height_ = height;
}

void WindowMessage::draw(SDL_GPUCommandBuffer *commands, std::span<const Shown> messages) {
    SDL_GPUTexture *const image = std::exchange(image_, nullptr);  // once a frame
    const bool any = std::ranges::any_of(messages, [](const Shown &message) { return message.picture != nullptr; });
    if (!any || image == nullptr || device_ == nullptr || off_ ||
        !prepare(sdl_.SDL_GetGPUSwapchainTextureFormat(device_, window_))) {
        return;
    }
    SDL_GPUColorTargetInfo target{};
    target.texture = image;
    target.load_op = SDL_GPU_LOADOP_LOAD;  // over what the game drew
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = sdl_.SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    if (pass == nullptr) {
        turnOff("no pass for it");
        return;
    }
    sdl_.SDL_BindGPUGraphicsPipeline(pass, pipeline_);
    for (const auto &[picture, place] : messages) {
        if (picture == nullptr) {
            continue;
        }
        const SDL_GPUViewport viewport{.x = static_cast<float>(place.x),
                                       .y = static_cast<float>(place.y),
                                       .w = static_cast<float>(place.width),
                                       .h = static_cast<float>(place.height),
                                       .min_depth = 0.0f,
                                       .max_depth = 1.0f};
        const std::array<SDL_GPUTextureSamplerBinding, 1> textures{{{.texture = picture, .sampler = sampler_}}};
        sdl_.SDL_SetGPUViewport(pass, &viewport);
        sdl_.SDL_BindGPUFragmentSamplers(pass, 0, textures.data(), static_cast<Uint32>(textures.size()));
        sdl_.SDL_DrawGPUPrimitives(pass, kCorners, 1, 0, 0);
    }
    sdl_.SDL_EndGPURenderPass(pass);
}

// The sampler once; the pipeline once for each format of window, which SDL keeps for the window's life.
bool WindowMessage::prepare(SDL_GPUTextureFormat format) {
    if (format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return false;  // the window is gone: nothing to draw on, and nothing wrong with the mod's part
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
            turnOff("no sampler for it");
            return false;
        }
    }
    if (pipeline_ != nullptr && format_ == format) {
        return true;
    }
    if (!createPipeline(format)) {
        turnOff("no shaders or pipeline for it");
        return false;
    }
    return true;
}

// One triangle over the viewport, the picture mixed over the window by its alpha, as it is premultiplied.
bool WindowMessage::createPipeline(SDL_GPUTextureFormat format) {
    releasePipeline();
    if ((sdl_.SDL_GetGPUShaderFormats(device_) & SDL_GPU_SHADERFORMAT_DXIL) == 0) {
        return false;
    }
    const SDL_GPUShaderCreateInfo vertexInfo =
        shaderInfo(messageVertexShader(), "vertexMain", SDL_GPU_SHADERSTAGE_VERTEX, 0);
    const SDL_GPUShaderCreateInfo pixelInfo =
        shaderInfo(messagePixelShader(), "pixelMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    SDL_GPUShader *const vertexShader = sdl_.SDL_CreateGPUShader(device_, &vertexInfo);
    SDL_GPUShader *const pixelShader = sdl_.SDL_CreateGPUShader(device_, &pixelInfo);
    if (vertexShader != nullptr && pixelShader != nullptr) {
        SDL_GPUColorTargetDescription colour{};
        colour.format = format;
        colour.blend_state.enable_blend = true;
        colour.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colour.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colour.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colour.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colour.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colour.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vertexShader;
        info.fragment_shader = pixelShader;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        info.target_info.color_target_descriptions = &colour;
        info.target_info.num_color_targets = 1;
        pipeline_ = sdl_.SDL_CreateGPUGraphicsPipeline(device_, &info);
    }
    // The pipeline keeps what it needs of them.
    for (SDL_GPUShader *const shader : {vertexShader, pixelShader}) {
        if (shader != nullptr) {
            sdl_.SDL_ReleaseGPUShader(device_, shader);
        }
    }
    format_ = format;
    if (pipeline_ != nullptr) {
        log::info("window: the mod's messages are drawn on the window, format {}", static_cast<int>(format));
    }
    return pipeline_ != nullptr;
}

void WindowMessage::releasePipeline() {
    if (pipeline_ != nullptr) {
        sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, pipeline_);
        pipeline_ = nullptr;
    }
}

// Logged once; the game goes on, its window without the mod's messages.
void WindowMessage::turnOff(const char *why) {
    log::info("window: no messages on the window: {}: {}", why, sdl_.SDL_GetError());
    off_ = true;
}

}  // namespace dtvr::ui
