// mirror_cone.h - where the game is to draw a mirror's picture from, so that it draws what the mirror shows, and little
// more.
//
// The game leaves out of a mirror's picture what its camera does not see through the glass. A mirror of the mod's is
// turned, curved and seen by each eye from its own place (mirror_turn.h), so it shows other things than the game's own
// camera sees. Until 2026-12-27 the game drew every mirror five times as wide as shown, some 130 to 150 degrees, so
// that nothing was missing: 1500 to 1950 draws a mirror in the pickup, against 390 for the eye's whole scene, and again
// for the other eye, which made a cab miss the headset's refreshes (product owner, 2026-12-27; docs/performance.md).
//
// What a mirror shows an eye is a pyramid cut off by the glass, turned with it, some 50 to 60 degrees wide; a camera
// behind the glass sees another such pyramid, the glass its window. The camera wanted is the farthest behind the glass
// whose pyramid holds those of all the eyes. Pure: some thousand additions and multiplications a mirror, in each run of
// the renderer.
#pragma once
#include <span>
#include "common/geometry.h"
#include "stereo/mirror_turn.h"

namespace dtvr::stereo {

// A glass as the window of its picture.
struct GlassWindow {
    MirrorGlass glass;
    Vector3 across;  // the picture's axes along the glass, length 1
    Vector3 upwards;
    double halfAcross = 0.0;  // metres, half the glass along them
    double halfUpwards = 0.0;
};

// Where to draw the picture from, in the glass's own space (metres, from the camera the game draws from). eyes: those
// it is for, from that camera; width: how many times as wide as flat it is shown; reach: how far the game draws in it.
Vector3 mirrorCamera(const GlassWindow &window, const MirrorTurn &turn, const MirrorTurns &turns, double width,
                     double reach, std::span<const Vector3> eyes);

}  // namespace dtvr::stereo
