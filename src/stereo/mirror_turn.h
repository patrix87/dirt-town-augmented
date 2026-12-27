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
//   mirror's camera sees: it draws each mirror kMirrorDrawnWider times as wide as shown, which T undoes.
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
#include <span>
#include "common/geometry.h"
#include "common/mod_input.h"

namespace dtvr::stereo {

// The block the game draws its mirrors' glass with ("MR" in its shaders mirror_vs and mirror_fs): for each of up to
// three mirrors the view-projection of its picture, then the glasses' centres, normals and two axes, four floats each.
constexpr std::size_t kGlassBlockFloats = 96;
constexpr std::size_t kMostMirrors = 3;

struct MirrorGlass {
    Vector3 centre;            // metres, from the camera the game draws from
    Vector3 normal;            // length 1, towards the eye
    Matrix4 viewProjection{};  // of its picture, as the game drew it last
};

using MirrorGlasses = std::array<std::optional<MirrorGlass>, kMostMirrors>;

// The glasses in a block of shader constants, when it is the glass's block and has at least one.
std::optional<MirrorGlasses> readGlassBlock(std::span<const float> block);

// The mirror whose picture this view-projection draws: the glass whose own picture's view-projection, last frame, is
// nearly the same matrix. A matrix holds where the glass is, as well as the way it looks out: the pickup's left
// mirror and its inside one look out nearly the same way, and by the way alone the left one was taken for the inside
// one (product owner, 2026-12-23: the left mirror showed the middle mirror's picture). The glasses are the last
// frame's, so a little off when the machine turns or the head moves.
std::optional<std::size_t> mirrorOf(const Matrix4 &viewProjection, const MirrorGlasses &glasses);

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
    Vector3 cameraFromSeat{};  // for placeOf: the same for both eyes when one camera draws them
    Vector3 eyeFromCamera{};   // the eye the picture is for, from the camera the game draws from; world metres
    bool placed = false;       // the machine's right and the seat are known; without them no mirror is turned
    double widening = 1.0;     // the player's widening of the mirrors over the drawn one (mirrorWidening, settings.h)
};

// How many times as wide as a flat mirror the mod shows one the game drew drawnWidth times as wide (1 / k): the game
// draws it kMirrorDrawnWider times as wide as the player's share of its widening when the game started, and the mod
// shows the share of the moment, widening times that one, which the menu changes at once (product owner, 2026-12-24).
// Never wider than drawn, nor narrower than flat. A share wider than at the start shows less of what is around it
// drawn: a mirror turned far may lose the ground at its edge, until the game's next start.
double shownWidth(double drawnWidth, double widening);

// The mod's turn of the glass, either way.
constexpr double kMostMirrorTurn = 30.0;  // degrees

// What the mod puts into a mirror's picture: its view-projection times transform, its inverse inverse times the
// game's.
struct MirrorChange {
    Matrix4 transform{};
    Matrix4 inverse{};
};

// The glass as it is in this frame's picture of it: the glass is known from the eye's last scene, drawn after the
// mirrors' passes, so from the frame before, and while the machine turns it has turned with it about the eye. The
// picture's view-projection has the glass's normal now in its last row (n, -(1 + k) c.n); the last glass is turned
// as its normal turned, about the eye: exact for the machine's turn about the up axis, ten times nearer than the last
// glass for a pitch (tests/mirror_test.cpp). A frame's turn of the machine of 0.3 degrees put a far point of a side
// mirror's picture (turned 10 degrees out, the mod's own) 5 % of the picture off, and a degree 25 %: a grey shape
// while the machine turned (product owner, 2026-12-23). The head's own moves since the last frame are not followed.
// The last glass as it was when the normals are more than 5 degrees apart, or the picture's has no length.
MirrorGlass glassNow(const MirrorGlass &last, const Matrix4 &viewProjection);

// For the picture of this glass drawn with this view-projection: nothing when the picture is not of the glass, or
// there is nothing to change (a flat mirror, not turned, seen from the camera the game draws from). turns: the
// machine's right, the widening and the eye.
std::optional<MirrorChange> mirrorChange(const Matrix4 &viewProjection, const MirrorGlass &glass,
                                         const MirrorTurn &turn, const MirrorTurns &turns);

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
