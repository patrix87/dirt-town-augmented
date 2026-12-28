// chase_view_test.cpp - the camera behind the player locked to the character: the game's own sums, without its unrest.
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <vector>
#include "common/chase_math.h"
#include "common/geometry.h"
#include "stereo/chase_view.h"
#include "stereo/game_camera.h"
#include "test.h"

using dtvr::CalmRaise;
using dtvr::ChaseView;
using dtvr::Vector3;
using dtvr::stereo::ChaseSteadier;
using dtvr::stereo::GameCamera;

namespace {

constexpr std::array<double, 4> kRates{72.0, 90.0, 120.0, 144.0};  // frames a second
constexpr double kFrame = 1.0 / 90.0;                              // seconds
constexpr double kWalk = 1.5;                                      // metres a second
constexpr double kBlock = 0.1;                                     // metres: a step of rough ground
constexpr double kExact = 1e-4;                                    // metres and radians: the camera's turns are floats
constexpr double kMostUnder = 0.6;                                 // metres under the game's camera

constexpr double kLeastUnder = 0.2;  // the same, once it is raised far
constexpr double kElevation = 0.3;   // radians
constexpr double kDistance = 6.0;    // metres

constexpr double kTurning = 0.1;    // seconds
constexpr double kMovement = 0.25;  // seconds, the player's setting

ChaseSteadier steadierOf(double movement = kMovement, double turning = 0.0) {
    ChaseSteadier steadier;
    steadier.setSmoothing(movement, turning);
    return steadier;
}

// The game's view of a walker with the feet there.
ChaseView behind(const Vector3 &feet, double yaw = 0.4, double raise = 0.0) {
    constexpr Vector3 kPivot{0.0, 1.2, 0.0};
    constexpr Vector3 kLookAt{0.0, 1.5, 0.0};
    return {.pivot = feet + kPivot,
            .lookAt = feet + kLookAt,
            .yaw = yaw,
            .elevation = kElevation,
            .distance = kDistance,
            .raise = raise};
}

// The camera the game makes of it.
GameCamera cameraOf(const ChaseView &view) {
    const Vector3 place = dtvr::chasePlace(view);
    GameCamera camera{};
    camera.position = {place.x, place.y + view.raise, place.z, 0.0};
    camera.yaw = static_cast<float>(view.yaw);
    camera.pitch = static_cast<float>(dtvr::chasePitch(view, view.raise));
    return camera;
}

double lowest(const std::vector<double> &values) {
    return *std::ranges::min_element(values);
}

double highest(const std::vector<double> &values) {
    return *std::ranges::max_element(values);
}

// The most the speed changes from one frame to the next, metres a second.
double jolt(const std::vector<double> &heights, double rate) {
    double most = 0.0;
    for (std::size_t i = 2; i < heights.size(); i++) {
        most = std::max(most, std::fabs(heights.at(i) - 2.0 * heights.at(i - 1) + heights.at(i - 2)) * rate);
    }
    return most;
}

// Blocks up and down every half metre.
double roughGround(double along) {
    constexpr double kEvery = 0.5;  // metres
    return std::fmod(along, 2.0 * kEvery) < kEvery ? 0.0 : kBlock;
}

}  // namespace

TEST(the_camera_behind_is_known_by_its_sums) {
    const ChaseView view = behind({10.0, 2.0, -5.0}, 1.0, 0.7);
    const GameCamera game = cameraOf(view);
    const Vector3 place{game.position[0], game.position[1], game.position[2]};
    CHECK(dtvr::isCameraOf(view, place, game.yaw, game.pitch));
    constexpr double kTurnApart = 0.01;             // radians
    constexpr Vector3 kPlaceApart{0.0, 0.05, 0.0};  // metres
    CHECK(!dtvr::isCameraOf(view, place + kPlaceApart, game.yaw, game.pitch));
    CHECK(!dtvr::isCameraOf(view, place, game.yaw + kTurnApart, game.pitch));
    CHECK(!dtvr::isCameraOf(view, place, game.yaw, game.pitch + kTurnApart));
}

TEST(a_camera_of_another_kind_stays_the_games) {
    ChaseSteadier steadier = steadierOf();
    GameCamera game = cameraOf(behind({}));
    CHECK(steadier.camera(game, std::nullopt, kFrame).position == game.position && !steadier.steadies());
    game.position[1] += 1.0;
    CHECK(steadier.camera(game, behind({}), kFrame).position == game.position && !steadier.steadies());
}

// A frame of another camera: the game's own for half a second, instead of going to and fro between the two.
TEST(after_another_camera_the_steady_one_waits) {
    ChaseSteadier steadier = steadierOf();
    const ChaseView view = behind({});
    static_cast<void>(steadier.camera(cameraOf(view), view, kFrame));
    CHECK(steadier.steadies());
    static_cast<void>(steadier.camera(cameraOf(view), std::nullopt, kFrame));
    constexpr int kTooMany = 1000;
    int frames = 0;
    while (!steadier.steadies() && frames < kTooMany) {
        static_cast<void>(steadier.camera(cameraOf(view), view, kFrame));
        frames++;
    }
    CHECK_NEAR(frames * kFrame, 0.5, 2.0 * kFrame);
}

TEST(standing_still_the_camera_behind_is_the_games) {
    ChaseSteadier steadier = steadierOf();
    const ChaseView view = behind({3.0, 1.0, 2.0}, -0.8, 0.5);
    const GameCamera game = cameraOf(view);
    constexpr int kFrames = 50;
    for (int i = 0; i < kFrames; i++) {
        const GameCamera shown = steadier.camera(game, view, kFrame);
        CHECK(steadier.steadies());
        CHECK_NEAR(shown.position[0], game.position[0], kExact);
        CHECK_NEAR(shown.position[1], game.position[1], kExact);
        CHECK_NEAR(shown.position[2], game.position[2], kExact);
        CHECK_NEAR(shown.pitch, dtvr::chasePitch(view, 0.0), kExact);  // not tilted by the raise
    }
}

// Raised out of the ground, the camera goes up and does not tilt: only the player tilts the view.
TEST(the_ground_lifts_the_camera_behind_and_does_not_tilt_it) {
    ChaseSteadier steadier = steadierOf();
    const float level = steadier.camera(cameraOf(behind({})), behind({}), kFrame).pitch;
    constexpr int kFrames = 270;
    constexpr double kBank = 2.0;       // metres of raise
    constexpr float kLooksDown = 0.2F;  // radians
    constexpr double kNear = 0.1;       // metres
    for (int i = 0; i < kFrames; i++) {
        const ChaseView view = behind({}, 0.4, std::min(i * 0.02, kBank));
        const GameCamera game = cameraOf(view);
        const GameCamera shown = steadier.camera(game, view, kFrame);
        CHECK_NEAR(shown.pitch, level, kExact);
        CHECK(shown.position[1] > game.position[1] - kMostUnder);
        if (i == kFrames - 1) {
            CHECK(game.pitch < level - kLooksDown);  // the game's looks down at the player
            CHECK_NEAR(shown.position[1], game.position[1], kNear);
        }
    }
}

// Turned by the player, the camera is at once where the game has it: the turn is the player's.
TEST(turning_the_camera_behind_does_not_trail) {
    ChaseSteadier steadier = steadierOf();
    constexpr int kFrames = 50;
    constexpr double kTurned = 0.05;  // radians a frame
    for (int i = 0; i < kFrames; i++) {
        const GameCamera game = cameraOf(behind({}, i * kTurned));
        const GameCamera shown = steadier.camera(game, behind({}, i * kTurned), kFrame);
        CHECK_NEAR(shown.position[0], game.position[0], kExact);
        CHECK_NEAR(shown.position[2], game.position[2], kExact);
    }
}

TEST(rough_ground_does_not_shake_the_camera_behind) {
    constexpr double kOfTheJolt = 0.12;
    constexpr double kAside = 1e-3;  // metres
    for (const double rate : kRates) {
        ChaseSteadier steadier = steadierOf();
        std::vector<double> games;
        std::vector<double> shown;
        double farthestAside = 0.0;
        const int frames = static_cast<int>(6.0 * rate);
        for (int i = 0; i < frames; i++) {
            const double along = kWalk * i / rate;
            const ChaseView view = behind({0.0, roughGround(along), -along}, 0.0);
            const GameCamera game = cameraOf(view);
            const GameCamera steady = steadier.camera(game, view, 1.0 / rate);
            games.push_back(game.position[1]);
            shown.push_back(steady.position[1]);
            if (i > rate) {
                farthestAside = std::max(farthestAside, std::fabs(steady.position[2] - game.position[2]));
            }
        }
        CHECK(jolt(shown, rate) < kOfTheJolt * jolt(games, rate));
        CHECK(highest(shown) - lowest(shown) < kBlock);
        CHECK(farthestAside < kAside);  // locked to the character at a steady walk
    }
}

// Backwards against a bank: the game lifts the camera step by step; the steady one rises evenly and stays near enough
// to the game's height that it is never in the ground.
TEST(the_raise_over_a_bank_is_calm_and_never_low) {
    constexpr double kOfTheJolt = 0.1;
    for (const double rate : kRates) {
        ChaseSteadier steadier = steadierOf();
        std::vector<double> games;
        std::vector<double> shown;
        constexpr double kBank = 0.6;  // steep: metres up for each along
        const int frames = static_cast<int>(3.0 * rate);
        for (int i = 0; i < frames; i++) {
            const double along = kWalk * i / rate;
            const double raise =
                std::floor(std::clamp((along - 1.0) * kBank, 0.0, 2.0) / kBlock) * kBlock;  // a bank of blocks
            const ChaseView view = behind({0.0, 0.0, along}, 0.0, raise);
            games.push_back(cameraOf(view).position[1]);
            shown.push_back(steadier.camera(cameraOf(view), view, 1.0 / rate).position[1]);
            CHECK(shown.back() > games.back() - std::max(kMostUnder - 2.0 * raise, kLeastUnder) - kExact);
        }
        CHECK(jolt(shown, rate) < kOfTheJolt * jolt(games, rate));
        CHECK_NEAR(shown.back(), games.back(), kLeastUnder);
    }
}

// A sudden wall of ground: the camera is out of it at once, as the game's.
TEST(a_sudden_raise_is_followed_at_once) {
    ChaseSteadier steadier = steadierOf();
    static_cast<void>(steadier.camera(cameraOf(behind({})), behind({}), kFrame));
    const ChaseView raised = behind({}, 0.4, 2.0);
    const GameCamera game = cameraOf(raised);
    const GameCamera shown = steadier.camera(game, raised, kFrame);
    CHECK(shown.position[1] >= game.position[1] - kLeastUnder - kExact && shown.position[1] < game.position[1]);
    CHECK_NEAR(shown.pitch, dtvr::chasePitch(raised, 0.0), kExact);
}

TEST(small_changes_of_the_raise_are_not_shown) {
    CalmRaise calm;
    constexpr double kRaise = 1.0;
    CHECK_NEAR(calm.update(kRaise, kFrame, kMovement), kRaise, kExact);
    constexpr int kFrames = 200;
    for (int i = 0; i < kFrames; i++) {
        const double unrest = i % 2 == 0 ? 0.02 : -0.25;
        CHECK_NEAR(calm.update(kRaise + unrest, kFrame, kMovement), kRaise, kExact);
    }
    // No raise any more, which the game lets go softly: what is left goes slowly, and to nothing.
    double before = kRaise;
    constexpr int kLong = 1000;
    for (int i = 0; i < kLong; i++) {
        const double left = kRaise * (1.0 - i * kFrame);  // over a second
        const double now = calm.update(std::max(left, 0.0), kFrame, kMovement);
        CHECK(now <= before + kExact);
        before = now;
    }
    CHECK_NEAR(before, 0.0, 1e-2);
}

// Behind a machine its height is steadied, and to the sides the camera stays with it but for its shaking; with the
// smoothing off it is the game's.
TEST(behind_a_machine_the_camera_goes_with_it_without_its_shaking) {
    constexpr double kFaster = 3.0;  // metres a second more in each second, as the machines
    constexpr double kShake = 0.02;  // metres aside, every other frame
    constexpr double kClose = 0.05;  // metres
    constexpr double kShown = 0.4;   // of the shaking, at most
    constexpr int kFrames = 270;     // three seconds, from a stand
    const double middle = kDistance * std::cos(kElevation) + kShake / 2.0;
    for (const double movement : {kMovement, 0.0}) {
        ChaseSteadier steadier = steadierOf(movement);
        double farthest = 0.0;
        double shaken = 0.0;
        for (int i = 0; i < kFrames; i++) {
            const double time = i * kFrame;
            const bool aside = i % 2 != 0;
            ChaseView view = behind({kFaster * time * time / 2.0, aside ? kBlock : 0.0, aside ? kShake : 0.0}, 0.0);
            view.behindMachine = true;
            const GameCamera game = cameraOf(view);
            const GameCamera shown = steadier.camera(game, view, kFrame);
            CHECK(steadier.steadies());
            farthest = std::max(farthest, std::fabs(shown.position[0] - game.position[0]));
            shaken = std::max(shaken, i > kFrames / 2 ? std::fabs(shown.position[2] - middle) : 0.0);
        }
        CHECK(farthest < (movement > 0.0 ? kClose : kExact));
        CHECK(movement > 0.0 ? shaken < kShown * kShake : shaken > kShown * kShake);
    }
}

// Turned softly, the camera swings around the character, at the arm's length and looking at it, and comes to where the
// game has it.
TEST(turned_softly_the_character_stays_in_the_middle) {
    ChaseSteadier steadier = steadierOf(kMovement, kTurning);
    static_cast<void>(steadier.camera(cameraOf(behind({}, 0.0)), behind({}, 0.0), kFrame));
    constexpr int kFrames = 180;
    constexpr double kTurned = 0.02;  // radians a frame, for half a second
    constexpr double kMostYaw = 45.0 * kTurned;
    constexpr double kLeastBehind = 0.05;  // radians
    constexpr double kMostBehind = 0.3;
    double farthestBehind = 0.0;
    for (int i = 1; i <= kFrames; i++) {
        const ChaseView view = behind({}, std::min(i * kTurned, kMostYaw));
        const GameCamera shown = steadier.camera(cameraOf(view), view, kFrame);
        const Vector3 arm = Vector3{shown.position[0], shown.position[1], shown.position[2]} - view.pivot;
        CHECK_NEAR(std::sqrt(dot(arm, arm)), view.distance, kExact);
        CHECK_NEAR(std::atan2(-arm.x, arm.z), shown.yaw, kExact);
        farthestBehind = std::max(farthestBehind, view.yaw - shown.yaw);
        if (i == kFrames) {
            CHECK_NEAR(shown.yaw, view.yaw, 1e-3);
        }
    }
    CHECK(farthestBehind > kLeastBehind && farthestBehind < kMostBehind);
}

TEST(put_elsewhere_the_camera_behind_is_there_at_once) {
    ChaseSteadier steadier = steadierOf();
    static_cast<void>(steadier.camera(cameraOf(behind({})), behind({}), kFrame));
    const ChaseView away = behind({50.0, 8.0, 20.0});
    const GameCamera shown = steadier.camera(cameraOf(away), away, kFrame);
    CHECK_NEAR(shown.position[0], cameraOf(away).position[0], kExact);
    CHECK_NEAR(shown.position[1], cameraOf(away).position[1], kExact);
}

// Looking up from behind the character: the camera comes down to the ground, the game holds it up there and tilts the
// view further, by another of its angles. However heavy the smoothing, the view goes on turning evenly, and nothing
// lifts the camera on its way down (product owner's test, 2026-12-27: "it hitches on something when going through the
// horizon level").
TEST(looking_up_past_level_is_even_and_does_not_lift_the_camera) {
    constexpr double kTurned = 0.6;  // radians a second
    constexpr double kFrom = 0.4;    // radians above the character
    constexpr double kLowest = 0.9;  // metres: as low as the ground lets the game's camera
    constexpr double kSlope = 0.6;   // metres of ground, for each radian above the character
    constexpr double kSeconds = 2.0;
    constexpr double kUneven = 0.002;  // radians a second, from one frame to the next, beyond a soft start's
    for (const double turning : {0.05, 0.2, 1.0}) {
        for (const double rate : kRates) {
            ChaseSteadier steadier = steadierOf(0.5, turning);
            std::vector<double> heights;
            std::vector<double> pitches;
            const int frames = static_cast<int>(kSeconds * rate);
            for (int i = 0; i < frames; i++) {
                const double angle = kFrom - kTurned * i / rate;
                ChaseView view = behind({}, 0.0);
                view.elevation = std::max(angle, 0.0);
                view.lookUp = std::max(-angle, 0.0);
                view.raise = std::max(kLowest + kSlope * view.elevation - dtvr::chasePlace(view).y, 0.0);
                const GameCamera shown = steadier.camera(cameraOf(view), view, 1.0 / rate);
                heights.push_back(shown.position[1]);
                pitches.push_back(shown.pitch);
            }
            for (std::size_t i = 1; i < heights.size(); i++) {
                CHECK(heights.at(i) <= heights.at(i - 1) + kExact);  // it only comes down
            }
            const double softStart = kTurned * 4.0 / (turning * turning) / rate;
            CHECK(jolt(pitches, rate) < std::max(softStart, 0.0) + kUneven);
        }
    }
}
