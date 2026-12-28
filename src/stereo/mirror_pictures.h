// mirror_pictures.h - the machines' mirrors in a run of the game's renderer: where the game draws each one's picture
// from (src/stereo/mirror_cone.h), which mirror a pass draws, and the change of its picture for each eye
// (src/stereo/mirror_turn.h). On the game's render thread, as it works out its cameras and gives its shader constants.
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include "common/geometry.h"
#include "gamedata/mirror_hook.h"
#include "stereo/game_camera.h"
#include "stereo/mirror_fit.h"
#include "stereo/mirror_pass.h"
#include "stereo/mirror_turn.h"

namespace dtvr::stereo {

class MirrorPictures final : public gamedata::MirrorCameras {
  public:
    // A frame begins: whether the last one drew a mirror.
    void frameStarted();

    // Whether the last frame drew a mirror.
    bool drawn() const {
        return drawn_;
    }

    // The player is in another machine: its outside mirrors are measured anew.
    void machineChanged() {
        fits_.forget();
    }

    // A run of the renderer begins, whose mirrors are for these eyes, from the camera it draws from.
    void runStarts(const MirrorTurns &turns, std::span<const Vector3> eyes);

    // It ends. The mod's other runs, which only ask the game where the player's seat is, have the game's own mirrors.
    void runEnds() {
        passStarted();
        count_ = 0;
    }

    // Before the run draws anything: each mirror it will draw.
    std::optional<Vector3> cameraFor(const gamedata::GameGlass &glass) override;
    void cameraMade(const Matrix4 &viewProjection) override;

    // A pass of a camera of the game's own begins, or is played again for the other eye.
    void passStarted();

    // Whether the pass now is a mirror's whose picture the mod changes: each eye's is then its own.
    bool changes() const {
        return pass_.has_value();
    }

    // A block of such a pass, for this eye (from the camera the game draws from), changed into out (MirrorPass::apply).
    // view: its matrices, when it is a view block. How many matrices it changed.
    std::size_t apply(std::span<const float> block, std::span<float> out, const std::optional<ViewMatrices> &view,
                      bool forPixels, const Vector3 &eye);

  private:
    static constexpr std::size_t kMostEyes = 3;  // both, and the camera between them

    // A mirror of this run.
    struct Mirror {
        MirrorGlass glass;
        MirrorTurn turn;
        double width = 1.0;  // how many times as wide as flat it is shown
        Vector3 drawnFrom;
        Matrix4 viewProjection{};  // the game's, for that camera
    };

    const Mirror *mirrorOf(const Matrix4 &viewProjection) const;
    void begin(const ViewMatrices &view, const Vector3 &eye);
    void describe(const Mirror &mirror, MirrorPlace place, double angle, double reach);

    std::array<Mirror, kMostMirrors> mirrors_{};  // of this run
    std::size_t count_ = 0;
    MirrorTurns turns_{};
    std::array<Vector3, kMostEyes> eyes_{};
    std::size_t eyeCount_ = 0;
    MirrorFits fits_;                 // the outside mirrors made to show as much
    bool drawsNow_ = false;           // this frame has drawn a mirror
    bool drawn_ = false;              // the last frame did
    std::optional<MirrorPass> pass_;  // the mirror drawn now, when the mod changes it
    // The view-projection of the mirror drawn now, as the game gave it: a pass may draw more than one mirror, each
    // after a view block of its own.
    std::optional<Matrix4> drawing_;
    std::array<bool, kMirrorPlaces> logged_{};  // the log says what the mod does to each mirror
    bool unknown_ = false;                      // the pass had a view block of no mirror's camera
    bool known_ = false;                        // and one of a mirror's
    bool unknownLogged_ = false;                // the log says that a picture was of no mirror
};

}  // namespace dtvr::stereo
