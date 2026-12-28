// mirror_turn.h - the machines' mirrors as the player sets them: each turned left, right, up and down, and curved as a
// real convex mirror is, for the eye that looks into them.
//
// The game draws each mirror's picture before the scene, with a camera of its own (DirtTownVR's notes, its
// mirror_math.h): at c - k (c - E'), where c is the glass's centre, E' the eye's reflection in the glass and k one over
// how much wider than flat the mirror shows (its machine.mirror_wide), looking out of the glass, which is the picture's
// window. Then the glass looks each of its points up in that picture. The mod changes the picture's view-projection
// M into M T, for a T that keeps the glass's points where they are: the glass still finds what it shows where the
// game expects it.
//
// - Turning a mirror by an angle turns what it shows by twice that, about the glass's own axis through its centre: T
//   turns the world as the reflection in the turned glass and back in the glass's own do. The game cuts off what is
//   behind its glass's plane: T also maps the turned glass's plane onto it, moving no point off its line from E', so
//   that what is behind the turned glass is cut off, and nothing in front of it. And the game draws only what its
//   mirror's camera sees: the mod puts that camera where it sees what the mirror shows (mirror_cone.h), and T takes
//   what the eye sees to there.
// - The game's wide mirror moves its camera towards the glass: from two eyes the world in it is then at a distance
//   that changes with the eye's, and the head's moves move it a third as much (product owner, 2026-12-22: "when I get
//   closer to the mirror stuff looks like it is going further"). T puts the camera back at the eye's reflection (a
//   strain along E' - c that keeps the glass) and squeezes the world towards the glass as a convex mirror does: a
//   point at d in front of the glass is seen at f d / (d + f) behind it, f / (d + f) as large, with f chosen so that
//   from 1 m far things look as small as in the game's mirror. It is a mirror's image near its axis: a projective map
//   that keeps the glass's plane.
//
// - With both eyes drawn from one camera between them (Eye Drawing: One Run), the game's picture is made for that
//   camera's reflection. The same strain takes the picture's camera to the reflection of the eye itself instead, so
//   that each eye sees the mirror from its own place, in depth, with the game's one matrix for the glass.
//
// All in the world around the camera the game draws from, to which its world positions are relative: the eye, or in One
// Run the camera between the eyes, with the eye beside it. Metres; matrices column-major, as the game's.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include "common/geometry.h"
#include "common/mod_input.h"
#include "common/settings.h"

namespace dtvr::stereo {

constexpr std::size_t kMostMirrors = 3;  // the most the game draws, those that look largest

struct MirrorGlass {
    Vector3 centre;  // metres, from the camera the game draws from
    Vector3 normal;  // length 1, towards the eye
};

// How far a mirror is turned, degrees of the glass: so that it shows more to the machine's right, and up.
struct MirrorTurn {
    double right = 0.0;
    double up = 0.0;
};

// Which of a machine's mirrors a glass is, by where it is across the machine from the eye: more than kCentreWidth to
// the left or right, the left or right one (outside the cab); nearer, the one in the middle (inside it).
enum class MirrorPlace : std::uint8_t {
    left,
    centre,
    right,
};
constexpr std::size_t kMirrorPlaces = 3;
constexpr double kCentreWidth = 0.6;  // metres: half a cab's width

// right: the machine's right, level, length 1, in the world around the camera.
// cameraFromSeat: how far the camera the game draws from is from the driver's eyes when upright on the seat
// (src/stereo/mirror_seat.h), world metres: the glass is placed from there, so that leaning does not turn the left
// mirror into the middle one (review of 2026-12-23).
MirrorPlace placeOf(const MirrorGlass &glass, const Vector3 &right, const Vector3 &cameraFromSeat = {});

// The turn of each of a machine's mirrors, by place, and the machine's right.
struct MirrorTurns {
    std::array<MirrorTurn, kMirrorPlaces> byPlace{};
    Vector3 right{1.0, 0.0, 0.0};
    Vector3 cameraFromSeat{};       // for placeOf: the same for both eyes when one camera draws them
    bool placed = false;            // the machine's right and the seat are known; without them no mirror is turned
    int percent = kGameMirrorView;  // the player's Mirror Field of View (mirrorWidth, src/common/settings.h)
};

// The mod's turn of the glass, either way.
constexpr double kMostMirrorTurn = 30.0;  // degrees

// What the mod puts into a mirror's picture: its view-projection times transform, its inverse inverse times the
// game's.
struct MirrorChange {
    Matrix4 transform{};
    Matrix4 inverse{};
};

// How far behind a mirror shown this many times as wide as a flat one the far away is seen, metres; 0: flat.
double mirrorFocal(double width);

// What the mirror shows this eye (from the camera the game draws from), as a map from the world to what a flat mirror
// would have to show it: turned and curved. Nothing when the eye is behind the glass.
std::optional<MirrorChange> mirrorPicture(const MirrorGlass &glass, const MirrorTurn &turn, const MirrorTurns &turns,
                                          double width, const Vector3 &eye);

// The change of the picture of this glass, which the game draws from drawnFrom, metres behind the glass, for this eye;
// both from the camera the game draws from. width: how many times as wide as flat to show it. Nothing when the eye or
// the camera is on the wrong side of the glass.
std::optional<MirrorChange> mirrorChange(const MirrorGlass &glass, const Vector3 &drawnFrom, const MirrorTurn &turn,
                                         const MirrorTurns &turns, double width, const Vector3 &eye);

// Whether the player holds a key that turns one of the mirrors: the view does not turn meanwhile.
bool turnsAMirror(ActionsDown down);

// Whether the mirrors' keys turn mirrors now, and so are kept from the game and from looking around: with the improved
// mirrors, in a cab whose seat is known, with either cab camera, in a machine the mod knows, with mirrors drawn in the
// last frame.
// Elsewhere (on foot, in a menu, behind a machine) Shift, Ctrl or Alt with the arrows reach the game, Shift being its
// run key (review of 2026-12-23).
bool mirrorKeysTurn(bool improvedMirrors, bool seatKnown, bool machineKnown, bool mirrorsDrawn);

// For each frame in a cab: turns the mirror in this place while the player holds its keys (each mirror has four of its
// own, src/common/keys.h). down: the mod's actions held in this frame; seconds: since the last frame. Whether it turned
// it.
bool turnMirror(MirrorTurn &turn, ActionsDown down, double seconds, MirrorPlace place);

}  // namespace dtvr::stereo
