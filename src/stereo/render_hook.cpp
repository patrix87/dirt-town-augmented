// render_hook.cpp - sending the calls of the game's renderer to the stereo view.
#include "stereo/render_hook.h"
#include <windows.h>
#include <MinHook.h>
#include "mod/log.h"
#include "stereo/stereo_view.h"

namespace dtvr::stereo {
namespace {

struct RenderHook {
    RenderFunction original = nullptr;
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
    current.view->render(current.original, {renderer, commands, world, camera, time, postCommands});
}

}  // namespace

bool hookRenderer(void *renderer, StereoView &view) {
    RenderHook &current = hook();
    current.view = &view;
    current.thread = GetCurrentThreadId();
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(renderer, reinterpret_cast<void *>(&render), &original);
    if (status == MH_OK) {
        current.original = reinterpret_cast<RenderFunction>(original);
        status = MH_EnableHook(renderer);
    }
    if (status != MH_OK) {
        log::info("stereo: the game's renderer could not be hooked ({})", MH_StatusToString(status));
        return false;
    }
    return true;
}

}  // namespace dtvr::stereo
