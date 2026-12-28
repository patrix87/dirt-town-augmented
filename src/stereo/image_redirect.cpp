// image_redirect.cpp - the hooks on the game's SDL calls that name a texture, and the image they put in its place.
#include "stereo/image_redirect.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <span>
#include <windows.h>

namespace dtvr::stereo {
namespace {

// The most textures SDL takes in one call, from its SDL_sysgpu.h: samplers of a stage, storage textures of a stage,
// colour targets of a pass, textures a compute pass writes.
constexpr std::size_t kMostSamplers = 16;
constexpr std::size_t kMostStorageTextures = 8;
constexpr std::size_t kMostTargets = 4;
constexpr std::size_t kMostComputeTargets = 8;

struct Redirect {
    SdlTable sdl;  // as it was before these hooks

    // Written by the render thread, read by every thread that calls SDL.
    std::atomic<bool> on = false;  // else nothing is replaced
    std::atomic<const SDL_GPUTexture *> from = nullptr;
    std::atomic<SDL_GPUTexture *> into = nullptr;
    std::atomic<ImageStandIns *> standIns = nullptr;  // in the place of the two above, when set
    std::atomic<ImageStandIns *> shadows = nullptr;   // beside them, for the game's shadow maps
    std::atomic<DWORD> thread = 0;                    // the one whose calls are changed
};

Redirect &state() {
    // Never destroyed: the game may call its table until the process is gone.
    static Redirect *const instance = std::make_unique<Redirect>().release();
    return *instance;
}

// Whether this call's textures are to be looked at. Any thread, in every call of the game that names a texture: one
// read and one comparison while nothing is replaced, which is always but while the eye drawn first or the Streamer
// View is drawn, or, with Sharper Shadows, a picture.
bool isOn() {
    const Redirect &redirect = state();
    return redirect.on.load(std::memory_order_relaxed) &&
           GetCurrentThreadId() == redirect.thread.load(std::memory_order_relaxed);
}

// Only where isOn(), as all below.
ImageStandIns *standIns() {
    return state().standIns.load(std::memory_order_relaxed);
}

ImageStandIns *shadows() {
    return state().shadows.load(std::memory_order_relaxed);
}

// On the render thread, after what is replaced has changed.
void settleOn() {
    Redirect &redirect = state();
    redirect.thread = GetCurrentThreadId();
    redirect.on = redirect.standIns != nullptr || redirect.shadows != nullptr ||
                  (redirect.from != nullptr && redirect.into != nullptr);
}

// The one image that is replaced. Of several, what the call is about says how: passBegins, read or moved.
void replaceOne(SDL_GPUTexture *&texture) {
    const Redirect &redirect = state();
    if (texture != nullptr && texture == redirect.from.load(std::memory_order_relaxed)) {
        texture = redirect.into.load(std::memory_order_relaxed);
    }
}

// What a shader reads.
void replaceRead(SDL_GPUTexture *&texture) {
    if (ImageStandIns *const maps = shadows(); maps != nullptr && texture != nullptr) {
        texture = maps->read(texture);
    }
    if (ImageStandIns *const several = standIns(); several != nullptr) {
        texture = texture != nullptr ? several->read(texture) : nullptr;
        return;
    }
    replaceOne(texture);
}

// What the game copies, blits, uploads, downloads or computes with.
void replaceMoved(SDL_GPUTexture *&texture) {
    if (ImageStandIns *const maps = shadows(); maps != nullptr) {
        maps->moved(texture);
    }
    if (ImageStandIns *const several = standIns(); several != nullptr) {
        several->moved(texture);
        return;
    }
    replaceOne(texture);
}

// Makes the call with the game's list of textures, or with a copy that has the mod's image in the place of the
// game's. The copy is only made while an image is replaced. A list longer than SDL takes is left as it is: SDL
// refuses it.
template <std::size_t kMost, class Item, class Change, class Call>
auto withReplaced(const Item *items, Uint32 count, Change change, Call call) {
    if (items == nullptr || count > kMost || !isOn()) {
        return call(items);
    }
    std::array<Item, kMost> copy{};
    const std::span<Item> changed = std::span(copy).first(count);
    std::copy_n(items, count, changed.begin());
    std::ranges::for_each(changed, change);
    return call(copy.data());
}

// One structure of a call that names a texture.
template <class Item>
Item replaced(const Item &item) {
    Item copy = item;
    if (isOn()) {
        replaceMoved(copy.texture);
    }
    return copy;
}

void replaceSampled(SDL_GPUTextureSamplerBinding &binding) {
    replaceRead(binding.texture);
}

void replaceWritten(SDL_GPUStorageTextureReadWriteBinding &binding) {
    replaceMoved(binding.texture);
}

SDL_GPURenderPass *SDLCALL beginRenderPass(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets,
                                           Uint32 count, const SDL_GPUDepthStencilTargetInfo *depth) {
    if (count > kMostTargets || (targets == nullptr && count != 0) || !isOn()) {
        return state().sdl.SDL_BeginGPURenderPass(commands, targets, count, depth);
    }
    std::array<SDL_GPUColorTargetInfo, kMostTargets> copy{};
    const std::span<SDL_GPUColorTargetInfo> colours = std::span(copy).first(count);
    std::copy_n(targets, count, colours.begin());
    SDL_GPUDepthStencilTargetInfo depthCopy = depth != nullptr ? *depth : SDL_GPUDepthStencilTargetInfo{};
    if (ImageStandIns *const maps = shadows(); maps != nullptr) {
        maps->passBegins(colours, depth != nullptr ? &depthCopy : nullptr);
    }
    if (ImageStandIns *const several = standIns(); several != nullptr) {
        several->passBegins(colours, depth != nullptr ? &depthCopy : nullptr);
    } else {
        for (SDL_GPUColorTargetInfo &target : colours) {
            replaceOne(target.texture);
            replaceOne(target.resolve_texture);
        }
        replaceOne(depthCopy.texture);
    }
    return state().sdl.SDL_BeginGPURenderPass(commands, count != 0 ? copy.data() : targets, count,
                                              depth != nullptr ? &depthCopy : nullptr);
}

// The part of a pass's images the game draws into, which it names in its own pixels.
template <class Area, void (SDLCALL *SdlTable::*kFunction)(SDL_GPURenderPass *, const Area *)>
void SDLCALL setArea(SDL_GPURenderPass *pass, const Area *area) {
    const auto function = state().sdl.*kFunction;
    const bool looked = area != nullptr && isOn();
    const ImageStandIns *const several = looked ? standIns() : nullptr;
    const ImageStandIns *const maps = looked ? shadows() : nullptr;
    if (several == nullptr && maps == nullptr) {
        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
        function(pass, area);
        return;
    }
    Area scaled = *area;
    // Each leaves a pass that does not draw into its images as it is.
    if (maps != nullptr) {
        maps->scale(scaled);
    }
    if (several != nullptr) {
        several->scale(scaled);
    }
    function(pass, &scaled);
}

SDL_GPUComputePass *SDLCALL beginComputePass(SDL_GPUCommandBuffer *commands,
                                             const SDL_GPUStorageTextureReadWriteBinding *textures, Uint32 count,
                                             const SDL_GPUStorageBufferReadWriteBinding *buffers, Uint32 bufferCount) {
    return withReplaced<kMostComputeTargets>(
        textures, count, replaceWritten, [&](const SDL_GPUStorageTextureReadWriteBinding *written) {
            return state().sdl.SDL_BeginGPUComputePass(commands, written, count, buffers, bufferCount);
        });
}

// The calls that bind sampled textures, for the vertex, pixel and compute shaders.
template <class Pass,
          void (SDLCALL *SdlTable::*kFunction)(Pass *, Uint32, const SDL_GPUTextureSamplerBinding *, Uint32)>
void SDLCALL bindSamplers(Pass *pass, Uint32 first, const SDL_GPUTextureSamplerBinding *bindings, Uint32 count) {
    withReplaced<kMostSamplers>(bindings, count, replaceSampled, [&](const SDL_GPUTextureSamplerBinding *sampled) {
        const auto function = state().sdl.*kFunction;
        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
        function(pass, first, sampled, count);
    });
}

// The calls that bind textures a shader reads without a sampler.
template <class Pass, void (SDLCALL *SdlTable::*kFunction)(Pass *, Uint32, SDL_GPUTexture *const *, Uint32)>
void SDLCALL bindStorageTextures(Pass *pass, Uint32 first, SDL_GPUTexture *const *textures, Uint32 count) {
    withReplaced<kMostStorageTextures>(textures, count, replaceRead, [&](SDL_GPUTexture *const *read) {
        const auto function = state().sdl.*kFunction;
        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
        function(pass, first, read, count);
    });
}

void SDLCALL blit(SDL_GPUCommandBuffer *commands, const SDL_GPUBlitInfo *info) {
    if (info == nullptr || !isOn()) {
        state().sdl.SDL_BlitGPUTexture(commands, info);
        return;
    }
    SDL_GPUBlitInfo copy = *info;
    replaceMoved(copy.source.texture);
    replaceMoved(copy.destination.texture);
    state().sdl.SDL_BlitGPUTexture(commands, &copy);
}

void SDLCALL copyTexture(SDL_GPUCopyPass *pass, const SDL_GPUTextureLocation *from, const SDL_GPUTextureLocation *into,
                         Uint32 width, Uint32 height, Uint32 depth, bool cycle) {
    if (from == nullptr || into == nullptr) {
        state().sdl.SDL_CopyGPUTextureToTexture(pass, from, into, width, height, depth, cycle);
        return;
    }
    const SDL_GPUTextureLocation fromCopy = replaced(*from);
    const SDL_GPUTextureLocation intoCopy = replaced(*into);
    state().sdl.SDL_CopyGPUTextureToTexture(pass, &fromCopy, &intoCopy, width, height, depth, cycle);
}

void SDLCALL upload(SDL_GPUCopyPass *pass, const SDL_GPUTextureTransferInfo *from, const SDL_GPUTextureRegion *into,
                    bool cycle) {
    if (into == nullptr) {
        state().sdl.SDL_UploadToGPUTexture(pass, from, nullptr, cycle);
        return;
    }
    const SDL_GPUTextureRegion copy = replaced(*into);
    state().sdl.SDL_UploadToGPUTexture(pass, from, &copy, cycle);
}

void SDLCALL download(SDL_GPUCopyPass *pass, const SDL_GPUTextureRegion *from, const SDL_GPUTextureTransferInfo *into) {
    if (from == nullptr) {
        state().sdl.SDL_DownloadFromGPUTexture(pass, nullptr, into);
        return;
    }
    const SDL_GPUTextureRegion copy = replaced(*from);
    state().sdl.SDL_DownloadFromGPUTexture(pass, &copy, into);
}

void SDLCALL generateMipmaps(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *texture) {
    if (isOn()) {
        replaceMoved(texture);
    }
    state().sdl.SDL_GenerateMipmapsForGPUTexture(commands, texture);
}

}  // namespace

void installImageRedirect(SdlTable &game) {
    state().sdl = game;
    game.SDL_BeginGPURenderPass = &beginRenderPass;
    game.SDL_SetGPUViewport = &setArea<SDL_GPUViewport, &SdlTable::SDL_SetGPUViewport>;
    game.SDL_SetGPUScissor = &setArea<SDL_Rect, &SdlTable::SDL_SetGPUScissor>;
    game.SDL_BeginGPUComputePass = &beginComputePass;
    game.SDL_BindGPUVertexSamplers = &bindSamplers<SDL_GPURenderPass, &SdlTable::SDL_BindGPUVertexSamplers>;
    game.SDL_BindGPUFragmentSamplers = &bindSamplers<SDL_GPURenderPass, &SdlTable::SDL_BindGPUFragmentSamplers>;
    game.SDL_BindGPUComputeSamplers = &bindSamplers<SDL_GPUComputePass, &SdlTable::SDL_BindGPUComputeSamplers>;
    game.SDL_BindGPUVertexStorageTextures =
        &bindStorageTextures<SDL_GPURenderPass, &SdlTable::SDL_BindGPUVertexStorageTextures>;
    game.SDL_BindGPUFragmentStorageTextures =
        &bindStorageTextures<SDL_GPURenderPass, &SdlTable::SDL_BindGPUFragmentStorageTextures>;
    game.SDL_BindGPUComputeStorageTextures =
        &bindStorageTextures<SDL_GPUComputePass, &SdlTable::SDL_BindGPUComputeStorageTextures>;
    game.SDL_BlitGPUTexture = &blit;
    game.SDL_CopyGPUTextureToTexture = &copyTexture;
    game.SDL_UploadToGPUTexture = &upload;
    game.SDL_DownloadFromGPUTexture = &download;
    game.SDL_GenerateMipmapsForGPUTexture = &generateMipmaps;
}

void redirectImage(const SDL_GPUTexture *from, SDL_GPUTexture *into) {
    Redirect &redirect = state();
    redirect.into = into;
    redirect.from = from;
    redirect.standIns = nullptr;
    settleOn();
}

void redirectImages(ImageStandIns &standIns) {
    state().standIns = &standIns;
    settleOn();
}

void endImageRedirect() {
    Redirect &redirect = state();
    redirect.standIns = nullptr;
    redirect.from = nullptr;
    settleOn();
}

void redirectShadows(ImageStandIns &standIns) {
    state().shadows = &standIns;
    settleOn();
}

void endShadowRedirect() {
    state().shadows = nullptr;
    settleOn();
}

}  // namespace dtvr::stereo
