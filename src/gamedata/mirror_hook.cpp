// mirror_hook.cpp - a MinHook hook on the game's function that works out a mirror's camera.
#include "gamedata/mirror_hook.h"
#include <algorithm>
#include <array>
#include <cmath>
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

// The game's (build 27535554, 0x128510): the camera it writes and returns, the glass, how far it draws, how far in
// front of the glass it begins, metres, and how many times as wide as a flat mirror it shows. It reads the glass once,
// and keeps none of it.
using CameraMaker = void *(*)(void *camera, const float *glass, float reach, float gap, float wide);

// The glass: its middle, its normal and its two axes, four floats each, half its size along these, and whether it is in
// a cab, which this function does not read. Aligned to 32 bytes where the game keeps it.
constexpr std::size_t kGlassFloats = 20;
constexpr std::size_t kNormalAt = 4;
constexpr std::size_t kFirstAxisAt = 8;
constexpr std::size_t kSecondAxisAt = 12;
constexpr std::size_t kHalvesAt = 16;

// The camera: its view, its projection and their product, column by column, then its place.
constexpr std::size_t kCameraFloats = 51;
constexpr std::size_t kViewProjectionAt = 32;
constexpr std::size_t kPlaceAt = 48;
constexpr std::size_t kMatrixFloats = 16;
constexpr std::size_t kSize = 4;

struct State {
    CameraMaker original = nullptr;    // set once, before the hook is on
    MirrorCameras *cameras = nullptr;  // written and read on the thread the renderer runs on
};

State &state() {
    static State instance;
    return instance;
}

Vector3 vectorAt(std::span<const float> floats, std::size_t place) {
    return {floats[place], floats[place + 1], floats[place + 2]};
}

// The axes of the picture as the game's function takes them: up the glass's second axis, square to its normal.
std::optional<GameGlass> readGlass(std::span<const float> glass, float reach, float wide) {
    constexpr double kLeast = 1e-4;  // the glass is seen from behind, or its axis is its normal
    GameGlass read{.centre = vectorAt(glass, 0),
                   .normal = vectorAt(glass, kNormalAt),
                   .across = {},
                   .upwards = {},
                   .wide = wide,
                   .reachM = reach};
    const Vector3 first = vectorAt(glass, kFirstAxisAt);
    const Vector3 second = vectorAt(glass, kSecondAxisAt);
    const Vector3 upwards = second - read.normal * dot(second, read.normal);
    const double length = std::sqrt(dot(upwards, upwards));
    if (!(dot(read.centre, read.normal) < -kLeast) || !(length > kLeast)) {
        return std::nullopt;
    }
    read.upwards = upwards * (1.0 / length);
    read.across = cross(read.upwards, read.normal);
    const std::span halves = glass.subspan(kHalvesAt, 2);
    const auto halfAlong = [&](const Vector3 &axis) {
        return std::fabs(dot(axis, first)) * static_cast<double>(halves[0]) +
               std::fabs(dot(axis, second)) * static_cast<double>(halves[1]);
    };
    read.halfAcross = halfAlong(read.across);
    read.halfUpwards = halfAlong(read.upwards);
    return read;
}

// A matrix of the camera made for a world moved by this, made one for the world as it is: M X becomes M (X + moved).
void movedBack(std::span<float> matrix, const Vector3 &moved) {
    for (std::size_t row = 0; row < kSize; row++) {
        const double shift = static_cast<double>(matrix[row]) * moved.x +
                             static_cast<double>(matrix[kSize + row]) * moved.y +
                             static_cast<double>(matrix[2 * kSize + row]) * moved.z;
        matrix[3 * kSize + row] += static_cast<float>(shift);
    }
}

// On the thread the game's renderer runs on, for each mirror it draws.
void *makeCamera(void *camera, const float *glass, float reach, float gap, float wide) {
    const State &now = state();
    if (now.original == nullptr) {
        return camera;  // never: it is set before the hook is on
    }
    const std::optional<GameGlass> read = now.cameras == nullptr || glass == nullptr || camera == nullptr
                                              ? std::nullopt
                                              : readGlass(std::span(glass, kGlassFloats), reach, wide);
    const std::optional<Vector3> place = read ? now.cameras->cameraFor(*read) : std::nullopt;
    if (!place) {
        return now.original(camera, glass, reach, gap, wide);
    }
    // The game puts a flat mirror's camera at the eye's reflection in the glass. So for a glass moved until that is
    // where the camera is wanted from the glass, it makes the camera wanted, with its own planes and depth; then the
    // world is moved back.
    const Vector3 behind = *place - read->centre;
    const Vector3 flat = read->normal * (2.0 * dot(behind, read->normal)) - behind;
    const Vector3 moved = flat - read->centre;
    alignas(32) std::array<float, kGlassFloats> elsewhere{};
    std::ranges::copy(std::span(glass, kGlassFloats), elsewhere.begin());
    elsewhere[0] = static_cast<float>(flat.x);
    elsewhere[1] = static_cast<float>(flat.y);
    elsewhere[2] = static_cast<float>(flat.z);
    void *const made = now.original(camera, elsewhere.data(), reach, gap, 1.0F);
    const std::span floats(static_cast<float *>(camera), kCameraFloats);
    movedBack(floats.first(kMatrixFloats), moved);
    movedBack(floats.subspan(kViewProjectionAt, kMatrixFloats), moved);
    floats[kPlaceAt] = static_cast<float>(place->x);
    floats[kPlaceAt + 1] = static_cast<float>(place->y);
    floats[kPlaceAt + 2] = static_cast<float>(place->z);
    Matrix4 viewProjection{};
    std::ranges::copy(floats.subspan(kViewProjectionAt, kMatrixFloats), viewProjection.begin());
    now.cameras->cameraMade(viewProjection);
    return made;
}

}  // namespace

bool hookMirrors() {
    State &now = state();
    if (now.original != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<std::size_t> place = findMirrorCamera(program);
    if (!place) {
        log::write("mirrors: the game's function for their cameras was not found; they are the game's own");
        return false;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[*place]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&makeCamera), &original);
    if (status == MH_OK) {
        now.original = reinterpret_cast<CameraMaker>(original);  // before the hook is on: the game may call it at once
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        now.original = nullptr;
        log::info("mirrors: the game's function for their cameras could not be hooked ({}); they are the game's own",
                  MH_StatusToString(status));
        return false;
    }
    log::info("mirrors: the game draws in each only what it shows (its function at {:#x})", *place);
    return true;
}

void placeMirrorsBy(MirrorCameras *cameras) {
    state().cameras = cameras;
}

}  // namespace dtvr::gamedata
