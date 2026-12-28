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

namespace {

constexpr std::array<double, 4> kRates{72.0, 90.0, 120.0, 144.0};  // frames a second
constexpr double kDegree = std::numbers::pi / 180.0;
constexpr double kExact = 1e-9;
constexpr double kFrame = 1.0 / 90.0;  // seconds

// How far the view is behind after a second of a steady turn, degrees.
double behindAt(double degreesPerSecond, double rate, double time) {
    SoftTurn turn;
    double game = 0.0;
    double shown = turn.update(game, 0.0, time);
    for (int i = 0; i < static_cast<int>(rate); i++) {
        game += degreesPerSecond * kDegree / rate;
        shown = turn.update(game, 1.0 / rate, time);
    }
    return (game - shown) / kDegree;
}

}  // namespace

// The drag of a fluid head: the view trails by the player's time, whatever the speed and the frame rate. Until 1.2.2 a
// quick turn trailed by less than its share, which felt as the mouse's acceleration does.
TEST(a_steady_turn_is_trailed_by_its_time_at_every_speed_and_rate) {
    constexpr double kTrails = 0.001;  // of the way that is trailed
    for (const double rate : kRates) {
        for (const double time : {0.05, 0.1, 0.2}) {         // seconds
            for (const double speed : {5.0, 30.0, 300.0}) {  // degrees a second
                CHECK_NEAR(behindAt(speed, rate, time) / (speed * time), 1.0, kTrails);
            }
        }
    }
}

// So a turn made twice as fast is shown twice as fast in every frame: no acceleration of its own.
TEST(a_turn_twice_as_fast_is_shown_twice_as_fast) {
    constexpr double kTime = 0.2;  // seconds
    constexpr int kFrames = 120;
    SoftTurn slow;
    SoftTurn quick;
    static_cast<void>(slow.update(0.0, 0.0, kTime));
    static_cast<void>(quick.update(0.0, 0.0, kTime));
    for (int i = 1; i <= kFrames; i++) {
        const double hand = 0.4 * std::sin(i * 0.07);  // radians
        const double shown = slow.update(hand, kFrame, kTime);
        CHECK_NEAR(quick.update(2.0 * hand, kFrame, kTime), 2.0 * shown, kExact);
    }
}

// A turn that goes over from one angle into the other, as behind the player at level: together they go on evenly.
TEST(two_angles_that_take_over_from_each_other_go_on_as_one) {
    constexpr double kTime = 0.3;     // seconds
    constexpr double kTurned = 0.01;  // radians a frame
    constexpr int kHalf = 100;        // frames
    SoftTurn below;
    SoftTurn above;
    SoftTurn whole;
    for (int i = 0; i < 2 * kHalf; i++) {
        const double angle = (i - kHalf) * kTurned;
        const double shown =
            below.update(std::min(angle, 0.0), kFrame, kTime) + above.update(std::max(angle, 0.0), kFrame, kTime);
        CHECK_NEAR(shown, whole.update(angle, kFrame, kTime), kExact);
    }
}

TEST(when_the_turn_stops_the_view_comes_to_it_and_not_past_it) {
    constexpr double kStart = 3.0;    // radians: across the half turn, where angles go around
    constexpr double kTurned = 0.02;  // radians a frame
    constexpr int kTurning = 30;      // frames
    constexpr int kStopped = 540;     // frames
    constexpr double kSettled = 0.1 * kDegree;
    for (const double time : {0.05, 0.1, 0.3, 1.0}) {  // seconds
        SoftTurn turn;
        double game = kStart;
        static_cast<void>(turn.update(game, 0.0, time));
        double before = game;
        for (int i = 0; i < kTurning; i++) {
            game = std::remainder(game + kTurned, 2.0 * std::numbers::pi);
            before = turn.update(game, kFrame, time);
        }
        for (int i = 0; i < kStopped; i++) {
            const double shown = turn.update(game, kFrame, time);
            CHECK(shown <= game + kExact && shown >= before - kExact);
            before = shown;
        }
        CHECK_NEAR(before, game, kSettled);
    }
}

TEST(without_smoothing_and_after_a_jump_the_turn_is_the_games) {
    SoftTurn turn;
    CHECK(turn.update(1.0, 0.0, 0.0) == 1.0);
    constexpr double kTime = 0.1;  // seconds
    constexpr double kNext = 1.2;  // radians
    constexpr double kThird = 1.3;
    constexpr double kJump = kThird + 50.0 * kDegree;
    CHECK(turn.update(kNext, kFrame, 0.0) == kNext);
    CHECK(turn.update(kThird, kFrame, kTime) < kThird);  // turned on while it turns
    CHECK(turn.update(kJump, kFrame, kTime) == kJump);
    CHECK(turn.update(1.0, 1.0, kTime) == 1.0);  // after a pause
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
    constexpr double kTime = 0.1;  // seconds
    const double eyes = dtvr::stereo::WalkView::kEyes.y;
    CHECK_NEAR(after(0.0, 0.0).position[1], eyes + kKerb, kExact);
    CHECK(after(0.0, 0.0).yaw == turned.yaw);
    CHECK_NEAR(after(0.0, kTime).position[1], eyes + kKerb, kExact);
    CHECK(after(0.0, kTime).yaw < kTurned / 2.0f);
    CHECK(after(kTime, 0.0).position[1] < eyes + kKerb / 2.0);
    CHECK(after(kTime, 0.0).yaw == turned.yaw);
}

TEST(each_damping_is_kept_for_each_mode_and_used_where_it_belongs) {
    using dtvr::PlayMode;
    // Every one another number, to see each come back in its place.
    dtvr::Settings settings;
    constexpr int kFirst = 100;  // milliseconds
    int next = kFirst;
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        for (const dtvr::DampingSetting &damping : dtvr::kDampings) {
            settings.modes[mode].*damping.field = next++;
        }
    }
    const dtvr::Settings kept = dtvr::parseSettings(dtvr::formatSettings(settings));
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        for (const dtvr::DampingSetting &damping : dtvr::kDampings) {
            CHECK(kept.modes[mode].*damping.field == settings.modes[mode].*damping.field);
        }
    }
    const dtvr::ModeSettings &inVr = kept.modes[PlayMode::vr];
    CHECK_NEAR(dtvr::firstPersonDamping(inVr, false).turn, 0.100, kExact);
    CHECK_NEAR(dtvr::firstPersonDamping(inVr, false).bump, 0.101, kExact);
    CHECK_NEAR(dtvr::firstPersonDamping(inVr, true).turn, 0.102, kExact);
    CHECK_NEAR(dtvr::firstPersonDamping(inVr, true).bump, 0.103, kExact);
    CHECK_NEAR(dtvr::thirdPersonDamping(inVr, false).turn, 0.104, kExact);
    CHECK_NEAR(dtvr::thirdPersonDamping(inVr, false).bump, 0.105, kExact);
    CHECK_NEAR(dtvr::thirdPersonDamping(inVr, true).turn, 0.106, kExact);
    CHECK_NEAR(dtvr::thirdPersonDamping(inVr, true).bump, 0.107, kExact);
    // The percents of 1.1.0 to 1.2.2 were no times: passed over.
    const dtvr::Settings read =
        dtvr::parseSettings("smooth_camera_movement_vr = 80\nbump_damping_third_person_driving_desktop = much\n"
                            "turn_damping_first_person_driving_vr = 9000\n");
    const dtvr::Settings defaults;
    CHECK(read.modes[PlayMode::vr].footBump == defaults.modes[PlayMode::vr].footBump);
    CHECK(read.modes[PlayMode::desktop].driveBumpBehind == defaults.modes[PlayMode::desktop].driveBumpBehind);
    CHECK(read.modes[PlayMode::vr].driveTurn == dtvr::kMostTurnDamping);
}
