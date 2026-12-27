// aim_hook.cpp - a MinHook hook on the game's function that sets the ray its tools aim along.
#include "gamedata/aim_hook.h"
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <utility>
#include <windows.h>
#include <MinHook.h>
#include "common/aim_spot.h"
#include "gamedata/aim_work.h"
#include "gamedata/player_places.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's: the world, the origin as four doubles (x, y, z in the world, metres, and one more), the direction as
// four floats (x, y, z, of any length, and one more). Read in the game's code, build 27535554, at 0xd26380.
using AimSetter = void (*)(void *world, const double *origin, const float *direction);

constexpr std::size_t kRayNumbers = 4;

// The fourth numbers of the game's origin and direction, which stay the game's.
struct Fourths {
    double origin = 0.0;
    float direction = 0.0F;
};

// The ray the game set last, for the frame to come.
struct SetRay {
    void *world = nullptr;
    DWORD thread = 0;
    Fourths fourths;
    std::optional<AimRay> sight;  // the player's, given in its place
};

using Clock = std::chrono::steady_clock;

// How long a sight counts when no frame follows it: frames come 72 to 144 times a second, so this is many of them,
// and short enough that a view that stopped does not aim for the player.
constexpr std::chrono::milliseconds kSightLasts{250};

// The render thread writes the sight; the game calls its function on the thread its play screen runs on, which may
// be another one. Both hold the lock for a few copies only.
struct Shared {
    std::mutex lock;
    std::optional<AimRay> seen;  // the player's sight as the game's camera saw it
    Clock::time_point seenAt;
    AimNotes notes;
    DWORD caller = 0;           // the thread of the last call
    std::optional<SetRay> set;  // since the last frame was drawn
    std::optional<ChainAim> chain;
    // Set once, before the hook is on, and only read after.
    AimSetter original = nullptr;
    AimWork work;
};

Shared &shared() {
    static Shared instance;
    return instance;
}

Vector3 vectorOf(std::span<const double, kRayNumbers> numbers) {
    return {numbers[0], numbers[1], numbers[2]};
}

// The player's sight for the game's ray now, when there is a fresh one; the notes for the log.
std::optional<AimRay> sightFor(const AimRay &game) {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.notes.calls++;
    state.notes.game = game;
    state.caller = GetCurrentThreadId();
    if (!state.seen || Clock::now() - state.seenAt > kSightLasts) {
        return std::nullopt;
    }
    const std::optional<AimRay> sight = sightNow(game, *state.seen);
    if (sight) {
        state.notes.sights++;
        state.notes.sight = *sight;
    }
    return sight;
}

// Sets the ray along the player's sight in the game, which works out what it meets. original: the game's own function.
// On the thread the game sets its ray on.
void setSight(AimSetter original, void *world, const AimRay &sight, const Fourths &fourths) {
    const std::array<double, kRayNumbers> place{sight.origin.x, sight.origin.y, sight.origin.z, fourths.origin};
    const std::array<float, kRayNumbers> way{static_cast<float>(sight.direction.x),
                                             static_cast<float>(sight.direction.y),
                                             static_cast<float>(sight.direction.z), fourths.direction};
    original(world, place.data(), way.data());
}

// On the game's thread, in each frame the player walks.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
void setAim(void *world, const double *origin, const float *direction) {
    const AimSetter original = shared().original;
    if (original == nullptr) {
        return;  // cannot be: it is set before the hook is on
    }
    if (origin == nullptr || direction == nullptr) {
        original(world, origin, direction);
        return;
    }
    const std::span<const double, kRayNumbers> place(origin, kRayNumbers);
    const std::span<const float, kRayNumbers> way(direction, kRayNumbers);
    const Fourths fourths{.origin = place[3], .direction = way[3]};
    const std::optional<AimRay> sight = sightFor({.origin = vectorOf(place), .direction = {way[0], way[1], way[2]}});
    {
        Shared &state = shared();
        const std::scoped_lock held(state.lock);
        state.set = SetRay{.world = world, .thread = GetCurrentThreadId(), .fourths = fourths, .sight = sight};
    }
    if (!sight) {
        original(world, origin, direction);
        return;
    }
    setSight(original, world, *sight, fourths);
}

}  // namespace

bool hookAim() {
    if (shared().original != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<std::size_t> place = findAimSetter(program);
    if (!place) {
        log::write("the game's function that aims its tools on foot was not found; they aim as in the game");
        return false;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[*place]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&setAim), &original);
    if (status == MH_OK) {
        // Before the hook is on: the game may call it at once.
        if (!shared().work.find(program, *place)) {
            log::write("the game's function that works out what its aim meets was not found; the chain's spot stays on "
                       "the ground, and the aim follows the head a frame later");
        }
        shared().original = reinterpret_cast<AimSetter>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        shared().original = nullptr;
        log::info("the game's function that aims its tools on foot could not be hooked ({}); they aim as in the game",
                  MH_StatusToString(status));
        return false;
    }
    log::info("in first person on foot the tools aim where the player looks (the game's function at {:#x})", *place);
    return true;
}

void aimAlong(const AimRay &seen) {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.seen = seen;
    state.seenAt = Clock::now();
}

void aimNow(const void *world, const AimRay &sight) {
    Shared &state = shared();
    std::optional<SetRay> set;
    {
        const std::scoped_lock held(state.lock);
        set = std::exchange(state.set, std::nullopt);
        state.chain.reset();
    }
    if (!set || set->world != world || set->thread != GetCurrentThreadId() || !state.work.found()) {
        return;
    }
    const std::int32_t tool = state.work.toolIn(set->world);
    if (!aimsWithSpot(tool) && tool != static_cast<std::int32_t>(HandTool::drill)) {
        return;
    }
    // Without the lock while the game's code runs.
    const bool again = !set->sight || apart(*set->sight, sight);
    if (again) {
        setSight(state.original, set->world, sight, set->fourths);
    }
    const bool withChain = tool == static_cast<std::int32_t>(HandTool::chain);
    const std::optional<ChainAim> chain = withChain ? state.work.chainAim(set->world) : std::nullopt;
    const std::scoped_lock held(state.lock);
    state.chain = chain;
    if (again) {
        state.notes.again++;
        state.notes.sight = sight;
    }
}

void aimAsGame() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.seen.reset();
    state.set.reset();
    state.chain.reset();
}

std::optional<ChainAim> chainAim() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    return state.chain;
}

bool sightIsAim() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    return state.seen && Clock::now() - state.seenAt <= kSightLasts;
}

AimNotes takeAimNotes() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    AimNotes notes = state.notes;
    notes.chain = state.chain;
    notes.otherThread = state.caller != 0 && state.caller != GetCurrentThreadId();
    state.notes = {};
    return notes;
}

}  // namespace dtvr::gamedata
