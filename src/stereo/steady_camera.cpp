// steady_camera.cpp - telling a cab from other views, and levelling the camera.
#include "stereo/steady_camera.h"

namespace dtvr::stereo {

bool isCabCamera(const GameCamera &camera) {
    constexpr float kCabBelow = 0.15f;  // metres, between the two distances
    return camera.nearM < kCabBelow;
}

bool CabView::update(const GameCamera &camera, double now) {
    constexpr double kLasting = 0.3;  // seconds
    if (isCabCamera(camera)) {
        inCab_ = true;
        leftAt_.reset();
    } else if (inCab_) {
        if (!leftAt_) {
            leftAt_ = now;
        }
        inCab_ = now - *leftAt_ < kLasting;
    }
    return inCab_;
}

GameCamera withLevelHorizon(const GameCamera &camera, bool fixedToSeat) {
    GameCamera level = camera;
    level.roll = 0.0f;
    if (fixedToSeat) {
        level.pitch = 0.0f;
    }
    return level;
}

}  // namespace dtvr::stereo
