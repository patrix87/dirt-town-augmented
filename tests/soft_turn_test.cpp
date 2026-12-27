// soft_turn_test.cpp - the view turning softly after the player's turning, and how softly the camera follows at all.
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include "common/geometry.h"
#include "common/settings.h"
#include "common/soft_turn.h"
#include "stereo/game_camera.h"
#include "stereo/walk_view.h"
#include "test.h"

using dtvr::SoftTurn;
using dtvr::strengthOf;

namespace {

constexpr std::array<double, 4> kRates{72.0, 90.0, 120.0, 144.0};  // frames a second
constexpr double kDegree = std::numbers::pi / 180.0;
constexpr double kExact = 1e-9;
constexpr double kFrame = 1.0 / 90.0;  // seconds

// How far the view is behind after a second of a steady turn, degrees.
double behindAt(double degreesPerSecond, double rate, double strength) {
    SoftTurn turn;
    double game = 0.0;
    double shown = turn.update(game, 0.0, strength);
    for (int i = 0; i < static_cast<int>(rate); i++) {
        game += degreesPerSecond * kDegree / rate;
        shown = turn.update(game, 1.0 / rate, strength);
    }
    return (game - shown) / kDegree;
}

}  // namespace

TEST(a_steady_turn_is_trailed_a_little_the_same_at_every_rate) {
    constexpr double kSlow = 30.0;  // degrees a second
    constexpr double kQuick = 120.0;
    constexpr double kTrails = 2.9;  // degrees: 0.10 s of the slow one
    constexpr double kAbout = 0.4;
    constexpr double kMost = 9.0;  // degrees: a quick one trails by less than its time
    constexpr double kLight = strengthOf(25);
    for (const double rate : kRates) {
        CHECK_NEAR(behindAt(kSlow, rate, 1.0), kTrails, kAbout);
    }
    CHECK(behindAt(kSlow, kRates[1], kLight) < behindAt(kSlow, kRates[1], 1.0));
    CHECK(behindAt(kSlow, kRates[1], strengthOf(dtvr::kMostCameraSmoothing)) > behindAt(kSlow, kRates[1], 1.0));
    CHECK(behindAt(kQuick, kRates[1], 1.0) < kMost);
}

TEST(when_the_turn_stops_the_view_comes_to_it_and_not_past_it) {
    constexpr double kStart = 3.0;    // radians: across the half turn, where angles go around
    constexpr double kTurned = 0.02;  // radians a frame
    constexpr int kTurning = 30;      // frames
    constexpr int kStopped = 540;     // frames
    constexpr double kSettled = 0.1 * kDegree;
    for (const double strength : {0.5, 1.0, 2.0, 8.0}) {
        SoftTurn turn;
        double game = kStart;
        static_cast<void>(turn.update(game, 0.0, strength));
        double before = game;
        for (int i = 0; i < kTurning; i++) {
            game = std::remainder(game + kTurned, 2.0 * std::numbers::pi);
            before = turn.update(game, kFrame, strength);
        }
        for (int i = 0; i < kStopped; i++) {
            const double shown = turn.update(game, kFrame, strength);
            CHECK(shown <= game + kExact && shown >= before - kExact);
            before = shown;
        }
        CHECK_NEAR(before, game, kSettled);
    }
}

TEST(without_smoothing_and_after_a_jump_the_turn_is_the_games) {
    SoftTurn turn;
    CHECK(turn.update(1.0, 0.0, 0.0) == 1.0);
    constexpr double kNext = 1.2;  // radians
    constexpr double kThird = 1.3;
    constexpr double kJump = kThird + 50.0 * kDegree;
    CHECK(turn.update(kNext, kFrame, 0.0) == kNext);
    CHECK(turn.update(kThird, kFrame, 1.0) < kThird);  // turned on while it turns
    CHECK(turn.update(kJump, kFrame, 1.0) == kJump);
    CHECK(turn.update(1.0, 1.0, 1.0) == 1.0);  // after a pause
}

TEST(on_foot_each_smoothing_is_its_own) {
    const dtvr::Pose walker{};
    dtvr::Pose stepped = walker;
    constexpr double kKerb = 0.2;  // metres
    stepped.place.y = kKerb;
    dtvr::stereo::GameCamera game{};
    dtvr::stereo::GameCamera turned = game;
    constexpr float kTurned = 0.1f;  // radians
    turned.yaw = kTurned;
    const auto after = [&](double movement, double turning) {
        dtvr::stereo::WalkView view;
        view.setSmoothing(movement, turning);
        static_cast<void>(view.camera(game, walker, 0.0, std::nullopt, kFrame));
        return view.camera(turned, stepped, 0.0, std::nullopt, kFrame);
    };
    const double eyes = dtvr::stereo::WalkView::kEyes.y;
    CHECK_NEAR(after(0.0, 0.0).position[1], eyes + kKerb, kExact);
    CHECK(after(0.0, 0.0).yaw == turned.yaw);
    CHECK_NEAR(after(0.0, 1.0).position[1], eyes + kKerb, kExact);
    CHECK(after(0.0, 1.0).yaw < kTurned / 2.0f);
    CHECK(after(1.0, 0.0).position[1] < eyes + kKerb / 2.0);
    CHECK(after(1.0, 0.0).yaw == turned.yaw);
}

TEST(how_softly_the_camera_follows_is_kept_for_each_mode) {
    using dtvr::PlayMode;
    CHECK(strengthOf(0) == 0.0);  // the game's own, exactly
    CHECK_NEAR(strengthOf(50), 2.0, kExact);
    CHECK_NEAR(strengthOf(100), 8.0, kExact);
    constexpr int kMovement = 80;  // percent
    constexpr int kTurning = 15;   // percent
    dtvr::Settings settings;
    CHECK(settings.modes[PlayMode::desktop].smoothTurning == 0);
    settings.modes[PlayMode::vr].smoothMovement = kMovement;
    settings.modes[PlayMode::desktop].smoothTurning = kTurning;
    const dtvr::Settings kept = dtvr::parseSettings(dtvr::formatSettings(settings));
    CHECK(kept.modes[PlayMode::vr].smoothMovement == kMovement);
    CHECK(kept.modes[PlayMode::vr].smoothTurning == settings.modes[PlayMode::vr].smoothTurning);
    CHECK(kept.modes[PlayMode::desktop].smoothMovement == settings.modes[PlayMode::desktop].smoothMovement);
    CHECK(kept.modes[PlayMode::desktop].smoothTurning == kTurning);
    const dtvr::Settings read =
        dtvr::parseSettings("smooth_camera_movement_vr = strong\nsmooth_camera_turning_vr = 400\n");
    CHECK(read.modes[PlayMode::vr].smoothMovement == dtvr::Settings{}.modes[PlayMode::vr].smoothMovement);
    CHECK(read.modes[PlayMode::vr].smoothTurning == dtvr::kMostCameraSmoothing);
}
