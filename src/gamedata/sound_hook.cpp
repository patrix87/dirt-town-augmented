// sound_hook.cpp - a MinHook hook on the game's function that updates its sound.
#include "gamedata/sound_hook.h"
#include <cstddef>
#include <optional>
#include <intrin.h>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/reader_hook.h"
#include "gamedata/sound_places.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's (build 27535554, 0xbb2720). It reads the camera's place and angles, and keeps no pointer to it.
using SoundUpdate = void (*)(void *audio, const void *world, const void *camera, float seconds);

// Written and read on the game's render thread only, so there is no lock.
struct State {
    SoundUpdate original = nullptr;  // set once, before the hook is first on
    void *function = nullptr;
    const void *playReturn = nullptr;  // where the play screen's call returns to
    HeadListener head;
    bool on = false;
    bool failed = false;
    bool used = false;
};

State &state() {
    static State instance;
    return instance;
}

// In the place of the game's, once in each frame it draws. The player of clips calls it too, with the camera of the
// clip: that one hears as in the game.
void updateSound(void *audio, const void *world, const void *camera, float seconds) {
    State &now = state();
    const bool play = _ReturnAddress() == now.playReturn && camera != nullptr;
    const HeadPose *const head = play ? now.head.recent(GetTickCount64()) : nullptr;
    if (head == nullptr) {
        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): set before the hook that calls this function is on
        now.original(audio, world, camera, seconds);
        return;
    }
    if (!now.used) {
        now.used = true;
        log::write("sound: heard from the player's head in the headset");
    }
    const ListenerCamera listener = withHead(camera, *head);
    now.original(audio, world, &listener, seconds);
}

bool hook(State &now) {
    const Program program = gameProgram();
    const std::optional<SoundPlaces> places = findSoundPlaces(program);
    if (!places) {
        log::write("sound: the game's function for it was not found; it is heard from the game's own camera");
        return false;
    }
    now.function = const_cast<std::byte *>(&program.bytes[places->function]);
    now.playReturn = &program.bytes[places->playReturn];
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(now.function, reinterpret_cast<void *>(&updateSound), &original);
    if (status == MH_OK) {
        now.original = reinterpret_cast<SoundUpdate>(original);  // before the hook is on: the game may call it at once
        status = MH_EnableHook(now.function);
    }
    if (status != MH_OK) {
        log::info("sound: the game's function for it could not be hooked ({}); it is heard from the game's own camera",
                  MH_StatusToString(status));
        return false;
    }
    log::info("sound: in VR it follows the player's head (the game's function at {:#x}, called by its play screen "
              "before {:#x})",
              places->function, places->playReturn);
    return true;
}

}  // namespace

void soundFollowsHead(bool follows) {
    State &now = state();
    if (now.failed || follows == now.on) {
        return;
    }
    now.on = follows;
    if (now.original == nullptr) {
        now.failed = !hook(now);
        return;
    }
    const MH_STATUS status = follows ? MH_EnableHook(now.function) : MH_DisableHook(now.function);
    if (status != MH_OK) {
        // A hook that stays on without the setting is told no head, and passes the game's camera on.
        now.failed = true;
        log::info("sound: the hook on the game's function could not be turned {} ({})", follows ? "on" : "off",
                  MH_StatusToString(status));
    }
}

void hearFrom(const HeadPose &head) {
    state().head.moved(head, GetTickCount64());
}

}  // namespace dtvr::gamedata
