// spatial_audio.h - the direction of the headset for the game's stereo sound.
#pragma once
#include "stereo/eye_camera.h"
#include <array>

namespace dtvr::stereo {

// World-space head rotation, independent of the dominant eye and any outward display cant.
inline Rotation listenerTurn(const std::array<EyeCamera, 2> &eyes) {
    return middleOf(eyes[0].worldFromEye, eyes[1].worldFromEye);
}

// Render thread. Both eye rotations map local axes to world axes. Null restores the game's listener.
void spatialAudio(const std::array<EyeCamera, 2> *eyes);

}  // namespace dtvr::stereo
