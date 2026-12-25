// mirror_seat.h - where a machine's mirrors are placed from: the driver's eyes when upright on the seat, and the
// machine's right. Never from the game's own cab camera alone: it turns, leans and looks over the shoulder with the
// player, and a mirror placed from it became another one as the player looked around (product owner, 2026-12-24).
// No platform calls. On the game's render thread.
#pragma once
#include <cmath>
#include <optional>
#include "common/geometry.h"

namespace dtvr::stereo {

class MirrorSeat {
  public:
    // For each frame in a cab. seat: the driver's, in the world, when the mod knows it in this frame. camera: the place
    // of the game's own camera, world metres. Without the seat, the last one's right and the eyes as far from the
    // camera as they were then: the seat is missed for a quarter of a second at most, as a rule.
    void frame(const std::optional<Pose> &seat, const Vector3 &camera) {
        if (seat) {
            const Vector3 across = rotate(seat->turn, {1.0, 0.0, 0.0});
            const Vector3 level{across.x, 0.0, across.z};
            const double length = std::sqrt(dot(level, level));
            constexpr double kLeast = 1e-3;  // a machine on its side has no level right
            if (length > kLeast) {
                right_ = level * (1.0 / length);
                // As high above the seat as the camera, straight above it: the height matters where the machine tilts.
                const double height = dot(camera - seat->place, rotate(seat->turn, {0.0, 1.0, 0.0}));
                fromCamera_ = seat->place + rotate(seat->turn, {0.0, height, 0.0}) - camera;
                known_ = true;
            }
        }
        eyes_ = camera + fromCamera_;
    }

    // Out of the cab, or in another one.
    void leave() {
        known_ = false;
    }

    // Whether the seat was found since the player got into this cab.
    bool known() const {
        return known_;
    }

    // The machine's right, level, length 1, in the world. Once known.
    const Vector3 &right() const {
        return right_;
    }

    // Where the driver's eyes are without the head's moves, world metres. Once known.
    const Vector3 &eyes() const {
        return eyes_;
    }

  private:
    Vector3 right_{1.0, 0.0, 0.0};
    Vector3 fromCamera_{};  // the eyes from the game's camera, world metres
    Vector3 eyes_{};
    bool known_ = false;
};

}  // namespace dtvr::stereo
