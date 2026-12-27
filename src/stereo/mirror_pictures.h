// mirror_pictures.h - the machines' mirrors turned and curved in each eye: the glasses the game drew in an eye's
// scene, and in that eye's next mirror passes the change of each mirror's picture (src/stereo/mirror_turn.h).
// On the game's render thread, as it gives its shader constants.
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include "stereo/game_camera.h"
#include "stereo/mirror_pass.h"
#include "stereo/mirror_turn.h"

namespace dtvr::stereo {

class MirrorPictures {
  public:
    // A block of this eye's picture (0 left, 1 right, 2 the Streamer View's), not a mirror's: the glasses, when it is
    // the glass's.
    void sceneBlock(std::span<const float> block, std::size_t eye);

    // A frame begins: whether the last one drew a mirror's glass.
    void frameStarted();

    // Whether the last frame drew a mirror's glass.
    bool drawn() const {
        return drawn_;
    }

    // A pass of a camera of the game's own begins, or is played again for the other eye.
    void passStarted();

    // Whether the pass now is a mirror's whose picture the mod changes: each eye's is then its own.
    bool changes() const {
        return pass_.has_value();
    }

    // A block of such a pass, for this eye, changed in place. view: its matrices, when it is a view block. How many
    // matrices it changed.
    std::size_t apply(std::span<float> block, const std::optional<ViewMatrices> &view, bool forPixels, std::size_t eye,
                      const MirrorTurns &turns);

  private:
    void begin(const ViewMatrices &view, std::size_t eye, const MirrorTurns &turns);

    std::array<std::optional<MirrorGlasses>, 3> glasses_{};  // in the last scene of each eye
    bool glassNow_ = false;                                  // this frame has drawn a mirror's glass
    bool drawn_ = false;                                     // the last frame did
    std::optional<MirrorPass> pass_;                         // the mirror drawn now, when the mod changes it
    // The view-projection of the mirror drawn now, as the game gave it: a pass may draw more than one mirror, each
    // after a view block of its own.
    std::optional<Matrix4> drawing_;
    std::array<bool, kMirrorPlaces> logged_{};  // the log says what the mod does to each mirror
    bool unknownLogged_ = false;                // and that a picture was of no glass
};

}  // namespace dtvr::stereo
