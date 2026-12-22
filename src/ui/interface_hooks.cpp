// interface_hooks.cpp - each call goes to SDL as the game made it, and once more into the mirror's own pass.
#include "ui/interface_hooks.h"
#include <memory>
#include <span>

namespace dtvr::ui {
namespace {

struct HookState {
    SdlTable sdl;  // as it was before these hooks
    InterfaceMirror *mirror = nullptr;
};

HookState &state() {
    // Never destroyed: the game may call its table until the process is gone.
    static HookState *const instance = std::make_unique<HookState>().release();
    return *instance;
}

bool SDLCALL acquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                              Uint32 *width, Uint32 *height) {
    const bool result = state().sdl.SDL_AcquireGPUSwapchainTexture(commands, window, texture, width, height);
    state().mirror->windowAcquired(commands, window, result && texture != nullptr ? *texture : nullptr);
    return result;
}

bool SDLCALL waitAndAcquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                                     Uint32 *width, Uint32 *height) {
    const bool result = state().sdl.SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, texture, width, height);
    state().mirror->windowAcquired(commands, window, result && texture != nullptr ? *texture : nullptr);
    return result;
}

// The mirror's own work after a call of the game, counted for the debug setting's timing.
template <class Work>
void repeated(Work work) {
    const HookTime time(state().mirror->clock(), Hook::panels);
    work(*state().mirror);
}

bool SDLCALL submit(SDL_GPUCommandBuffer *commands) {
    const bool result = state().sdl.SDL_SubmitGPUCommandBuffer(commands);
    repeated([commands](InterfaceMirror &mirror) { mirror.submitted(commands); });
    return result;
}

SDL_GPUFence *SDLCALL submitWithFence(SDL_GPUCommandBuffer *commands) {
    SDL_GPUFence *fence = state().sdl.SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    repeated([commands](InterfaceMirror &mirror) { mirror.submitted(commands); });
    return fence;
}

SDL_GPURenderPass *SDLCALL beginRenderPass(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets,
                                           Uint32 count, const SDL_GPUDepthStencilTargetInfo *depth) {
    SDL_GPURenderPass *pass = state().sdl.SDL_BeginGPURenderPass(commands, targets, count, depth);
    repeated([&](InterfaceMirror &mirror) {
        mirror.passStarted(pass, std::span(targets, targets != nullptr ? count : 0), depth != nullptr);
    });
    return pass;
}

void SDLCALL endRenderPass(SDL_GPURenderPass *pass) {
    repeated([pass](InterfaceMirror &mirror) { mirror.passEnded(pass); });
    state().sdl.SDL_EndGPURenderPass(pass);
}

void SDLCALL pushVertexData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    state().sdl.SDL_PushGPUVertexUniformData(commands, slot, data, length);
    repeated([&](const InterfaceMirror &mirror) {
        if (SDL_GPUCommandBuffer *copy = mirror.copyOf(commands); copy != nullptr) {
            state().sdl.SDL_PushGPUVertexUniformData(copy, slot, data, length);
        }
    });
}

// The hook on a function that does something in a render pass: kFunction is its place in the table.
template <auto kFunction>
struct Repeated;

template <class... Arguments, void (SDLCALL *SdlTable::*kFunction)(SDL_GPURenderPass *, Arguments...)>
struct Repeated<kFunction> {
    static void SDLCALL call(SDL_GPURenderPass *pass, Arguments... arguments) {
        const auto function = state().sdl.*kFunction;
        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): the table is filled before anything calls this hook
        function(pass, arguments...);
        const HookTime time(state().mirror->clock(), Hook::panels);
        if (SDL_GPURenderPass *copy = state().mirror->copyOf(pass); copy != nullptr) {
            function(copy, arguments...);
        }
    }
};

}  // namespace

void installInterfaceHooks(SdlTable &game, InterfaceMirror &mirror) {
    state() = {.sdl = game, .mirror = &mirror};
    game.SDL_AcquireGPUSwapchainTexture = &acquireSwapchain;
    game.SDL_WaitAndAcquireGPUSwapchainTexture = &waitAndAcquireSwapchain;
    game.SDL_SubmitGPUCommandBuffer = &submit;
    game.SDL_SubmitGPUCommandBufferAndAcquireFence = &submitWithFence;
    game.SDL_BeginGPURenderPass = &beginRenderPass;
    game.SDL_EndGPURenderPass = &endRenderPass;
    game.SDL_PushGPUVertexUniformData = &pushVertexData;
    // All that Dear ImGui does in a pass. Draws without an index buffer are not its own, but for example the scene
    // being put on the window.
    game.SDL_BindGPUGraphicsPipeline = &Repeated<&SdlTable::SDL_BindGPUGraphicsPipeline>::call;
    game.SDL_BindGPUVertexBuffers = &Repeated<&SdlTable::SDL_BindGPUVertexBuffers>::call;
    game.SDL_BindGPUIndexBuffer = &Repeated<&SdlTable::SDL_BindGPUIndexBuffer>::call;
    game.SDL_BindGPUFragmentSamplers = &Repeated<&SdlTable::SDL_BindGPUFragmentSamplers>::call;
    game.SDL_SetGPUViewport = &Repeated<&SdlTable::SDL_SetGPUViewport>::call;
    game.SDL_SetGPUScissor = &Repeated<&SdlTable::SDL_SetGPUScissor>::call;
    game.SDL_DrawGPUIndexedPrimitives = &Repeated<&SdlTable::SDL_DrawGPUIndexedPrimitives>::call;
}

}  // namespace dtvr::ui
