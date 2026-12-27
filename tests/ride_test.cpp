// ride_test.cpp - the view from the rider's eyes on the dirt bike, and the rider among the figures drawn.
#include <array>
#include <cmath>
#include <optional>
#include "common/geometry.h"
#include "common/ride_fall.h"
#include "stereo/figure_finder.h"
#include "stereo/game_camera.h"
#include "stereo/walk_view.h"
#include "test.h"

using dtvr::Pose;
using dtvr::RideFall;
using dtvr::Vector3;
using dtvr::stereo::GameCamera;
using dtvr::stereo::offRole;
using dtvr::stereo::Role;
using dtvr::stereo::WalkView;

namespace {

constexpr std::array<double, 4> kRates{72.0, 90.0, 120.0, 144.0};  // frames a second
constexpr double kDegree = 3.14159265358979323846 / 180.0;
constexpr double kExact = 1e-6;
constexpr double kFrame = 1.0 / 90.0;  // seconds
constexpr Vector3 kEyes = WalkView::kRiderEyes;

// The rider's eyes above the wheels, straight up from the ground, metres.
double eyesUp(double lean) {
    WalkView view;
    return view.ride(GameCamera{}, {.place = {}, .turn = dtvr::aboutBack(lean)}).position[1];
}

}  // namespace

TEST(the_riders_view_is_level_and_leans_in_place_only) {
    WalkView view;
    GameCamera game{};
    game.yaw = 0.5F;
    constexpr float kGamesRoll = 0.3F;
    constexpr float kGamesPitch = -0.4F;
    game.roll = kGamesRoll;
    game.pitch = kGamesPitch;
    const Pose rider{.place = {10.0, 2.0, 5.0}, .turn = dtvr::aboutBack(30.0 * kDegree)};
    const GameCamera eyes = view.ride(game, rider);
    CHECK(view.rides());
    CHECK(eyes.roll == 0.0F && eyes.pitch == 0.0F);
    CHECK_NEAR(eyes.yaw, game.yaw, kExact);  // turned by the player, as on foot
    CHECK_NEAR(eyes.position[1], 2.0 + kEyes.y * std::cos(30.0 * kDegree), kExact);
    CHECK_NEAR(std::fabs(eyes.position[0] - 10.0), kEyes.y * std::sin(30.0 * kDegree), kExact);
    CHECK_NEAR(eyes.position[2], 5.0 + kEyes.z, kExact);  // behind the rider's middle
    CHECK_NEAR(eyesUp(0.0), kEyes.y, kExact);
}

// In place with the bike in the very frame, however it shakes: nothing of it is smoothed.
TEST(the_riders_view_does_not_shake_against_the_bike) {
    WalkView view;
    constexpr int kFrames = 100;
    for (int i = 0; i < kFrames; i++) {
        const Pose rider{.place = {0.0, i % 3 * 0.1, -0.2 * i}, .turn = dtvr::aboutBack((i % 5 - 2) * 0.1)};
        const GameCamera eyes = view.ride(GameCamera{}, rider);
        const Vector3 fromBike =
            rotate(inverse(rider.turn), Vector3{eyes.position[0], eyes.position[1], eyes.position[2]} - rider.place);
        CHECK_NEAR(fromBike.x, 0.0, kExact);
        CHECK_NEAR(fromBike.y, kEyes.y, kExact);
        CHECK_NEAR(fromBike.z, kEyes.z, kExact);
    }
}

TEST(on_and_off_the_bike) {
    WalkView view;
    const Pose feet{.place = {1.0, 0.0, 0.0}, .turn = {}};
    const Pose rider{.place = {2.0, 0.2, 0.0}, .turn = {}};
    static_cast<void>(view.camera(GameCamera{}, feet, 0.0, std::nullopt, kFrame));
    CHECK(!view.rides());
    CHECK_NEAR(view.ride(GameCamera{}, rider).position[0], 2.0, kExact);
    CHECK(view.rides() && view.walker() &&
          dtvr::stereo::isSame(view.walker().value_or(feet), rider));  // the figure left out
    // Off it, the walker's eyes are at once above the feet.
    const GameCamera down = view.camera(GameCamera{}, feet, 0.0, std::nullopt, kFrame);
    CHECK(!view.rides());
    CHECK_NEAR(down.position[0], 1.0, kExact);
    CHECK_NEAR(down.position[1], WalkView::kEyes.y, kExact);
    static_cast<void>(view.camera(GameCamera{}, std::nullopt));
    CHECK(!view.rides() && !view.walker());
}

TEST(the_rider_is_the_figure_drawn_where_the_table_has_it) {
    const Pose camera{.place = {0.0, 3.0, 6.0}, .turn = {}};
    const Pose rider{.place = {0.5, 0.2, 0.1}, .turn = dtvr::aboutBack(0.2)};
    CHECK(offRole(Role::rider, rider, camera, rider).has_value());
    Pose beside = rider;
    constexpr double kCentimetre = 0.01;
    beside.place.x += kCentimetre;
    CHECK(!offRole(Role::rider, beside, camera, rider));
    CHECK(!offRole(Role::rider, rider, camera));  // no rider in the table
}

TEST(a_bike_on_its_side_is_told_and_a_turn_or_a_jump_is_not) {
    constexpr double kFast = 8.0;               // metres a second
    constexpr double kHigh = 3.0;               // metres
    constexpr double kHard = 55.0 * kDegree;    // a hard turn's lean
    constexpr double kOver = 120.0 * kDegree;   // in the air
    constexpr double kOnSide = 85.0 * kDegree;  // on the ground
    constexpr double kUpAgain = 45.0 * kDegree;
    constexpr double kFewFrames = 0.03;  // seconds
    for (const double rate : kRates) {
        const double frame = 1.0 / rate;
        const int second = static_cast<int>(rate);
        RideFall fall;
        bool fell = false;
        for (int i = 0; i < second; i++) {  // a hard turn
            fell = fell || fall.update({0.0, 0.0, -kFast * i * frame}, kHard, frame);
        }
        for (int i = 0; i < second; i++) {  // over in the air, fast
            fell = fell || fall.update({0.0, kHigh, -kFast * i * frame}, kOver, frame);
        }
        CHECK(!fell);
        int frames = 0;
        while (!fall.update({}, kOnSide, frame) && frames < second) {
            frames++;
        }
        CHECK_NEAR(frames * frame, RideFall::kLasting, kFewFrames);
        CHECK(fall.update({}, kHard, frame));      // not up yet
        CHECK(!fall.update({}, kUpAgain, frame));  // up again
    }
}
