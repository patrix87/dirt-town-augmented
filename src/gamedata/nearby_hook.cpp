// nearby_hook.cpp - a MinHook hook on the game's function that lists what a player can do with the things nearby.
#include "gamedata/nearby_hook.h"
#include <atomic>
#include <cstddef>
#include <optional>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/nearby_actions.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's (build 27535554, 0x124e200 and 0xe19030). The first gives back the list it was given to fill; the second
// only reads the world.
using MakeList = NearbyList *(*)(NearbyList *list, const void *world);
using Carries = bool (*)(const void *world);

struct State {
    MakeList original = nullptr;  // this and the next set once, before the hook is first on
    Carries carries = nullptr;
    void *function = nullptr;
    bool failed = false;
    // The game makes its lists on its main thread in play, but nothing says which thread it loads a site on.
    std::atomic<bool> on = false;
    std::atomic<bool> used = false;
};

State &state() {
    static State instance;
    return instance;
}

// In the place of the game's, once in each step of its world, some 60 a second, as a site is loaded and as a machine is
// taken away. The game's own function is asked about the chain only when a vehicle is near.
NearbyList *listNearby(NearbyList *list, const void *world) {
    State &now = state();
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): set before the hook that calls this function is on
    NearbyList *const made = now.original(list, world);
    if (now.on.load(std::memory_order_relaxed) && offersVehicle(*list) && now.carries(world)) {
        leaveOutVehicles(*list);
        if (!now.used.exchange(true, std::memory_order_relaxed)) {
            log::write("nearby: with the chain or a winch hook in hand, no vehicle is offered to get into");
        }
    }
    return made;
}

bool hook(State &now) {
    const Program program = gameProgram();
    const std::optional<NearbyPlaces> places = findNearbyActions(program);
    if (!places) {
        log::write("nearby: the game's list of what you can do was not found; it offers vehicles with the chain too");
        return false;
    }
    now.function = const_cast<std::byte *>(&program.bytes[places->maker]);
    now.carries = reinterpret_cast<Carries>(const_cast<std::byte *>(&program.bytes[places->carries]));
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(now.function, reinterpret_cast<void *>(&listNearby), &original);
    if (status == MH_OK) {
        now.original = reinterpret_cast<MakeList>(original);  // before the hook is on: the game may call it at once
        status = MH_EnableHook(now.function);
    }
    if (status != MH_OK) {
        log::info("nearby: the game's list of what you can do could not be hooked ({}); it offers vehicles with the "
                  "chain too",
                  MH_StatusToString(status));
        return false;
    }
    log::info("nearby: no vehicle is offered with the chain or a winch hook in hand (the game's list made by the "
              "function at {:#x}, the hand asked for by {:#x})",
              places->maker, places->carries);
    return true;
}

}  // namespace

void noGettingInWithChain(bool wanted) {
    State &now = state();
    if (now.failed || wanted == now.on.load(std::memory_order_relaxed)) {
        return;
    }
    now.on.store(wanted, std::memory_order_relaxed);
    if (now.original == nullptr) {
        now.failed = !hook(now);
        return;
    }
    const MH_STATUS status = wanted ? MH_EnableHook(now.function) : MH_DisableHook(now.function);
    if (status != MH_OK) {
        // A hook that stays on without the setting passes the game's list on as it is.
        now.failed = true;
        log::info("nearby: the hook on the game's list could not be turned {} ({})", wanted ? "on" : "off",
                  MH_StatusToString(status));
    }
}

}  // namespace dtvr::gamedata
