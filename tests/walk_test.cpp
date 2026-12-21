// walk_test.cpp - first person on foot: finding the walker, the view from the eyes, and getting into the cab view.
#include "test.h"
#include <optional>
#include "stereo/cab_entry.h"
#include "stereo/figure_finder.h"
#include "stereo/game_camera.h"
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

TEST(walking_view_tilts_with_the_player_only_as_an_option) {
    constexpr float kDown = -0.3f;  // radians: the game's camera behind the walker looks down
    constexpr float kTilt = 0.2f;
    constexpr float kHill = -0.25f;  // the game's camera over a hill behind the walker, looking down more
    constexpr float kClose = 1e-6f;
    const Pose walker{};
    GameCamera game{};
    game.pitch = kDown;
    dtvr::stereo::WalkView view;
    CHECK(view.camera(game, walker).pitch == 0.0f);
    view.lookUpAndDown(true);
    CHECK_NEAR(view.camera(game, walker, true).pitch, 0.0f, kClose);  // where the walk began is level
    game.pitch = kDown + kTilt;
    CHECK_NEAR(view.camera(game, walker, true).pitch, kTilt, kClose);  // the player tilted it
    game.pitch = kDown + kTilt + kHill;
    CHECK_NEAR(view.camera(game, walker, false).pitch, kTilt, kClose);  // the game did, by itself: not followed
    view.level();
    CHECK_NEAR(view.camera(game, walker).pitch, 0.0f, kClose);
    view.lookUpAndDown(false);
    CHECK(view.camera(game, walker, true).pitch == 0.0f);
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
