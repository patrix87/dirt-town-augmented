// mirror_turn.h - the machines' mirrors as the player sets them: turned out, in, up and down, and curved as a real
// convex mirror is, for the eye that looks into them.
//
// The game draws each mirror's picture before the scene, with a camera of its own (DirtTownVR's notes, its
// mirror_math.h): at c - k (c - E'), where c is the glass's centre, E' the eye's reflection in the glass and k one over
// how much wider than flat the mirror shows (its machine.mirror_wide), looking out of the glass, which is the picture's
// window. Then the glass looks each of its points up in that picture. The mod changes the picture's view-projection
// M into M T, for a T that keeps the glass's points where they are: the glass still finds what it shows where the
// game expects it.
//
// - Turning a mirror by an angle turns what it shows by twice that, about the glass's own axis through its centre: T
//   turns the world about that axis.
// - The game's wide mirror moves its camera towards the glass: from two eyes the world in it is then at a distance
//   that changes with the eye's, and the head's moves move it a third as much (product owner, 2026-12-22: "when I get
//   closer to the mirror stuff looks like it is going further"). T puts the camera back at the eye's reflection (a
//   strain along E' - c that keeps the glass) and squeezes the world towards the glass as a convex mirror does: a
//   point at d in front of the glass is seen at f d / (d + f) behind it, f / (d + f) as large, with f chosen so that
//   from 1 m far things look as small as in the game's mirror. It is a mirror's image near its axis: a projective map
//   that keeps the glass's plane.
//
// All in the world around the eye: the game's world positions are relative to the camera it draws from, which the
// mod makes each eye's. Metres; matrices column-major, as the game's.
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include "common/geometry.h"
#include "common/mod_input.h"

namespace dtvr::stereo {

// The block the game draws its mirrors' glass with ("MR" in its shaders mirror_vs and mirror_fs): for each of up to
// three mirrors the view-projection of its picture, then the glasses' centres, normals and two axes, four floats each.
constexpr std::size_t kGlassBlockFloats = 96;
constexpr std::size_t kMostMirrors = 3;

struct MirrorGlass {
    Vector3 centre;  // metres, from the eye
    Vector3 normal;  // length 1, towards the eye
};

using MirrorGlasses = std::array<std::optional<MirrorGlass>, kMostMirrors>;

// The glasses in a block of shader constants, when it is the glass's block and has at least one.
std::optional<MirrorGlasses> readGlassBlock(std::span<const float> block);

// The mirror whose picture this view-projection draws: the one it looks out of. The last row of a mirror's
// view-projection is its glass's normal; the glasses are the last frame's, so a little off when the machine turns.
std::optional<std::size_t> mirrorOf(const Matrix4 &viewProjection, const MirrorGlasses &glasses);

// How far the player has turned the machine's mirrors, degrees of the glass: outwards, away from the eye's side,
// and up.
struct MirrorTurn {
    double out = 0.0;
    double up = 0.0;
};

// The mod's turn of the glass, either way.
constexpr double kMostMirrorTurn = 30.0;  // degrees

// What the mod puts into a mirror's picture: its view-projection times transform, its inverse inverse times the
// game's.
struct MirrorChange {
    Matrix4 transform{};
    Matrix4 inverse{};
};

// For the picture of this glass drawn with this view-projection: nothing when the picture is not of the glass, or
// there is nothing to change (a flat mirror, not turned).
std::optional<MirrorChange> mirrorChange(const Matrix4 &viewProjection, const MirrorGlass &glass,
                                         const MirrorTurn &turn);

// For each frame in a cab: turns the mirrors while the player holds the keys. down: the mod's actions held in this
// frame; seconds: since the last frame. Whether it turned them.
bool turnMirrors(MirrorTurn &turn, ActionsDown down, double seconds);

}  // namespace dtvr::stereo
