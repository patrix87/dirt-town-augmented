// render_hook.cpp - sending the calls of the game's renderer and its resize function to the stereo view.
#include "stereo/render_hook.h"
#include <intrin.h>
#include <windows.h>
#include <MinHook.h>
#include "mod/log.h"
#include "stereo/stereo_view.h"

namespace dtvr::stereo {
namespace {

struct RenderHook {
    RenderFunction original = nullptr;
    ResizeFunction originalResize = nullptr;
    StereoView *view = nullptr;
    DWORD thread = 0;
};

RenderHook &hook() {
    static RenderHook instance;
    return instance;
}

void render(void *renderer, void *commands, void *world, const GameCamera *camera, float time, void *postCommands) {
    const RenderHook &current = hook();
    if (current.original == nullptr || current.view == nullptr) {
        return;  // cannot be: both are set before the hook is on
    }
    if (camera == nullptr || GetCurrentThreadId() != current.thread) {
        current.original(renderer, commands, world, camera, time, postCommands);
        return;
    }
    current.view->render(current.original,
                         {renderer, commands, world, camera, time, postCommands, _AddressOfReturnAddress()},
                         _ReturnAddress());
}

void resize(void *renderer, std::uint32_t width, std::uint32_t height, float scale) {
    const RenderHook &current = hook();
    if (current.originalResize == nullptr || current.view == nullptr) {
        return;  // cannot be: both are set before the hook is on
    }
    const SceneSize size = GetCurrentThreadId() == current.thread
                               ? current.view->sceneSize(renderer, {width, height, scale})
                               : SceneSize{width, height, scale};
    current.originalResize(renderer, size.width, size.height, size.scale);
}

// Puts replacement in the place of the game's function; original is what to call for it. False when it could not.
template <class Function>
bool put(void *function, Function replacement, Function &original) {
    void *trampoline = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(replacement), &trampoline);
    if (status == MH_OK) {
        original = reinterpret_cast<Function>(trampoline);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        log::info("stereo: a game function could not be hooked ({})", MH_StatusToString(status));
    }
    return status == MH_OK;
}

}  // namespace

bool hookRenderer(void *renderer, StereoView &view) {
    RenderHook &current = hook();
    current.view = &view;
    current.thread = GetCurrentThreadId();
    return put(renderer, &render, current.original);
}

bool hookResize(void *function) {
    return put(function, &resize, hook().originalResize);
}

}  // namespace dtvr::stereo
