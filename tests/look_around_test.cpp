// look_around_test.cpp - looking around with the mouse and a gamepad, in a cab and outside.
#include <cmath>
#include <numbers>
#include "test.h"
#include "stereo/game_camera.h"
#include "stereo/look_around.h"
#include "stereo/look_input.h"

using dtvr::stereo::GameCamera;
using dtvr::stereo::LookAround;
using dtvr::stereo::LookInput;

namespace {

constexpr double kTolerance = 1e-4;
constexpr double kFrameTime = 1.0 / 144.0;  // seconds
constexpr double kStep = 0.01;              // radians the game turns its camera in a frame
constexpr double kBend = 0.004;             // radians a bending loader turns it, about 33 degrees a second
constexpr int kFrames = 50;
constexpr int kAfter = 5;  // frames in which the game's camera comes to rest after the stick
constexpr int kLong = 500;
constexpr double kManyCounts = 10.0;  // of the mouse
constexpr int kRest = 30;             // frames, until the game's camera is at rest for certain

// The game in a cab.
struct Cab {
    LookAround look;
    LookInput input;
    double yaw = 0.0;
    double pitch = -0.157;  // the game's camera looks down a little at rest
    int count = 0;

    void frames(int number, double turn, double tilt) {
        for (int i = 0; i < number; i++) {
            yaw += turn;
            pitch += tilt;
            GameCamera game;
            game.yaw = static_cast<float>(yaw);
            game.pitch = static_cast<float>(pitch);
            count++;
            look.update(game, GameCamera{}, input, 1.0 + count * kFrameTime);
        }
    }

    double shownYaw() const {
        return look.turned(GameCamera{}).yaw;
    }

    double shownPitch() const {
        return look.turned(GameCamera{}).pitch;
    }
};

}  // namespace

TEST(view_turns_as_far_as_the_game_with_the_mouse) {
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    CHECK_NEAR(cab.shownPitch(), 0.0, kTolerance);
    for (int i = 0; i < kFrames; i++) {
        cab.input.mouseMoved(2.0, 1.0, false);
        cab.frames(1, kStep, kStep * 0.5);
    }
    CHECK_NEAR(cab.shownYaw(), kFrames * kStep, kTolerance);
    CHECK_NEAR(cab.shownPitch(), kFrames * kStep * 0.5, kTolerance);
    cab.look.center();
    CHECK_NEAR(cab.shownYaw(), 0.0, kTolerance);
}

// A tap of the game's Look behind while the player looks aside: the game puts its camera ahead in one frame, and the
// view, centred with it, does not follow that jump, but the player's next look.
TEST(the_games_own_centring_is_not_followed) {
    constexpr double kTilt = 0.1;  // radians, that the game's camera may tilt by with it
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    cab.input.mouseMoved(2.0, 0.0, false);
    cab.frames(1, kFrames * kStep, 0.0);
    cab.look.center();
    cab.frames(1, -kFrames * kStep, kTilt);  // the mouse still counts as looking around
    CHECK_NEAR(cab.shownYaw(), 0.0, kTolerance);
    CHECK_NEAR(cab.shownPitch(), 0.0, kTolerance);
    cab.input.mouseMoved(2.0, 0.0, false);
    cab.frames(1, kStep, 0.0);
    CHECK_NEAR(cab.shownYaw(), kStep, kTolerance);
}

// Look behind held while the player looks around: the game turns its camera back and ahead again, each in one frame.
// The view only follows the player, and is where they left it afterwards.
TEST(looking_behind_does_not_turn_the_view_in_a_cab) {
    constexpr double kTilt = 0.3;  // radians, that the game's camera may tilt by with it
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    const auto look = [&cab](double jump, double tilt) {
        cab.input.mouseMoved(2.0, 1.0, false);
        cab.frames(1, kStep + jump, kStep + tilt);
    };
    look(0.0, 0.0);
    look(std::numbers::pi, kTilt);
    look(0.0, 0.0);
    look(-std::numbers::pi, -kTilt);
    look(0.0, 0.0);
    CHECK_NEAR(cab.shownYaw(), 3.0 * kStep, kTolerance);  // but for the two frames of the jumps
    CHECK_NEAR(cab.shownPitch(), 3.0 * kStep, kTolerance);
}

// Turn Damping in a cab: the view trails the mouse at a steady speed by its time, and gets all the way.
TEST(looking_around_is_damped_and_gets_all_the_way) {
    constexpr double kDamped = 0.1;  // seconds
    constexpr double kNear = 0.02;   // of how far it trails
    Cab cab;
    cab.look.setDamping(kDamped, kFrameTime);
    cab.frames(1, 0.0, 0.0);
    for (int i = 0; i < kLong; i++) {
        cab.input.mouseMoved(2.0, 0.0, false);
        cab.frames(1, kStep, 0.0);
    }
    CHECK_NEAR(cab.look.behind().heading / (kStep / kFrameTime * kDamped), 1.0, kNear);
    cab.frames(kLong, 0.0, 0.0);
    CHECK_NEAR(cab.look.behind().heading, 0.0, kTolerance);
    CHECK_NEAR(std::remainder(cab.look.shown().heading - kLong * kStep, 2.0 * std::numbers::pi), 0.0, kTolerance);
}

TEST(view_turns_as_far_as_the_game_with_the_stick) {
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    cab.input.stickRight(1.0);
    cab.input.stickRight(0.0);  // a second gamepad that nobody touches
    cab.frames(kFrames, kStep, 0.0);
    cab.input.stickRight(0.0);
    cab.frames(kAfter, kStep, 0.0);
    cab.frames(kRest, 0.0, 0.0);
    CHECK_NEAR(cab.shownYaw(), (kFrames + kAfter) * kStep, kTolerance);
}

TEST(view_turns_with_the_d_pad) {
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    cab.input.sideButton(false);
    cab.input.sideButton(true);  // the game reads each direction
    cab.frames(kFrames, kStep, 0.0);
    CHECK_NEAR(cab.shownYaw(), kFrames * kStep, kTolerance);
}

TEST(bending_loader_does_not_turn_the_view) {
    Cab cab;
    cab.frames(kRest, 0.0, 0.0);
    cab.frames(kFrames, kBend, 0.0);
    CHECK_NEAR(cab.shownYaw(), 0.0, kTolerance);
}

TEST(stick_on_the_bucket_does_not_turn_the_view) {
    constexpr double kAtMost = 0.12;  // radians, 7 degrees, until it is clear what the stick does
    Cab cab;
    cab.frames(kRest, 0.0, 0.0);
    cab.input.stickDown(1.0);
    cab.frames(kLong, kBend, 0.0);
    const double turned = cab.shownYaw();
    CHECK_NEAR(turned, kAtMost, kAtMost);
    cab.input.stickDown(0.0);
    cab.input.stickRight(1.0);
    cab.frames(kFrames, kBend, 0.0);  // still the bucket
    CHECK_NEAR(cab.shownYaw(), turned, kAtMost);
    cab.input.stickDown(1.0);
    cab.frames(kFrames, kStep, -kStep * 0.5);  // the camera tilts: the stick looks around again
    constexpr double kUntilClear = 0.07;       // radians
    CHECK_NEAR(cab.shownPitch(), -kFrames * kStep * 0.5, kUntilClear);
}

TEST(machine_that_pitches_does_not_tilt_the_view) {
    constexpr double kLag = 0.05;  // radians the game's camera tilts by itself in a quarter of a second, 2.9 degrees
    constexpr int kQuarter = 36;   // frames
    constexpr int kSwings = 10;
    Cab cab;
    cab.frames(kRest, 0.0, 0.0);
    cab.input.stickDown(1.0);
    for (int i = 0; i < kSwings; i++) {
        cab.frames(kQuarter, 0.0, (i % 2 == 0 ? kLag : -kLag) / kQuarter);
    }
    CHECK(!cab.input.stickLooks());
    CHECK_NEAR(cab.shownPitch(), 0.0, kTolerance);  // what was followed at first is taken back
    cab.frames(kFrames, 0.0, -kStep);
    CHECK(cab.input.stickLooks());
}

TEST(stick_still_looks_around_where_the_camera_stops) {
    constexpr int kToTheEnd = 110;  // frames, 63 degrees
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    cab.input.stickDown(1.0);
    cab.frames(kToTheEnd, 0.0, -kStep);
    cab.frames(kLong, 0.0, 0.0);  // the game's limit
    CHECK(cab.input.stickLooks());
}

TEST(looking_sideways_does_not_tilt_the_view) {
    Cab cab;
    cab.frames(1, 0.0, 0.0);
    for (int i = 0; i < kFrames; i++) {
        cab.input.mouseMoved(kManyCounts, 1.0, false);  // a hand is not quite steady
        cab.frames(1, kStep, kStep);
    }
    CHECK_NEAR(cab.shownYaw(), kFrames * kStep, kTolerance);
    CHECK_NEAR(cab.shownPitch(), 0.0, kTolerance);
    cab.frames(kRest, 0.0, 0.0);
    cab.input.stickRight(1.0);
    cab.frames(kFrames, 0.0, kStep);
    CHECK_NEAR(cab.shownPitch(), 0.0, kTolerance);
}

// On foot the player paints and digs with a button held while looking around; in a cab a held button works a control.
TEST(mouse_with_a_button_held_looks_on_foot_only) {
    constexpr double kCounts = 40.0;
    dtvr::stereo::LookInput input;
    input.mouseMoved(0.0, kCounts, true);
    const dtvr::stereo::LookInput::Foot foot = input.takeFoot(kFrameTime);
    CHECK(foot.mouseDown == kCounts);
    CHECK(!input.update(0.0, 0.0, 0.0).tilts);  // not counted for the cab
}

// The game's action wheel takes the mouse, the stick and the arrows while it is open: nothing looks around then.
TEST(nothing_looks_around_while_the_action_wheel_is_open) {
    constexpr double kCounts = 40.0;
    dtvr::stereo::LookInput input;
    input.mouseMoved(kCounts, kCounts, false);
    input.stickRight(1.0);
    input.stickDown(1.0);
    input.sideButton(true);
    input.sideArrows(false, true);
    input.upDownButton(true);
    input.still();
    const dtvr::stereo::LookInput::Foot foot = input.takeFoot(kFrameTime);
    CHECK(foot.mouseRight == 0.0 && foot.mouseDown == 0.0 && foot.stickRight == 0.0 && foot.stickDown == 0.0);
    const dtvr::stereo::LookInput::Looking looking = input.update(0.0, 0.0, 0.0);
    CHECK(!looking.turns && !looking.tilts);
    // The wheel closed: the next frame's mouse looks around again.
    input.mouseMoved(0.0, kCounts, false);
    CHECK(input.takeFoot(kFrameTime).mouseDown == kCounts);
    CHECK(input.update(0.0, 0.0, 1.0).tilts);
}

// On a bike the mod turns the view itself: by the stick of the gamepad that is used, or the arrow keys.
TEST(the_stick_and_the_arrows_turn_the_view_on_a_bike) {
    dtvr::stereo::LookInput input;
    input.stickRight(1.0);
    input.stickRight(0.0);  // a second gamepad, at rest
    CHECK(input.takeFoot(kFrameTime).stickRight == 1.0);
    CHECK(input.takeFoot(kFrameTime).stickRight == 1.0);  // the game has not read it again yet
    constexpr double kGone = 1.0;                         // seconds
    CHECK(input.takeFoot(kGone).stickRight == 0.0);       // the gamepad is gone with its stick pushed
    input.sideArrows(true, false);
    CHECK(input.takeFoot(kFrameTime).stickRight == -1.0);
    input.sideArrows(true, true);
    CHECK(input.takeFoot(kFrameTime).stickRight == 0.0);
}
