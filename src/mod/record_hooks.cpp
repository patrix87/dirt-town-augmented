// record_hooks.cpp - the game's calls inside its renderer that only the census of a run needs, told to the stereo view.
#include "mod/record_hooks.h"
#include <atomic>
#include <memory>
#include <span>
#include "stereo/run_census.h"
#include "stereo/stereo_view.h"

namespace dtvr {
namespace {

struct RecordState {
    SdlTable *game = nullptr;  // the game's own table
    SdlTable next;             // what it had for these calls: the mod's lower hooks, then SDL
    stereo::StereoView *(*view)() = nullptr;
    std::atomic<bool> installed = false;
};

RecordState &state() {
    // Never destroyed: the game may call its table until the process is gone.
    static RecordState *const instance = std::make_unique<RecordState>().release();
    return *instance;
}

// The census of the run now, on the render thread while it counts; else nullptr.
stereo::RunCensus *census() {
    stereo::StereoView *const view = state().view != nullptr ? state().view() : nullptr;
    return view != nullptr ? view->census() : nullptr;
}

// While One Run draws both eyes from one run of the renderer: what plays the eye's passes again; else nullptr.
stereo::PassReplay *replay() {
    stereo::StereoView *const view = state().view != nullptr ? state().view() : nullptr;
    return view != nullptr ? view->replay() : nullptr;
}

using SdlTime = stereo::RunCensus::SdlTime;
using Stage = stereo::PassReplay::Stage;

// The pass ends, then in One Run it is played again for the other eye.
void SDLCALL endRenderPass(SDL_GPURenderPass *pass) {
    stereo::RunCensus *const counted = census();
    {
        const SdlTime time(counted);
        state().next.SDL_EndGPURenderPass(pass);
    }
    if (counted != nullptr) {
        counted->passEnded();
    }
    stereo::StereoView *const view = state().view != nullptr ? state().view() : nullptr;
    if (view != nullptr) {
        view->passEnded();
    }
}

void SDLCALL bindPipeline(SDL_GPURenderPass *pass, SDL_GPUGraphicsPipeline *pipeline) {
    if (stereo::PassReplay *const played = replay(); played != nullptr) {
        played->pipeline(pipeline);
    }
    const SdlTime time(census());
    state().next.SDL_BindGPUGraphicsPipeline(pass, pipeline);
}

void SDLCALL bindVertexBuffers(SDL_GPURenderPass *pass, Uint32 first, const SDL_GPUBufferBinding *bindings,
                               Uint32 count) {
    if (stereo::PassReplay *const played = replay(); played != nullptr && bindings != nullptr) {
        played->vertexBuffers(first, std::span(bindings, count));
    }
    const SdlTime time(census());
    state().next.SDL_BindGPUVertexBuffers(pass, first, bindings, count);
}

void SDLCALL setViewport(SDL_GPURenderPass *pass, const SDL_GPUViewport *viewport) {
    if (stereo::PassReplay *const played = replay(); played != nullptr && viewport != nullptr) {
        played->viewport(*viewport);
    }
    const SdlTime time(census());
    state().next.SDL_SetGPUViewport(pass, viewport);
}

void SDLCALL setScissor(SDL_GPURenderPass *pass, const SDL_Rect *scissor) {
    if (stereo::PassReplay *const played = replay(); played != nullptr && scissor != nullptr) {
        played->scissor(*scissor);
    }
    const SdlTime time(census());
    state().next.SDL_SetGPUScissor(pass, scissor);
}

void SDLCALL setBlendConstants(SDL_GPURenderPass *pass, SDL_FColor constants) {
    if (stereo::PassReplay *const played = replay(); played != nullptr) {
        played->blendConstants(constants);
    }
    const SdlTime time(census());
    state().next.SDL_SetGPUBlendConstants(pass, constants);
}

void SDLCALL setStencilReference(SDL_GPURenderPass *pass, Uint8 reference) {
    if (stereo::PassReplay *const played = replay(); played != nullptr) {
        played->stencilReference(reference);
    }
    const SdlTime time(census());
    state().next.SDL_SetGPUStencilReference(pass, reference);
}

// The calls that bind storage buffers, for the vertex and pixel shaders.
template <Stage kStage,
          void (SDLCALL *SdlTable::*kFunction)(SDL_GPURenderPass *, Uint32, SDL_GPUBuffer *const *, Uint32)>
void SDLCALL bindStorageBuffers(SDL_GPURenderPass *pass, Uint32 first, SDL_GPUBuffer *const *buffers, Uint32 count) {
    if (stereo::PassReplay *const played = replay(); played != nullptr && buffers != nullptr) {
        played->storageBuffers(kStage, first, std::span(buffers, count));
    }
    const SdlTime time(census());
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
    (state().next.*kFunction)(pass, first, buffers, count);
}

void SDLCALL bindIndexBuffer(SDL_GPURenderPass *pass, const SDL_GPUBufferBinding *binding,
                             SDL_GPUIndexElementSize size) {
    if (stereo::PassReplay *const played = replay(); played != nullptr && binding != nullptr) {
        played->indexBuffer(*binding, size);
    }
    const SdlTime time(census());
    state().next.SDL_BindGPUIndexBuffer(pass, binding, size);
}

// The calls that bind sampled textures, for the vertex, pixel and compute shaders.
template <class Pass, Stage kStage,
          void (SDLCALL *SdlTable::*kFunction)(Pass *, Uint32, const SDL_GPUTextureSamplerBinding *, Uint32)>
void SDLCALL bindSamplers(Pass *pass, Uint32 first, const SDL_GPUTextureSamplerBinding *bindings, Uint32 count) {
    stereo::RunCensus *const counted = census();
    if (counted != nullptr && bindings != nullptr) {
        counted->read(std::span(bindings, count));
    }
    if (stereo::PassReplay *const played = replay(); played != nullptr && bindings != nullptr) {
        played->samplers(kStage, first, std::span(bindings, count));
    }
    const SdlTime time(counted);
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
    (state().next.*kFunction)(pass, first, bindings, count);
}

// The calls that bind textures a shader reads without a sampler.
template <class Pass, Stage kStage,
          void (SDLCALL *SdlTable::*kFunction)(Pass *, Uint32, SDL_GPUTexture *const *, Uint32)>
void SDLCALL bindStorageTextures(Pass *pass, Uint32 first, SDL_GPUTexture *const *textures, Uint32 count) {
    stereo::RunCensus *const counted = census();
    if (counted != nullptr && textures != nullptr) {
        counted->read(std::span(textures, count));
    }
    if (stereo::PassReplay *const played = replay(); played != nullptr && textures != nullptr) {
        played->storageTextures(kStage, first, std::span(textures, count));
    }
    const SdlTime time(counted);
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
    (state().next.*kFunction)(pass, first, textures, count);
}

SDL_GPUComputePass *SDLCALL beginComputePass(SDL_GPUCommandBuffer *commands,
                                             const SDL_GPUStorageTextureReadWriteBinding *textures, Uint32 count,
                                             const SDL_GPUStorageBufferReadWriteBinding *buffers, Uint32 bufferCount) {
    const auto written =
        textures != nullptr ? std::span(textures, count) : std::span<const SDL_GPUStorageTextureReadWriteBinding>();
    if (stereo::RunCensus *const counted = census(); counted != nullptr) {
        counted->computeBegun(written);
    }
    if (stereo::PassReplay *const played = replay(); played != nullptr) {
        played->computeBegun(written);
    }
    return state().next.SDL_BeginGPUComputePass(commands, textures, count, buffers, bufferCount);
}

void SDLCALL copyTexture(SDL_GPUCopyPass *pass, const SDL_GPUTextureLocation *from, const SDL_GPUTextureLocation *into,
                         Uint32 width, Uint32 height, Uint32 depth, bool cycle) {
    if (stereo::RunCensus *const counted = census(); counted != nullptr && from != nullptr && into != nullptr) {
        counted->copied(from->texture, into->texture);
    }
    if (stereo::PassReplay *const played = replay(); played != nullptr && from != nullptr && into != nullptr) {
        played->copied(pass, {.from = *from, .into = *into, .width = width, .height = height, .depth = depth});
    }
    state().next.SDL_CopyGPUTextureToTexture(pass, from, into, width, height, depth, cycle);
}

void SDLCALL upload(SDL_GPUCopyPass *pass, const SDL_GPUTextureTransferInfo *from, const SDL_GPUTextureRegion *into,
                    bool cycle) {
    if (stereo::RunCensus *const counted = census(); counted != nullptr && into != nullptr) {
        counted->copied(nullptr, into->texture);
    }
    if (stereo::PassReplay *const played = replay(); played != nullptr && into != nullptr) {
        played->uploaded(into->texture);
    }
    state().next.SDL_UploadToGPUTexture(pass, from, into, cycle);
}

void SDLCALL download(SDL_GPUCopyPass *pass, const SDL_GPUTextureRegion *from, const SDL_GPUTextureTransferInfo *into) {
    if (stereo::RunCensus *const counted = census(); counted != nullptr && from != nullptr) {
        counted->copied(from->texture, nullptr);
    }
    state().next.SDL_DownloadFromGPUTexture(pass, from, into);
}

void SDLCALL generateMipmaps(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *texture) {
    if (stereo::RunCensus *const counted = census(); counted != nullptr) {
        counted->mipmapped(texture);
    }
    if (stereo::PassReplay *const played = replay(); played != nullptr) {
        played->mipmapped(texture);
    }
    state().next.SDL_GenerateMipmapsForGPUTexture(commands, texture);
}

}  // namespace

void prepareRecordHooks(SdlTable &game, stereo::StereoView *(*view)()) {
    RecordState &record = state();
    record.game = &game;
    record.next = game;
    record.view = view;
}

void installRecordHooks() {
    RecordState &record = state();
    if (record.game == nullptr || record.installed.exchange(true)) {
        return;
    }
    SdlTable &game = *record.game;
    std::atomic_ref(game.SDL_EndGPURenderPass).store(&endRenderPass);
    std::atomic_ref(game.SDL_BindGPUGraphicsPipeline).store(&bindPipeline);
    std::atomic_ref(game.SDL_BindGPUVertexBuffers).store(&bindVertexBuffers);
    std::atomic_ref(game.SDL_BindGPUIndexBuffer).store(&bindIndexBuffer);
    std::atomic_ref(game.SDL_SetGPUViewport).store(&setViewport);
    std::atomic_ref(game.SDL_SetGPUScissor).store(&setScissor);
    std::atomic_ref(game.SDL_SetGPUBlendConstants).store(&setBlendConstants);
    std::atomic_ref(game.SDL_SetGPUStencilReference).store(&setStencilReference);
    std::atomic_ref(game.SDL_BindGPUVertexStorageBuffers)
        .store(&bindStorageBuffers<Stage::vertex, &SdlTable::SDL_BindGPUVertexStorageBuffers>);
    std::atomic_ref(game.SDL_BindGPUFragmentStorageBuffers)
        .store(&bindStorageBuffers<Stage::fragment, &SdlTable::SDL_BindGPUFragmentStorageBuffers>);
    std::atomic_ref(game.SDL_BindGPUVertexSamplers)
        .store(&bindSamplers<SDL_GPURenderPass, Stage::vertex, &SdlTable::SDL_BindGPUVertexSamplers>);
    std::atomic_ref(game.SDL_BindGPUFragmentSamplers)
        .store(&bindSamplers<SDL_GPURenderPass, Stage::fragment, &SdlTable::SDL_BindGPUFragmentSamplers>);
    std::atomic_ref(game.SDL_BindGPUComputeSamplers)
        .store(&bindSamplers<SDL_GPUComputePass, Stage::compute, &SdlTable::SDL_BindGPUComputeSamplers>);
    std::atomic_ref(game.SDL_BindGPUVertexStorageTextures)
        .store(&bindStorageTextures<SDL_GPURenderPass, Stage::vertex, &SdlTable::SDL_BindGPUVertexStorageTextures>);
    std::atomic_ref(game.SDL_BindGPUFragmentStorageTextures)
        .store(&bindStorageTextures<SDL_GPURenderPass, Stage::fragment, &SdlTable::SDL_BindGPUFragmentStorageTextures>);
    std::atomic_ref(game.SDL_BindGPUComputeStorageTextures)
        .store(&bindStorageTextures<SDL_GPUComputePass, Stage::compute, &SdlTable::SDL_BindGPUComputeStorageTextures>);
    std::atomic_ref(game.SDL_BeginGPUComputePass).store(&beginComputePass);
    std::atomic_ref(game.SDL_CopyGPUTextureToTexture).store(&copyTexture);
    std::atomic_ref(game.SDL_UploadToGPUTexture).store(&upload);
    std::atomic_ref(game.SDL_DownloadFromGPUTexture).store(&download);
    std::atomic_ref(game.SDL_GenerateMipmapsForGPUTexture).store(&generateMipmaps);
}

}  // namespace dtvr
