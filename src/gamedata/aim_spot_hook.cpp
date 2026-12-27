// aim_spot_hook.cpp - a MinHook hook on the game's function that says where its renderer draws the drill's spot.
#include "gamedata/aim_spot_hook.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <optional>
#include <windows.h>
#include <MinHook.h>
#include "common/aim_spot.h"
#include "gamedata/aim_hook.h"
#include "gamedata/player_places.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's: the world, where the spot is (x, y, z in the world, metres, and one more) and whether the drill can be
// set up there (1, a white spot) or not (0, the colour of the game's `drill_bad`); whether there is a spot. Read in
// the game's code, build 27535554, at 0xdc1ce0: it writes the point and the byte only where it returns 1.
using SpotGiver = std::uint8_t (*)(void *world, double *point, std::uint8_t *good);

constexpr std::size_t kPointNumbers = 4;

// The game's renderer calls the function on the thread it draws on, which is the mod's render thread; the notes are
// read there too. The lock is for a renderer that would run on another thread, and is held for a few copies only.
struct Shared {
    std::mutex lock;
    AimSpotNotes notes;
    DWORD caller = 0;  // the thread of the last call
    SpotSize size;
    // Set once, before the hook is on, and only read after.
    SpotGiver original = nullptr;
    AimSpotPlaces places;
};

Shared &shared() {
    static Shared instance;
    return instance;
}

template <class Value>
Value readAt(const void *world, std::size_t place) {
    Value value{};
    std::memcpy(&value, static_cast<const std::byte *>(world) + place, sizeof value);
    return value;
}

// The point the game's aim meets, when the mod shows a spot there now: the player's sight is the aim, the tool in the
// hand is one that is aimed, and the ray meets something within reach. For the chain what the sight meets, machines and
// trees too, within the chain's reach (chainAim). The tool and the aim go into the notes.
std::optional<std::array<double, kPointNumbers>> aimedPoint(const void *world, Shared &state) {
    const AimSpotPlaces &places = state.places;
    const auto tool = readAt<std::int32_t>(world, places.tool);
    const bool aimed = readAt<std::uint8_t>(world, places.aimed) != 0;
    state.notes.tool = tool;
    state.notes.aimed = aimed;
    if (!aimsWithSpot(tool) || !sightIsAim()) {
        return std::nullopt;
    }
    if (const std::optional<ChainAim> chain = chainAim(); chain && tool == static_cast<std::int32_t>(HandTool::chain)) {
        state.notes.aimed = chain->point.has_value();
        return chain->point;
    }
    if (!aimed) {
        return std::nullopt;
    }
    const auto point = readAt<std::array<double, kPointNumbers>>(world, places.point);
    if (!std::isfinite(point[0]) || !std::isfinite(point[1]) || !std::isfinite(point[2])) {
        return std::nullopt;
    }
    return point;
}

// The spot's radius in the game's setting, for this run of the renderer: smaller for the mod's spot, the game's own
// for the drill's. The renderer reads it right after the function returns, and nothing else of the game's code does.
void setSize(void *world, Shared &state, bool smaller) {
    auto *const place = static_cast<std::byte *>(world) + state.places.size;
    float current = 0.0F;
    std::memcpy(&current, place, sizeof current);
    const float wanted = state.size.forRun(current, smaller);
    if (wanted != current) {
        std::memcpy(place, &wanted, sizeof wanted);
    }
}

// On the thread the game's renderer runs on, once in each run that may draw a spot.
std::uint8_t giveSpot(void *world, double *point, std::uint8_t *good) {
    Shared &state = shared();
    const SpotGiver original = state.original;
    if (original == nullptr) {
        return 0;  // cannot be: it is set before the hook is on
    }
    const std::uint8_t games = original(world, point, good);
    if (world == nullptr || point == nullptr || good == nullptr) {
        return games;
    }
    const std::scoped_lock held(state.lock);
    state.notes.calls++;
    state.caller = GetCurrentThreadId();
    const std::optional<std::array<double, kPointNumbers>> aimed = games == 0 ? aimedPoint(world, state) : std::nullopt;
    setSize(world, state, aimed.has_value());
    if (!aimed) {
        state.notes.games += games != 0 ? 1 : 0;
        return games;
    }
    state.notes.spots++;
    std::memcpy(point, aimed->data(), sizeof *aimed);
    *good = 1;
    return 1;
}

}  // namespace

bool hookAimSpot() {
    Shared &state = shared();
    if (state.original != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<AimSpotPlaces> places = findAimSpot(program);
    if (!places) {
        log::write("the game's function for its drill's spot was not found; the other tools on foot have no spot");
        return false;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[places->function]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&giveSpot), &original);
    if (status == MH_OK) {
        // Before the hook is on: the game may call it at once.
        state.places = *places;
        state.original = reinterpret_cast<SpotGiver>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        state.original = nullptr;
        log::info("the game's function for its drill's spot could not be hooked ({}); the other tools on foot have no "
                  "spot",
                  MH_StatusToString(status));
        return false;
    }
    log::info("in first person on foot a spot shows where the tools aim, as the drill's (the game's function at "
              "{:#x}; the tool at world + {:#x}, the aim's point at + {:#x}, the spot's radius at + {:#x})",
              places->function, places->tool, places->point, places->size);
    return true;
}

AimSpotNotes takeAimSpotNotes() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    AimSpotNotes notes = state.notes;
    notes.otherThread = state.caller != 0 && state.caller != GetCurrentThreadId();
    state.notes = {};
    return notes;
}

}  // namespace dtvr::gamedata
