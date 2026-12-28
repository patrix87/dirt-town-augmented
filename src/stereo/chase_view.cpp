// chase_view.cpp - the camera behind the player, steadied.
#include "stereo/chase_view.h"
#include <algorithm>

namespace dtvr::stereo {
namespace {

// How far the steady camera may be below the game's, metres, by the game's raise. The game's is never nearer the ground
// than its setting `chase.floor`. Unraised it is farther, and the steady one may trail a kerb or a steep climb;
// raised, the ground may be right below that, and the steady one stays close.
double mostUnder(double raise) {
    constexpr double kUnraised = 0.6;
    constexpr double kRaised = 0.2;
    constexpr double kLessBy = 2.0;  // for each metre of raise
    return std::max(kUnraised - kLessBy * raise, kRaised);
}

}  // namespace

GameCamera ChaseSteadier::camera(const GameCamera &game, const std::optional<ChaseView> &view, double seconds) {
    constexpr double kAgain = 0.5;  // seconds of the game's own camera once it was not the view's: no going to and fro
    const bool isView = view && isCameraOf(*view, placeOf(game), game.yaw, game.pitch);
    wait_ = isView ? std::max(wait_ - seconds, 0.0) : (steadies_ ? kAgain : wait_);
    steadies_ = isView && wait_ <= 0.0;
    if (!steadies_) {
        feet_.reset();
        raise_.reset();
        yaw_.reset();
        elevation_.reset();
        lookUp_.reset();
        ground_ = placeOf(game).y;
        return game;
    }
    const Vector3 pivot = feet_.update(view->pivot, seconds);
    // The camera swings around the character by the angles shown: the character stays in the middle however softly it
    // turns.
    ChaseView steady = *view;
    steady.yaw = yaw_.update(view->yaw, seconds, turning_);
    steady.elevation = elevation_.update(view->elevation, seconds, turning_);
    steady.lookUp = lookUp_.update(view->lookUp, seconds, turning_);
    // Where the game's camera would be with those angles, and how much the game would raise it there: what the steady
    // one stays near, to stay out of the ground.
    ChaseView turned = steady;
    turned.pivot = view->pivot;
    const double turnedHeight = chasePlace(turned).y;
    const double raise = raiseFor(turnedHeight, chasePlace(*view).y, view->raise, ground_);
    steady.pivot = pivot;
    steady.lookAt = view->lookAt + (pivot - view->pivot);
    const Vector3 unraised = chasePlace(steady);
    const double height =
        std::max(unraised.y + raise_.update(raise, seconds, movement_), turnedHeight + raise - mostUnder(raise));
    GameCamera camera = game;
    camera.position = {unraised.x, height, unraised.z, game.position[3]};
    camera.yaw = game.yaw + static_cast<float>(steady.yaw - view->yaw);
    // Not tilted by the raise: the game looks down at the player from the raised camera, so in the headset the ground
    // behind the player tilted the world (product owner's test, 2026-12-27). Now it only lifts it, and the head looks
    // down.
    camera.pitch = static_cast<float>(chasePitch(steady, 0.0));
    return camera;
}

}  // namespace dtvr::stereo
