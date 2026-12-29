// walk_test.cpp - first person on foot: finding the walker, the view from the eyes, and getting into the cab view.
#include "test.h"
#include <cmath>
#include <optional>
#include "stereo/cab_entry.h"
#include "stereo/eye_camera.h"
#include "stereo/figure_finder.h"
#include "stereo/game_camera.h"
#include "stereo/foot_look.h"
#include "stereo/walk_view.h"

using dtvr::Pose;
using dtvr::Vector3;
using dtvr::stereo::GameCamera;
using dtvr::stereo::offRole;
using dtvr::stereo::Role;

namespace {

constexpr double kTolerance = 1e-4;
constexpr Vector3 kFeet{100.0, 20.0, -50.0};
// Where the game's camera is from there, looking along -z, as measured: 5.5 m before the chest, 0.4 m above it.
constexpr Vector3 kBehind{0.0, 1.4, 5.5};

}  // namespace

TEST(walker_stands_upright_in_the_middle_of_the_camera_view) {
    constexpr Vector3 kAside{0.6, 0.0, 0.0};
    constexpr Vector3 kChaseAhead{0.0, 0.0, -4.0};  // a driver seen from behind the machine: 9.5 m ahead
    constexpr double kDriverLean = 0.0045;          // radians, 0.26 degrees, as measured in a parked loader
    const Pose camera{.place = kFeet + kBehind, .turn = {}};
    const Pose walker{.place = kFeet, .turn = dtvr::aboutUp(2.0)};
    const Pose other{.place = kFeet + kAside, .turn = {}};
    CHECK(offRole(Role::walker, walker, camera).has_value());
    CHECK(offRole(Role::walker, walker, camera) < offRole(Role::walker, other, camera));
    CHECK(!offRole(Role::walker, {.place = kFeet, .turn = dtvr::aboutBack(kDriverLean)}, camera));
    CHECK(!offRole(Role::walker, {.place = kFeet + kChaseAhead, .turn = {}}, camera));  // too far
    CHECK(!offRole(Role::driver, walker, camera));
}

TEST(walker_is_followed_wherever_the_camera_looks) {
    constexpr Vector3 kStep{0.03, 0.0, -0.02};  // metres in a frame
    constexpr Vector3 kElsewhere{2.0, 0.0, 0.0};
    const Pose looksUp{.place = kFeet + Vector3{0.0, 1.0, 0.5}, .turn = dtvr::aboutRight(1.4)};
    const Pose walker{.place = kFeet, .turn = {}};
    const Pose stepped{.place = kFeet + kStep, .turn = {}};
    CHECK(!offRole(Role::walker, stepped, looksUp));  // not in the middle of that view
    CHECK(offRole(Role::walker, stepped, looksUp, walker).has_value());
    CHECK(!offRole(Role::walker, {.place = kFeet + kElsewhere, .turn = {}}, looksUp, walker));
}

TEST(walk_view_is_level_at_the_eyes) {
    const Vector3 behind = kFeet + kBehind;
    constexpr float kLooksDown = -0.3f;  // radians
    GameCamera game;
    game.position = {behind.x, behind.y, behind.z, 0.0};
    game.yaw = 1.0f;
    game.pitch = kLooksDown;
    dtvr::stereo::WalkView view;
    CHECK(view.camera(game, std::nullopt).pitch == game.pitch);
    CHECK(!view.walker());
    const GameCamera eyes = view.camera(game, Pose{.place = kFeet, .turn = {}});
    CHECK(view.walker().has_value());
    CHECK_NEAR(eyes.position[0], kFeet.x, kTolerance);
    CHECK_NEAR(eyes.position[1], kFeet.y + dtvr::stereo::WalkView::kEyes.y, kTolerance);
    CHECK(eyes.yaw == game.yaw && eyes.pitch == 0.0f);
}

// One offset for VR and flat: the eyes' keys move the camera the walk view gives, which a headset's eye at the room's
// origin and the flat picture are both drawn from.
TEST(head_offset_moves_the_flat_picture_as_it_moves_the_eyes) {
    constexpr Vector3 kOffset{0.1, -0.05, -0.2};  // right, down, ahead
    constexpr double kAspect = 16.0 / 9.0;
    GameCamera game;
    game.position = {kFeet.x, kFeet.y + kBehind.y, kFeet.z + kBehind.z, 0.0};
    game.yaw = 1.0f;
    dtvr::stereo::WalkView view;
    view.setOffset(kOffset);
    const GameCamera eyes = view.camera(game, Pose{.place = kFeet, .turn = {}});
    const Vector3 moved = kFeet + dtvr::rotate(dtvr::aboutUp(-1.0), dtvr::stereo::WalkView::kEyes + kOffset);
    const dtvr::stereo::EyeCamera flat = dtvr::stereo::flatEye(eyes, kAspect);
    const dtvr::EyeView centred{.position = {}, .orientation = {}, .left = -1.0, .right = 1.0, .up = 1.0, .down = -1.0};
    const dtvr::stereo::EyeCamera eye = dtvr::stereo::eyeCamera(eyes, {}, centred, kAspect);
    const auto apart = [&moved](const GameCamera &camera) {
        const Vector3 between = dtvr::stereo::placeOf(camera) - moved;
        return std::sqrt(dot(between, between));
    };
    CHECK_NEAR(apart(flat.camera), 0.0, kTolerance);
    CHECK_NEAR(apart(eye.camera), 0.0, kTolerance);
}

TEST(walking_view_tilts_with_the_player_only_as_an_option) {
    constexpr float kDown = -0.3f;   // radians: the game's camera behind the walker looks down
    constexpr double kTilt = 0.2;    // the player's, with the mouse or the stick
    constexpr float kHill = -0.25f;  // the game's camera over a hill behind the walker, looking down more
    constexpr double kClose = 1e-6;
    constexpr double kFar = 10.0;  // more than the view tilts: it stops at 80 degrees
    const Pose walker{};
    GameCamera game{};
    game.pitch = kDown;
    dtvr::stereo::WalkView view;
    CHECK(view.camera(game, walker, kTilt).pitch == 0.0f);  // not an option now
    view.lookUpAndDown(true);
    CHECK_NEAR(view.camera(game, walker).pitch, 0.0, kClose);  // where the walk began is level
    CHECK_NEAR(view.camera(game, walker, kTilt).pitch, kTilt, kClose);
    game.pitch = kDown + kHill;
    CHECK_NEAR(view.camera(game, walker).pitch, kTilt, kClose);  // the game's own tilt does not count
    constexpr float kMost = 1.4f;                                // radians, 80 degrees
    CHECK(view.camera(game, walker, kFar).pitch <= kMost);
    view.level();
    CHECK_NEAR(view.camera(game, walker).pitch, 0.0, kClose);
    // The eyes stay above the feet while the view tilts: they do not swing forward or back.
    const GameCamera level = view.camera(game, walker);
    const GameCamera tilted = view.camera(game, walker, kTilt);
    for (std::size_t i = 0; i < 3; i++) {
        CHECK_NEAR(tilted.position.at(i), level.position.at(i), kClose);
    }
}

TEST(foot_look_turns_at_the_games_own_mouse_speed) {
    constexpr double kClose = 1e-9;
    constexpr double kCounts = 100.0;
    constexpr double kGamePerCount = 0.003;  // radians the game turns its camera for a count of the mouse
    constexpr double kFrame = 0.011;         // seconds
    constexpr double kLearned = 1e-5;
    dtvr::stereo::FootLook look;
    // Before it learns: the default.
    CHECK_NEAR(look.turn(kCounts, 0.0, kFrame), kCounts * dtvr::stereo::FootLook::kDefaultPerCount, kClose);
    double yaw = 0.0;
    constexpr int kFrames = 40;
    for (int i = 0; i < kFrames; i++) {  // the mouse sideways only: the game turns as fast as the player's setting says
        yaw += kCounts * kGamePerCount;
        look.learn(kCounts, 0.0, yaw);
    }
    CHECK_NEAR(look.perCount(), kGamePerCount, kLearned);
    CHECK_NEAR(look.turn(-kCounts, 0.0, kFrame), -kCounts * look.perCount(), kClose);
    // On a bike the game's camera turns by itself: neither that nor the turn since is the mouse's.
    constexpr double kBikes = 1.0;  // radians
    look.pause();
    look.learn(kCounts, 0.0, yaw + kBikes);
    CHECK_NEAR(look.perCount(), kGamePerCount, kLearned);
    // Nor is the jump of the game's camera as it looks behind, however fast the mouse goes.
    constexpr double kFast = 100.0;  // counts
    look.learn(kFast, 0.0, yaw + kBikes + std::numbers::pi);
    CHECK_NEAR(look.perCount(), kGamePerCount, kLearned);
    // The stick, all the way for a frame; a stick at rest does nothing, and a stall does not swing the view.
    CHECK(look.turn(0.0, 1.0, kFrame) > 0.0);
    constexpr double kAtRest = 0.1;  // of the stick's way
    CHECK(look.turn(0.0, kAtRest, kFrame) == 0.0);
    constexpr double kStall = 3.0;    // seconds
    constexpr double kLittle = 0.25;  // radians
    CHECK(look.turn(0.0, 1.0, kStall) < kLittle);
}

TEST(view_is_changed_once_after_getting_into_a_machine) {
    constexpr double kSoon = 0.3;  // seconds
    constexpr double kLater = 1.0;
    dtvr::stereo::CabEntry entry;
    CHECK(!entry.update(false, true, false, std::nullopt, 0.0));  // never walked
    CHECK(!entry.update(true, false, false, std::nullopt, 0.0));
    CHECK(!entry.update(false, true, false, std::nullopt, kSoon));
    CHECK(entry.update(false, true, false, std::nullopt, kSoon + kLater));
    CHECK(!entry.update(false, true, false, std::nullopt, kLater + kLater));
    // The game goes to the cab view by itself.
    CHECK(!entry.update(true, false, false, std::nullopt, 0.0));
    CHECK(!entry.update(false, true, true, std::nullopt, kSoon));
    CHECK(!entry.update(false, true, false, std::nullopt, kSoon + kLater));
    // On the dirt bike, which is no machine to the game's camera, the walker may be lost: no change of view.
    CHECK(!entry.update(true, false, false, std::nullopt, 0.0));
    CHECK(!entry.update(false, false, false, std::nullopt, kLater));
    CHECK(!entry.update(false, false, false, std::nullopt, kLater + kLater));
}

TEST(view_is_changed_at_once_when_the_game_tells_its_view) {
    constexpr double kFrame = 0.007;  // seconds
    dtvr::stereo::CabEntry entry;
    // The game shows its chase view in the first frame seated: the key at once.
    CHECK(!entry.update(true, false, false, std::nullopt, 0.0));
    CHECK(entry.update(false, true, false, false, kFrame));
    CHECK(!entry.update(false, true, false, false, 2 * kFrame));
    // The game shows the cab view it remembers: never the key, though the view is not at the seat yet.
    CHECK(!entry.update(true, false, false, std::nullopt, 1.0));
    CHECK(!entry.update(false, true, false, true, 1.0 + kFrame));
    CHECK(!entry.update(false, true, false, true, 2.0));
    CHECK(!entry.update(false, true, false, false, 2.0 + kFrame));  // the player pressed C for the chase view
}
