// mirror_hook.h - the cameras the game draws its machines' mirrors from, placed by the mod.
// The game's renderer works out each mirror's camera with one function, from the glass and how wide the mirror shows:
// it stands close behind the glass, which is its picture's window. What the game leaves out of the mirror's picture,
// what it draws there and where the glass looks its points up all follow from that camera. A hook on the function
// puts it where the mod says. At most three calls in a run of the renderer.
#pragma once
#include <optional>
#include "common/geometry.h"

namespace dtvr::gamedata {

// A mirror's glass, as the game has it for its camera: metres, world axes, from the camera the renderer draws from.
struct GameGlass {
    Vector3 centre;
    Vector3 normal;  // length 1, towards the eye
    Vector3 across;  // the picture's two axes along the glass, length 1
    Vector3 upwards;
    double halfAcross = 0.0;  // metres, of the glass along them
    double halfUpwards = 0.0;
    double wide = 1.0;    // how many times as wide as a flat mirror the game has it show
    double reachM = 0.0;  // how far the game draws in its picture
};

// Who places the cameras.
class MirrorCameras {
  public:
    MirrorCameras() = default;
    MirrorCameras(const MirrorCameras &) = default;
    MirrorCameras(MirrorCameras &&) = default;
    MirrorCameras &operator=(const MirrorCameras &) = default;
    MirrorCameras &operator=(MirrorCameras &&) = default;
    virtual ~MirrorCameras() = default;

    // Where this glass's picture is to be drawn from: behind the glass, in the same axes. Nothing: as the game has it.
    virtual std::optional<Vector3> cameraFor(const GameGlass &glass) = 0;

    // The view-projection the game made for the camera placed last.
    virtual void cameraMade(const Matrix4 &viewProjection) = 0;
};

// Once, before the game plays: finds the function in the game's code and hooks it. False when it is not found, or
// cannot be hooked, with the reason in the log: the mirrors then stay the game's.
bool hookMirrors();

// Who places the cameras made from now on; null: the game itself. On the thread the game's renderer runs on, around
// each of its runs.
void placeMirrorsBy(MirrorCameras *cameras);

}  // namespace dtvr::gamedata
