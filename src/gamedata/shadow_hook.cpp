// shadow_hook.cpp - a MinHook hook on the game's function that works out a shadow map's matrix.
#include "gamedata/shadow_hook.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/player_places.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's (build 27535554, 0xc63de0): the matrix it writes and returns, the way the light shines, the map's middle
// and the camera (x, y, z in the world, metres, and one more), then across the map, how far the light's camera is from
// the middle and how far it sees, metres, and the texels across. It reads all of them once, and keeps none.
using MatrixMaker = void *(*)(void *matrix, const float *light, const double *centre, const double *camera,
                              float extent, float back, float reach, int texels);

constexpr std::size_t kPlaceNumbers = 4;

struct State {
    MatrixMaker original = nullptr;  // set once, before the hook is on
    ShadowWish wish;                 // written and read on the thread the renderer runs on
};

State &state() {
    static State instance;
    return instance;
}

// On the thread the game's renderer runs on, for each of its maps.
void *makeMatrix(void *matrix, const float *light, const double *centre, const double *camera, float extent, float back,
                 float reach, int texels) {
    const State &now = state();
    if (now.original == nullptr) {
        return matrix;  // never: it is set before the hook is on
    }
    if ((!now.wish.aroundPlayer && !now.wish.twice) || centre == nullptr || camera == nullptr ||
        !isSunMap(extent, back, texels)) {
        return now.original(matrix, light, centre, camera, extent, back, reach, texels);
    }
    const std::span games(centre, kPlaceNumbers);
    const std::span from(camera, kPlaceNumbers);
    const ShadowFit fit = wantedFit({.centre = {games[0], games[1], games[2]}, .extentM = extent, .texels = texels},
                                    {from[0], from[1], from[2]}, now.wish);
    // The game takes the four as one, aligned to 32 bytes where it keeps them.
    alignas(32) std::array<double, kPlaceNumbers> place{};
    std::ranges::copy(fit.centre, place.begin());
    // How far the light's camera is and sees stays: the shaders' margins against a surface's own shadow count on it.
    return now.original(matrix, light, place.data(), camera, fit.extentM, back, reach, fit.texels);
}

}  // namespace

bool hookShadows() {
    State &now = state();
    if (now.original != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<std::size_t> place = findShadowMatrix(program);
    if (!place) {
        log::write("the game's function for its shadow maps was not found; the shadows are the game's own");
        return false;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[*place]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&makeMatrix), &original);
    if (status == MH_OK) {
        now.original = reinterpret_cast<MatrixMaker>(original);  // before the hook is on: the game may call it at once
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        now.original = nullptr;
        log::info("the game's function for its shadow maps could not be hooked ({}); the shadows are the game's own",
                  MH_StatusToString(status));
        return false;
    }
    log::info("in VR the sharp shadows are all around the player (the game's function at {:#x})", *place);
    return true;
}

void wantShadows(const ShadowWish &wish) {
    state().wish = wish;
}

}  // namespace dtvr::gamedata
