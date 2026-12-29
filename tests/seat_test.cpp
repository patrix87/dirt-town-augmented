// seat_test.cpp - the view fixed to the driver's seat: finding the driver, and keeping still while the head moves.
#include "test.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include "stereo/figure_finder.h"
#include "stereo/seat_view.h"

using dtvr::Pose;
using dtvr::Rotation;
using dtvr::Vector3;
using dtvr::stereo::FigureFinder;
using dtvr::stereo::GameCamera;
using dtvr::stereo::isSame;
using dtvr::stereo::Role;
using dtvr::stereo::SeatView;

namespace {

constexpr double kTolerance = 1e-4;
constexpr GameCamera kCabCamera{.position = {},
                                .yaw = 0.0f,
                                .pitch = 0.0f,
                                .fovDegrees = 80.0f,
                                .roll = 0.0f,
                                .nearM = 0.05f,
                                .farM = 2000.0f,
                                .padding = {}};
constexpr Vector3 kHead{0.0, 1.09, 0.035};            // from the seat, in its axes: the large loader's, as recorded
constexpr Vector3 kHeadAside{0.12, 1.05, -0.08};      // the driver looks to the side
constexpr Vector3 kHeadAtFirst{0.025, 1.074, 0.025};  // in the first frames after getting in, as recorded
constexpr Vector3 kParked{188.5, 32.0, 164.2};

double distance(const Vector3 &lhs, const Vector3 &rhs) {
    return std::sqrt(dot(lhs - rhs, lhs - rhs));
}

double angleBetween(const Rotation &lhs, const Rotation &rhs) {
    const Rotation between = inverse(lhs) * rhs;
    return 2.0 * std::asin(std::min(1.0, distance({between.x, between.y, between.z}, {})));
}

GameCamera cameraAt(const Vector3 &place, const Rotation &turn) {
    GameCamera camera = kCabCamera;
    camera.position = {place.x, place.y, place.z, 0.0};
    turnTo(camera, turn);
    return camera;
}

// What the game gives its shaders for a figure, from this camera: its object, then its joints when it gives them.
void drawFigure(FigureFinder &figure, const Vector3 &camera, const Pose &seat, bool withJoints = true) {
    constexpr std::size_t kObjectFloats = 60;
    constexpr std::size_t kJointFloats = 1280;
    constexpr std::size_t kModelAt = 16;
    std::array<float, kObjectFloats> object{};
    dtvr::Matrix4 model = dtvr::rotationMatrix(seat.turn * dtvr::aboutUp(std::numbers::pi));  // it looks along its z
    const Vector3 place = seat.place - camera;
    const std::array<float, 3> narrow{static_cast<float>(place.x), static_cast<float>(place.y),
                                      static_cast<float>(place.z)};
    std::ranges::copy(narrow, model.end() - 4);
    std::ranges::copy(model, object.begin() + kModelAt);
    figure.objectStarts();
    figure.constants(object);
    if (withJoints) {
        const std::array<float, kJointFloats> joints{};
        figure.constants(joints);
    }
}

}  // namespace

TEST(walker_reacquired_from_the_player_table_beyond_the_chase_distance_limit) {
    constexpr Vector3 kBehind{0.0, 1.64, 7.05};  // metres, just beyond the old cutoff
    constexpr double kLean = 0.0045;
    const Pose camera{.place = kParked + kBehind, .turn = {}};
    const Pose walker{.place = kParked, .turn = {}};
    FigureFinder figure;
    figure.started(camera.place, Role::walker, camera);
    drawFigure(figure, camera.place, walker);
    CHECK(!figure.found());
    figure.started(camera.place, Role::walker, camera, walker);
    drawFigure(figure, camera.place, {.place = kParked, .turn = dtvr::aboutBack(kLean)});
    CHECK(!figure.found());
    drawFigure(figure, camera.place, walker);
    CHECK(figure.found() && isSame(*figure.found(), walker));
}

TEST(rotation_is_found_from_its_axes) {
    for (const double yaw : {0.0, 1.0, 2.5, std::numbers::pi, -2.0}) {
        for (const double pitch : {0.0, 0.7, -1.4}) {
            for (const double roll : {0.0, 2.0, -3.0}) {
                const Rotation turn = dtvr::aboutUp(yaw) * dtvr::aboutRight(pitch) * dtvr::aboutBack(roll);
                const Rotation found = dtvr::rotationToAxes(
                    rotate(turn, {1.0, 0.0, 0.0}), rotate(turn, {0.0, 1.0, 0.0}), rotate(turn, {0.0, 0.0, 1.0}));
                CHECK_NEAR(angleBetween(turn, found), 0.0, kTolerance);
            }
        }
    }
}

TEST(driver_is_the_figure_with_its_head_at_the_camera) {
    const Pose seat{.place = kParked, .turn = dtvr::aboutUp(1.9) * dtvr::aboutRight(0.2)};
    const Pose passenger{.place = seat.place + rotate(seat.turn, {0.5, 0.0, 0.0}), .turn = seat.turn};
    const Pose walker{.place = seat.place + Vector3{3.0, -1.0, 2.0}, .turn = {}};
    const Vector3 head = seat.place + rotate(seat.turn, kHead);
    const Vector3 eye = head + Vector3{0.03, 0.01, -0.02};
    FigureFinder figure;
    figure.started(eye, Role::driver, {.place = head, .turn = {}});
    drawFigure(figure, eye, walker);
    CHECK(!figure.found());
    drawFigure(figure, eye, passenger);
    drawFigure(figure, eye, seat);
    drawFigure(figure, eye, passenger);
    CHECK(figure.found().has_value());
    const Pose found = figure.found().value_or(Pose{});
    CHECK_NEAR(distance(found.place, seat.place), 0.0, kTolerance);
    CHECK_NEAR(angleBetween(found.turn, seat.turn), 0.0, kTolerance);
    figure.started(eye, Role::driver, {.place = head, .turn = {}});
    CHECK(!figure.found());
}

TEST(figure_being_drawn_is_known_until_the_next_object) {
    const Pose seat{.place = kParked, .turn = dtvr::aboutUp(1.0)};
    const Pose walker{.place = kParked + Vector3{3.0, -1.0, 2.0}, .turn = {}};
    const Vector3 head = seat.place + rotate(seat.turn, kHead);
    FigureFinder figure;
    figure.started(head, Role::driver, {.place = head, .turn = {}});
    CHECK(!figure.figure());
    drawFigure(figure, head, seat);
    CHECK(figure.figure() && isSame(*figure.figure(), seat));
    drawFigure(figure, head, walker);
    CHECK(figure.figure() && !isSame(*figure.figure(), seat));
    CHECK(figure.found() && isSame(*figure.found(), seat));
    figure.objectStarts();
    CHECK(!figure.figure());
}

TEST(figure_drawn_larger_is_a_figure) {
    constexpr double kLarger = 1.063;  // as the game drew the walker
    constexpr double kStretched = 1.1;
    const dtvr::Rotation turn = dtvr::aboutUp(1.0);
    const Vector3 left = rotate(turn, {-1.0, 0.0, 0.0});
    const Vector3 above = rotate(turn, {0.0, 1.0, 0.0});
    const Vector3 ahead = rotate(turn, {0.0, 0.0, -1.0});
    const auto pose = dtvr::stereo::figurePose(kParked, left * kLarger, above * kLarger, ahead * kLarger);
    CHECK(pose && angleBetween(pose->turn, turn) < kTolerance);
    CHECK(!dtvr::stereo::figurePose(kParked, left, above * kStretched, ahead));
}

TEST(figure_drawn_in_parts_is_known_in_each) {
    const Pose seat{.place = kParked, .turn = dtvr::aboutUp(1.0)};
    const Pose wheel{.place = kParked + Vector3{0.0, 0.5, -0.4}, .turn = {}};
    const Vector3 head = seat.place + rotate(seat.turn, kHead);
    FigureFinder figure;
    figure.started(head, Role::driver, {.place = head, .turn = {}});
    drawFigure(figure, head, seat);
    drawFigure(figure, head, seat, false);  // its clothes: the joints are still those the shaders have
    CHECK(figure.figure() && isSame(*figure.figure(), seat));
    drawFigure(figure, head, wheel, false);
    CHECK(!figure.figure());
    drawFigure(figure, head, seat, false);
    CHECK(figure.figure() && isSame(*figure.figure(), seat));
    figure.started(head, Role::driver, {.place = head, .turn = {}});  // the next eye
    drawFigure(figure, head, seat, false);
    CHECK(!figure.figure());
}

TEST(seat_view_stays_above_the_seat) {
    constexpr double kFrameTime = 1.0 / 144.0;  // seconds
    constexpr double kSpeed = 5.0;              // metres per second
    constexpr int kFrames = 200;
    constexpr int kLooksAround = 100;  // the frame from which the driver does
    SeatView view;
    for (int i = 0; i < kFrames; i++) {
        const double time = i * kFrameTime;
        const Pose seat{.place = kParked + Vector3{kSpeed * time, 0.0, time}, .turn = dtvr::aboutUp(time)};
        const Vector3 head = i < kLooksAround ? kHead : kHeadAside;
        const Rotation look = dtvr::aboutUp(i < kLooksAround ? 0.0 : 2.0);
        const GameCamera shown =
            view.camera(cameraAt(seat.place + rotate(seat.turn, head), seat.turn * look), seat, std::nullopt, time);
        CHECK(view.isFixed());
        CHECK_NEAR(distance(placeOf(shown), seat.place + rotate(seat.turn, kHead)), 0.0, kTolerance);
        CHECK_NEAR(angleBetween(turnOf(shown), seat.turn), 0.0, kTolerance);
    }
}

TEST(seat_view_is_moved_in_the_axes_of_the_seat) {
    constexpr Vector3 kOffset{0.1, 0.05, -0.2};
    const Pose seat{.place = kParked, .turn = dtvr::aboutUp(1.0)};
    const GameCamera game = cameraAt(seat.place + rotate(seat.turn, kHead), seat.turn);
    SeatView view;
    view.camera(game, seat, std::nullopt, 0.0);
    CHECK(!view.eyes());
    view.camera(game, seat, std::nullopt, 1.0);
    CHECK(view.eyes().has_value());
    view.setOffset(kOffset);
    const Vector3 moved = seat.place + rotate(seat.turn, kHead + kOffset);
    CHECK_NEAR(distance(placeOf(view.camera(game, seat, std::nullopt, 1.0)), moved), 0.0, kTolerance);
}

TEST(seat_view_waits_for_the_head_to_settle) {
    constexpr double kSoon = 0.05;  // seconds
    const Pose seat{.place = kParked, .turn = {}};
    SeatView view;
    view.camera(cameraAt(kParked + kHeadAtFirst, {}), seat, std::nullopt, 0.0);
    view.camera(cameraAt(kParked + kHead, {}), seat, std::nullopt, kSoon);
    const GameCamera shown = view.camera(cameraAt(kParked + kHeadAside, {}), seat, std::nullopt, 1.0);
    CHECK_NEAR(distance(placeOf(shown), kParked + kHead), 0.0, kTolerance);
}

TEST(seat_view_is_the_game_camera_without_a_seat) {
    const GameCamera game = cameraAt(kParked, dtvr::aboutUp(1.0));
    SeatView view;
    view.camera(game, Pose{.place = kParked - kHead, .turn = {}}, std::nullopt, 0.0);
    const GameCamera shown = view.camera(game, std::nullopt, std::nullopt, 1.0);
    CHECK(!view.isFixed());
    CHECK(shown.position == game.position && shown.yaw == game.yaw);
}

TEST(seat_view_starts_at_the_eyes_known_for_the_machine) {
    constexpr Vector3 kOffset{0.0, 0.1, -0.05};
    const Pose seat{.place = kParked, .turn = dtvr::aboutUp(1.0)};
    const GameCamera turnedHead = cameraAt(seat.place + rotate(seat.turn, kHeadAside), seat.turn);
    SeatView view;
    view.setOffset(kOffset);  // before the first frame at the seat
    const GameCamera shown = view.camera(turnedHead, seat, kHead, 0.0);
    CHECK(view.eyes() && distance(*view.eyes(), kHead) < kTolerance);
    CHECK_NEAR(distance(placeOf(shown), seat.place + rotate(seat.turn, kHead + kOffset)), 0.0, kTolerance);
    view.camera(cameraAt(kParked, {}), std::nullopt, std::nullopt, 1.0);  // got out
    const GameCamera again = view.camera(turnedHead, seat, std::nullopt, 2.0);
    CHECK(!view.eyes());  // a kind of machine not known: the eyes settle first, the offset is there already
    CHECK_NEAR(distance(placeOf(again), seat.place + rotate(seat.turn, kHeadAside + kOffset)), 0.0, kTolerance);
}
