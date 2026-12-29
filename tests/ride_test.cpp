// ride_test.cpp - the view from the rider's eyes on the dirt bike, and the rider among the figures drawn.
#include <array>
#include <cmath>
#include <optional>
#include "common/even_turn.h"
#include "common/geometry.h"
#include "common/ride_fall.h"
#include "stereo/figure_finder.h"
#include "stereo/game_camera.h"
#include "stereo/walk_view.h"
#include "test.h"

using dtvr::PlayMode;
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
const Vector3 kEyes = WalkView::kRiderEyes[PlayMode::vr];

// The rider's eyes above the wheels, straight up from the ground, metres.
double eyesUp(double lean) {
    WalkView view;
    return view.ride(GameCamera{}, {.rider = {.place = {}, .turn = dtvr::aboutBack(lean)}}).position[1];
}

}  // namespace

// The bike's turn counts once, whether the game's camera turns with the bike too or not (its own setting).
TEST(the_riders_view_turns_with_the_bike_and_not_with_the_games_camera) {
    constexpr double kLookRight = 0.25;  // radians, the player's
    constexpr double kBikeRight = 0.75;
    for (const bool follows : {false, true}) {
        WalkView view;
        GameCamera game{};
        const Pose rider{.place = {}, .turn = dtvr::aboutUp(-kBikeRight)};
        static_cast<void>(view.ride(game, {.rider = {}, .turn = kLookRight}));
        game.yaw = static_cast<float>(follows ? kBikeRight + kLookRight : kLookRight);
        CHECK_NEAR(view.ride(game, {.rider = rider}).yaw, kBikeRight + kLookRight, kExact);
        view.level();
        CHECK_NEAR(view.ride(game, {.rider = rider}).yaw, kBikeRight, kExact);
    }
}

// Getting on and off, with the damping and the evening out of the headset: the view is where it stays in the first
// frame. A swing round of the world would make one sick, also a small one, which could be taken for the player's turn.
TEST(getting_on_and_off_the_bike_is_a_cut_and_no_swing) {
    constexpr double kDamped = 0.3;  // seconds
    constexpr dtvr::TurnFrame kTimes{.shown = kFrame, .game = kFrame};
    for (const double apart : {10.0 * kDegree, 30.0 * kDegree, 120.0 * kDegree}) {
        WalkView view;
        view.setSmoothing(0.0, kDamped);
        view.lookUpAndDown(true);
        GameCamera game{};  // looks ahead, where the bike does not
        constexpr double kUp = 0.2;
        const Pose rider{.place = {}, .turn = dtvr::aboutUp(-apart)};
        static_cast<void>(view.camera(game, Pose{}, kUp, kTimes, kFrame));
        for (int i = 0; i < 3; i++) {
            const GameCamera eyes = view.ride(game, {.rider = rider}, 0.0, kTimes, kFrame);
            CHECK_NEAR(eyes.yaw, apart, kExact);
            CHECK_NEAR(eyes.pitch, 0.0, kExact);
        }
        static_cast<void>(view.ride(game, {.rider = rider, .turn = 1.0}, kUp, kTimes, kFrame));
        for (int i = 0; i < 3; i++) {
            const GameCamera eyes = view.camera(game, Pose{}, 0.0, kTimes, kFrame);
            CHECK_NEAR(eyes.yaw, 0.0, kExact);
            CHECK_NEAR(eyes.pitch, 0.0, kExact);
        }
        // On again, or up again after a fall seen from behind: nothing of the last ride's turning is kept.
        CHECK_NEAR(view.ride(game, {.rider = rider}, 0.0, kTimes, kFrame).yaw, apart, kExact);
        static_cast<void>(view.ride(game, {.rider = rider, .turn = 1.0}, 0.0, kTimes, kFrame));
        static_cast<void>(view.camera(game, std::nullopt));
        CHECK_NEAR(view.ride(game, {.rider = rider}, 0.0, kTimes, kFrame).yaw, apart, kExact);
    }
}

// Whatever turned the view before: the player on foot with the mouse, the game's camera with "Camera turns with the
// machine" on or off, the frames behind the bike until its rider is known, or a ride that ended elsewhere.
TEST(getting_on_looks_ahead_of_the_bike_wherever_the_player_looked) {
    constexpr double kDamped = 0.3;  // seconds
    constexpr dtvr::TurnFrame kTimes{.shown = kFrame, .game = kFrame};
    constexpr double kBike = 100.0 * kDegree;
    constexpr double kAside = -70.0 * kDegree;
    constexpr int kFew = 5;
    const Pose rider{.place = {}, .turn = dtvr::aboutUp(-kBike)};
    for (const bool cameraFollows : {false, true}) {
        WalkView view;
        view.setSmoothing(0.0, kDamped);
        GameCamera game{};
        for (int i = 0; i < kFew; i++) {  // on foot, turned aside to the bike
            game.yaw = static_cast<float>(kAside * i / (kFew - 1));
            static_cast<void>(view.camera(game, Pose{}, 0.0, kTimes, kFrame));
        }
        for (int i = 0; i < kFew; i++) {  // seen from behind for a moment
            CHECK(view.camera(game, std::nullopt, 0.0, kTimes, kFrame).yaw == game.yaw);
        }
        for (int i = 0; i < kFew; i++) {
            game.yaw = static_cast<float>(cameraFollows ? kBike : kAside);
            CHECK_NEAR(view.ride(game, {.rider = rider}, 0.0, kTimes, kFrame).yaw, kBike, kExact);
        }
        // Got off, and on another that lies nearly upside down: its own heading, not the last one's.
        static_cast<void>(view.camera(game, Pose{}, 0.0, kTimes, kFrame));
        const Pose over{.place = {}, .turn = dtvr::aboutUp(kBike) * dtvr::aboutBack(150.0 * kDegree)};
        CHECK_NEAR(view.ride(game, {.rider = over}, 0.0, kTimes, kFrame).yaw, -kBike, kExact);
    }
}

// A tap of the game's Look behind on the bike (WalkView::level): ahead of the bike at once, whether the game's camera
// goes there too or stays aside.
TEST(a_tap_on_the_bike_looks_ahead_of_it_at_once) {
    constexpr double kDamped = 0.3;  // seconds
    constexpr dtvr::TurnFrame kTimes{.shown = kFrame, .game = kFrame};
    constexpr double kBike = 100.0 * kDegree;
    constexpr double kAside = 0.02;  // radians a frame, of the player's
    constexpr double kUp = 0.01;
    constexpr int kFrames = 60;
    const Pose rider{.place = {}, .turn = dtvr::aboutUp(-kBike)};
    WalkView view;
    view.setSmoothing(0.0, kDamped);
    view.lookUpAndDown(true);
    GameCamera eyes;
    for (int i = 0; i < kFrames; i++) {
        eyes = view.ride({}, {.rider = rider, .turn = kAside}, kUp, kTimes, kFrame);
    }
    CHECK(eyes.yaw > kBike + kAside && eyes.pitch > kUp);
    view.level();
    for (int i = 0; i < kFrames; i++) {
        eyes = view.ride({}, {.rider = rider}, 0.0, kTimes, kFrame);
        CHECK_NEAR(eyes.yaw, kBike, kExact);
        CHECK_NEAR(eyes.pitch, 0.0, kExact);
    }
}

// The bike's turning and the player's go through the same evening out and damping: in a long bend the view trails the
// bike by the damping's time and the evening out's, and comes to rest ahead of it.
TEST(the_bikes_turning_is_damped_as_the_players_is) {
    constexpr double kSpeed = 120.0 * kDegree;  // radians a second
    constexpr double kDamped = 0.05;            // seconds, the default in VR
    constexpr double kClose = 0.2 * kDegree;
    constexpr double kTrail = kSpeed * (kDamped + dtvr::EvenTurn::kBehind);  // 8.4 degrees
    for (const double rate : kRates) {
        const double frame = 1.0 / rate;
        const dtvr::TurnFrame times{.shown = frame, .game = frame};
        for (const bool level : {true, false}) {
            WalkView view;
            view.setSmoothing(0.0, kDamped);
            double bike = 0.0;
            const auto next = [&](double bikes, double players) {
                bike += bikes;
                const Pose rider{.place = {}, .turn = dtvr::aboutUp(-bike)};
                const GameCamera eyes =
                    view.ride(GameCamera{}, {.rider = rider, .level = level, .turn = players}, 0.0, times, frame);
                return std::remainder(eyes.yaw - bike, 360.0 * kDegree);
            };
            const int seconds = static_cast<int>(4.0 * rate);  // more than once round
            double trail = 0.0;
            for (int i = 0; i < seconds; i++) {
                trail = next(kSpeed * frame, 0.0);
            }
            CHECK_NEAR(trail, -kTrail, kClose);
            for (int i = 0; i < seconds; i++) {
                trail = next(0.0, 0.0);
            }
            CHECK_NEAR(trail, 0.0, kClose);
            constexpr double kTurn = 0.3;  // radians, the player's
            const double first = next(0.0, kTurn);
            CHECK(first >= 0.0 && first < kTurn);
            for (int i = 0; i < seconds; i++) {
                trail = next(0.0, 0.0);
            }
            CHECK_NEAR(trail, kTurn, kClose);
        }
    }
}

// TEMPORARY, with WalkView::switchBikeDamping: followed directly the bike is not trailed at all, the player's turning
// is still damped, and switching in a bend is a cut.
TEST(the_bikes_turning_can_be_followed_directly_to_compare) {
    constexpr double kBendStep = 120.0 * kDegree * kFrame;  // radians a frame
    constexpr double kDamped = 0.05;                        // seconds
    constexpr dtvr::TurnFrame kTimes{.shown = kFrame, .game = kFrame};
    constexpr double kFloat = 1e-5;
    constexpr double kTrails = 8.0 * kDegree;
    constexpr double kTurn = 0.3;  // radians
    constexpr int kFrames = 400;   // more than once round
    WalkView view;
    view.setSmoothing(0.0, kDamped);
    double bike = 0.0;
    const auto next = [&](double turn) {
        bike += kBendStep;
        const Pose rider{.place = {}, .turn = dtvr::aboutUp(-bike)};
        const double yaw = view.ride(GameCamera{}, {.rider = rider, .turn = turn}, 0.0, kTimes, kFrame).yaw;
        return std::remainder(yaw - bike, 360.0 * kDegree);
    };
    double trail = 0.0;
    for (int i = 0; i < kFrames; i++) {
        trail = next(0.0);
    }
    CHECK(trail < -kTrails);
    CHECK(!view.switchBikeDamping());
    for (int i = 0; i < kFrames; i++) {
        CHECK_NEAR(next(0.0), 0.0, kFloat);
    }
    const double first = next(kTurn);
    CHECK(first >= 0.0 && first < kTurn);
    for (int i = 0; i < kFrames; i++) {
        trail = next(0.0);
    }
    CHECK_NEAR(trail, kTurn, kFloat);
    CHECK(view.switchBikeDamping());
    CHECK_NEAR(next(0.0), kTurn, kFloat);
}

// A flip that is a little aslant, slow or fast, with the damping: the level view does not spin round as the bike is
// over, and the one that turns over with the bike stays with it.
TEST(a_flip_does_not_spin_the_riders_view) {
    constexpr double kAslant = 5.0 * kDegree;
    constexpr double kDamped = 0.05;  // seconds
    constexpr dtvr::TurnFrame kTimes{.shown = kFrame, .game = kFrame};
    for (const int step : {1, 4, 9}) {  // degrees a frame
        for (const int way : {1, -1}) {
            WalkView level;
            WalkView whole;
            level.setSmoothing(0.0, kDamped);
            whole.setSmoothing(0.0, kDamped);
            double lastYaw = 0.0;
            for (int degrees = 0; degrees <= 720; degrees += step) {
                const dtvr::Rotation turn = dtvr::aboutBack(kAslant) * dtvr::aboutRight(way * degrees * kDegree);
                const Pose rider{.place = {}, .turn = turn};
                constexpr double kMost = 20.0 * kDegree;  // from straight ahead
                constexpr double kMostStep = 5.0 * kDegree;
                const double yaw = level.ride(GameCamera{}, {.rider = rider}, 0.0, kTimes, kFrame).yaw;
                CHECK(std::fabs(yaw) < kMost && std::fabs(yaw - lastYaw) < kMostStep);
                lastYaw = yaw;
                const GameCamera eyes = whole.ride(GameCamera{}, {.rider = rider, .level = false}, 0.0, kTimes, kFrame);
                const Vector3 seen = rotate(inverse(turn) * dtvr::stereo::turnOf(eyes), dtvr::kForward);
                constexpr double kNear = 6.0 * kDegree;  // the turning it trails
                CHECK(std::acos(std::fmin(-seen.z, 1.0)) < kNear);
            }
        }
    }
}

TEST(the_riders_view_is_level_and_leans_in_place_only) {
    WalkView view;
    GameCamera game{};
    game.yaw = 0.5F;
    constexpr float kGamesRoll = 0.3F;
    constexpr float kGamesPitch = -0.4F;
    game.roll = kGamesRoll;
    game.pitch = kGamesPitch;
    const Pose rider{.place = {10.0, 2.0, 5.0}, .turn = dtvr::aboutBack(30.0 * kDegree)};
    const GameCamera eyes = view.ride(game, {.rider = rider});
    CHECK(view.rides());
    CHECK(eyes.roll == 0.0F && eyes.pitch == 0.0F);
    CHECK_NEAR(eyes.yaw, 0.0, kExact);  // faces ahead on entry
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
        const GameCamera eyes = view.ride(GameCamera{}, {.rider = rider});
        const Vector3 fromBike =
            rotate(inverse(rider.turn), Vector3{eyes.position[0], eyes.position[1], eyes.position[2]} - rider.place);
        CHECK_NEAR(fromBike.x, 0.0, kExact);
        CHECK_NEAR(fromBike.y, kEyes.y, kExact);
        CHECK_NEAR(fromBike.z, kEyes.z, kExact);
    }
}

// Level Horizon off: the view leans, climbs and dips with the bike, wherever the player looks, and turns with it.
TEST(the_riders_view_leans_with_the_bike_when_the_horizon_is_not_level) {
    constexpr double kLean = 30.0 * kDegree;
    constexpr double kClimb = 20.0 * kDegree;
    constexpr double kBikeTurned = 1.0;  // radians
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        const auto seen = [mode](const dtvr::Rotation &bike, double yaw) {
            WalkView view;
            return view.ride(
                GameCamera{},
                {.rider = {.place = {}, .turn = bike}, .mode = mode, .level = false, .turn = yaw - kBikeTurned});
        };
        const dtvr::Rotation turned = dtvr::aboutUp(-kBikeTurned);
        const GameCamera ahead = seen(turned * dtvr::aboutBack(kLean), kBikeTurned);
        CHECK_NEAR(ahead.yaw, kBikeTurned, kExact);
        CHECK_NEAR(ahead.roll, kLean, kExact);
        CHECK_NEAR(ahead.pitch, 0.0, kExact);
        const GameCamera climbs = seen(turned * dtvr::aboutRight(kClimb), kBikeTurned);
        CHECK_NEAR(climbs.pitch, kClimb, kExact);
        CHECK_NEAR(climbs.roll, 0.0, kExact);
        // Looking to the right as the bike leans: the lean is a tilt up or down there.
        const GameCamera aside = seen(turned * dtvr::aboutBack(kLean), kBikeTurned + 90.0 * kDegree);
        CHECK_NEAR(aside.pitch, kLean, kExact);
        CHECK_NEAR(aside.roll, 0.0, kExact);
        CHECK_NEAR(ahead.position[1], WalkView::kRiderEyes[mode].y * std::cos(kLean), kExact);
    }
}

// With damping the bike's jolts are softened, its lean only when the view leans too, and the eyes stay on the bike.
TEST(the_riders_view_is_damped_against_the_bikes_jolts) {
    constexpr double kLean = 0.2;     // radians, from one frame to the next
    constexpr double kBump = 0.05;    // metres
    constexpr double kDamped = 0.15;  // seconds
    constexpr double kHalf = 0.5;
    constexpr double kSome = 0.25;  // of the bump, at least, is left out of the first frame
    WalkView view;
    view.setSmoothing(kDamped, 0.0);
    static_cast<void>(view.ride({}, {.rider = {}, .level = false}, 0.0, std::nullopt, kFrame));
    const Pose jolted{.place = {0.0, kBump, 0.0}, .turn = dtvr::aboutBack(kLean)};
    const GameCamera eyes = view.ride({}, {.rider = jolted, .level = false}, 0.0, std::nullopt, kFrame);
    CHECK(eyes.roll > 0.0F && eyes.roll < kLean * kHalf);
    const double onBike = kBump + kEyes.y * std::cos(kLean);
    CHECK(eyes.position[1] < onBike - kBump * kSome && eyes.position[1] > onBike - dtvr::SoftRide::kMostOff);
    constexpr int kSecond = 90;  // frames
    GameCamera settled{};
    for (int i = 0; i < kSecond; i++) {
        settled = view.ride({}, {.rider = jolted, .level = false}, 0.0, std::nullopt, kFrame);
    }
    constexpr double kNear = 1e-3;
    CHECK_NEAR(settled.roll, kLean, kNear);
    CHECK_NEAR(settled.position[1], onBike, kNear);
}

TEST(on_and_off_the_bike) {
    WalkView view;
    const Pose feet{.place = {1.0, 0.0, 0.0}, .turn = {}};
    const Pose rider{.place = {2.0, 0.2, 0.0}, .turn = {}};
    static_cast<void>(view.camera(GameCamera{}, feet, 0.0, std::nullopt, kFrame));
    CHECK(!view.rides());
    CHECK_NEAR(view.ride(GameCamera{}, {.rider = rider}).position[0], 2.0, kExact);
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
