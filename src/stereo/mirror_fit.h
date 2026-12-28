// mirror_fit.h - a machine's outside mirrors made to show the driver as much as each other: the farther one is curved
// more, as on a real pickup, where the passenger's mirror is the more convex one (product owner, 2026-12-27).
//
// The mod's mirror (mirror_turn.h) shows, along its glass, tan = x / f + (x - e) / d for a point x of the glass, the
// eye e aside of it and d ahead of its plane, with f = 1 m / (width - 1). A small glass so shows an angle in
// proportion to cos^2 (width - 1 + 1 / d), where cos = d / (the distance from the eye to the glass's middle): a
// farther glass, or one seen more aslant, shows less at the same width. The mirror that shows the most keeps the
// player's width, and the others get the one that shows as much. The inside mirror is left alone: it is a flat one's
// kin, and has a width of its own in the game.
//
// Measured from the driver's eyes upright on the seat, not from where the head is, and kept: moving the head does not
// change the glasses. Pure but for what MirrorFits keeps; on the game's render thread.
#pragma once
#include <array>
#include <optional>
#include "stereo/mirror_turn.h"

namespace dtvr::stereo {

// How the driver sees a glass.
struct MirrorSight {
    double squareCosine = 1.0;  // of the angle between the glass's normal and the way to the eyes
    double nearness = 1.0;      // one over the metres from the eyes to the glass's plane
};

// Of this glass from the seat. cameraFromSeat: as for placeOf. Nothing for a glass seen from behind or its edge.
std::optional<MirrorSight> sightOf(const MirrorGlass &glass, const Vector3 &cameraFromSeat);

// The width that makes this glass show as much as another does at the player's width: never narrower than the player's,
// nor more than twice as wide, which no cab needs.
double fittedWidth(double width, const MirrorSight &glass, const MirrorSight &widest);

// The outside mirrors of the machine the player drives, the left and the right one.
class MirrorFits {
  public:
    // Another machine.
    void forget() {
        sights_ = {};
    }

    // A glass the game draws a picture for, for turns.placed only. Whether an outside mirror's sight was learnt, or was
    // far from what it was: one learnt while the player still got in. Smaller differences are the measure's own, and
    // change nothing.
    bool learn(const MirrorGlass &glass, const MirrorTurns &turns);

    // The width to show the mirror in this place with, for the player's.
    double widthOf(MirrorPlace place, double width) const;

  private:
    std::array<std::optional<MirrorSight>, kMirrorPlaces> sights_{};  // none for the inside one
};

}  // namespace dtvr::stereo
