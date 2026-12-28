// mirror_pass.h - a mirror's picture with the mod's change in it: the view-projection the game draws it with, M,
// becomes M T (src/stereo/mirror_turn.h), in every block of shader constants the pass is given.
// The game gives M and its inverse in its view block, M alone to machine parts (80 bytes: DirtTownVR's notes), and M
// times an object's place to single objects (240 bytes). Such a product is told by its inverse: M's inverse times it
// is an object's place, whose last row is (0, 0, 0, 1).
#pragma once
#include <cstddef>
#include <span>
#include "common/geometry.h"
#include "stereo/game_camera.h"
#include "stereo/mirror_turn.h"

namespace dtvr::stereo {

class MirrorPass {
  public:
    // mirror: the matrices of the game's view block in the mirror's pass.
    MirrorPass(const ViewMatrices &mirror, const MirrorChange &change);

    // Puts the change into a block: read in block, written in out, of the same size, which gets the whole block only
    // when something changes (they may be the same floats). forPixels: the block of a pixel shader, where the view
    // block's view-projection stays the game's: pixels only use it to find the lights near them, which the game sorts
    // into cells of its own view (as the eyes' pixels, src/stereo/game_camera.h). How many matrices it changed.
    std::size_t apply(std::span<const float> block, std::span<float> out, bool forPixels) const;

  private:
    bool isDerived(std::span<const float> matrix) const;

    Matrix4 from_{};
    Matrix4 fromInverse_{};
    Matrix4 with_{};
    Matrix4 withInverse_{};
    Matrix4 correction_{};  // from's image of a point to with's
};

}  // namespace dtvr::stereo
