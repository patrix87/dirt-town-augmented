// missing_texture.cpp - the hook on the binding of a pixel shader's textures, and the empty texture.
#include "mod/missing_texture.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <iterator>
#include <memory>
#include <span>
#include "mod/log.h"

namespace dtvr {
namespace {

using Binding = SDL_GPUTextureSamplerBinding;

constexpr std::size_t kMostSamplers = 16;  // of a stage, from SDL's SDL_sysgpu.h

struct GuardState {
    SdlTable sdl;  // without any hooks
    std::string (*played)() = nullptr;
    std::atomic<SDL_GPUTexture *> empty = nullptr;
    std::atomic<bool> told = false;
};

GuardState &state() {
    // Never destroyed: the game may call its table until the process is gone.
    static GuardState *const instance = std::make_unique<GuardState>().release();
    return *instance;
}

// Once a session: a menu may draw so in each of its frames.
void tell(std::size_t slot, bool replaced) {
    GuardState &guard = state();
    if (guard.told.exchange(true)) {
        return;
    }
    log::info("missing texture: the game drew with a texture that does not exist (pixel shader slot {}, {}); {}. It "
              "is told once, however often it happens",
              slot, guard.played(),
              replaced ? "the mod put an empty one in its place" : "the mod has no empty one and left the call out");
}

// The rare way: at least one texture is missing.
void bindWithEmpty(SDL_GPURenderPass *pass, Uint32 first, std::span<const Binding> bindings) {
    SDL_GPUTexture *const empty = state().empty.load();
    const bool replaces = empty != nullptr && bindings.size() <= kMostSamplers;
    const auto missing = std::ranges::find_if(bindings, [](const Binding &bound) { return bound.texture == nullptr; });
    tell(first + static_cast<std::size_t>(std::distance(bindings.begin(), missing)), replaces);
    if (!replaces) {
        return;
    }
    std::array<Binding, kMostSamplers> copy{};
    const std::span<Binding> filled = std::span(copy).first(bindings.size());
    std::ranges::copy(bindings, filled.begin());
    for (Binding &bound : filled) {
        bound.texture = bound.texture != nullptr ? bound.texture : empty;
    }
    state().sdl.SDL_BindGPUFragmentSamplers(pass, first, filled.data(), static_cast<Uint32>(filled.size()));
}

void SDLCALL bindFragmentSamplers(SDL_GPURenderPass *pass, Uint32 first, const Binding *bindings, Uint32 count) {
    const std::span<const Binding> given(bindings, bindings != nullptr ? count : 0);
    if (std::ranges::any_of(given, [](const Binding &bound) { return bound.texture == nullptr; })) {
        bindWithEmpty(pass, first, given);
        return;
    }
    state().sdl.SDL_BindGPUFragmentSamplers(pass, first, bindings, count);
}

// What a new texture holds is not defined: a pass that only clears it needs no upload.
bool cleared(SDL_GPUDevice *device, SDL_GPUTexture *texture) {
    const SdlTable &sdl = state().sdl;
    SDL_GPUCommandBuffer *const commands = sdl.SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr) {
        return false;
    }
    SDL_GPUColorTargetInfo target{};  // clear_color: transparent black
    target.texture = texture;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = sdl.SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    if (pass == nullptr) {
        sdl.SDL_CancelGPUCommandBuffer(commands);
        return false;
    }
    sdl.SDL_EndGPURenderPass(pass);
    return sdl.SDL_SubmitGPUCommandBuffer(commands);
}

}  // namespace

void installMissingTextureGuard(SdlTable &game, std::string (*played)()) {
    GuardState &guard = state();
    guard.sdl = game;
    guard.played = played;
    game.SDL_BindGPUFragmentSamplers = &bindFragmentSamplers;
}

void makeEmptyTexture(SDL_GPUDevice *device) {
    const SdlTable &sdl = state().sdl;
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    info.width = 1;
    info.height = 1;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    SDL_GPUTexture *const texture = sdl.SDL_CreateGPUTexture(device, &info);
    if (texture == nullptr || !cleared(device, texture)) {
        log::info("missing texture: no empty texture ({}); a call of the game's without a texture is left out",
                  sdl.SDL_GetError());
        sdl.SDL_ReleaseGPUTexture(device, texture);
        return;
    }
    state().empty = texture;
}

void releaseEmptyTexture(SDL_GPUDevice *device) {
    state().sdl.SDL_ReleaseGPUTexture(device, state().empty.exchange(nullptr));
}

}  // namespace dtvr
