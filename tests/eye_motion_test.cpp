// eye_motion_test.cpp - the shift of each frame's picture, and where a pixel was in the picture of the frame before.
#include "test.h"
#include <array>
#include <cstdint>
#include <numbers>
#include "stereo/eye_camera.h"
#include "stereo/eye_motion.h"

using dtvr::EyeView;
using dtvr::Matrix4;
using dtvr::Pose;
using dtvr::Rotation;
using dtvr::Vector3;
using dtvr::stereo::EyeFrame;
using dtvr::stereo::PixelShift;

namespace {

constexpr double kTolerance = 1e-4;
// A Valve Index eye, by its runtime's tangents.
constexpr EyeView kEye{.position = {}, .orientation = {}, .left = -1.39, .right = 0.98, .up = 1.11, .down = -1.11};
constexpr std::uint32_t kWidth = 2848;
constexpr std::uint32_t kHeight = 3168;
// The game's, with its near plane at 0.3 m and no far end worth telling.
constexpr dtvr::stereo::DepthRange kDepth{.scale = 0.00015, .offset = 0.3};

// Far from the world's middle, as on a large site: the motion is a small difference of large numbers.
EyeFrame eyeAt(const Vector3 &place, const Rotation &turn) {
    constexpr Vector3 kSite{5000.0, 80.0, -7000.0};
    return {.place = kSite + place, .worldFromEye = turn, .view = kEye, .depth = kDepth};
}

Vector3 onSite(const Vector3 &place) {
    return eyeAt(place, {}).place;
}

// Where a point of the world is in an eye's picture: x and y from -1 to 1, and its depth.
std::array<double, 3> pictureOf(const EyeFrame &eye, const Vector3 &point) {
    const Vector3 before = dtvr::rotate(dtvr::inverse(eye.worldFromEye), point - eye.place);
    const double ahead = -before.z;
    const double width = eye.view.right - eye.view.left;
    const double height = eye.view.up - eye.view.down;
    return {(2.0 * before.x / ahead - (eye.view.right + eye.view.left)) / width,
            (2.0 * before.y / ahead - (eye.view.up + eye.view.down)) / height, dtvr::stereo::depthAt(eye.depth, ahead)};
}

// Through a motion matrix and the division by w.
std::array<double, 2> moved(const Matrix4 &matrix, const std::array<double, 3> &pixel) {
    constexpr std::size_t kSize = 4;
    const std::array<double, kSize> from{pixel[0], pixel[1], pixel[2], 1.0};
    std::array<double, kSize> into{};
    for (std::size_t row = 0; row < kSize; row++) {
        for (std::size_t column = 0; column < kSize; column++) {
            into.at(row) += static_cast<double>(matrix.at(column * kSize + row)) * from.at(column);
        }
    }
    return {into[0] / into[3], into[1] / into[3]};
}

}  // namespace

TEST(each_frame_shifts_the_picture_by_less_than_a_pixel) {
    constexpr double kHalf = 0.5;
    constexpr double kEven = 0.05;  // the shifts are spread around the middle of the pixel
    PixelShift sum;
    for (std::uint64_t frame = 0; frame < dtvr::stereo::kShifts; frame++) {
        const PixelShift shift = dtvr::stereo::shiftOf(frame);
        CHECK(shift.x > -kHalf && shift.x < kHalf && shift.y > -kHalf && shift.y < kHalf);
        const PixelShift next = dtvr::stereo::shiftOf(frame + 1);
        CHECK(next.x != shift.x && next.y != shift.y);
        const PixelShift again = dtvr::stereo::shiftOf(frame + dtvr::stereo::kShifts);
        CHECK(again.x == shift.x && again.y == shift.y);
        sum.x += shift.x;
        sum.y += shift.y;
    }
    CHECK_NEAR(sum.x / dtvr::stereo::kShifts, 0.0, kEven);
    CHECK_NEAR(sum.y / dtvr::stereo::kShifts, 0.0, kEven);
    // The sequence's first values, less a half.
    CHECK_NEAR(dtvr::stereo::shiftOf(0).x, 0.0, kTolerance);
    CHECK_NEAR(dtvr::stereo::shiftOf(0).y, 1.0 / 3.0 - kHalf, kTolerance);
    CHECK_NEAR(dtvr::stereo::shiftOf(1).x, -0.25, kTolerance);
}

TEST(a_shifted_view_moves_what_is_seen_by_that_many_pixels) {
    constexpr PixelShift kShift{.x = 0.25, .y = -0.4};
    const EyeView shifted = dtvr::stereo::shifted(kEye, kShift, kWidth, kHeight);
    // A point up and to the right of straight ahead, by its tangents: its column and row in each picture.
    constexpr double kAside = 0.3;
    constexpr double kAbove = 0.2;
    const auto column = [](const EyeView &eye) {
        return (kAside - eye.left) / (eye.right - eye.left) * kWidth;
    };
    const auto row = [](const EyeView &eye) {
        return (eye.up - kAbove) / (eye.up - eye.down) * kHeight;
    };
    CHECK_NEAR(column(shifted) - column(kEye), kShift.x, kTolerance);
    CHECK_NEAR(row(shifted) - row(kEye), kShift.y, kTolerance);
    // The view is as wide and as tall as it was.
    CHECK_NEAR(shifted.right - shifted.left, kEye.right - kEye.left, kTolerance);
    CHECK_NEAR(shifted.up - shifted.down, kEye.up - kEye.down, kTolerance);
    const EyeView same = dtvr::stereo::shifted(kEye, kShift, 0, 0);
    CHECK(same.left == kEye.left && same.up == kEye.up);
}

// The flat picture keeps the game's own matrices: shifted in clip space, they show what a shifted view shows, and their
// inverse still undoes them (the review of 2026-12-23: the flat picture was told of a shift it never got).
TEST(the_game_s_own_matrices_shift_as_a_shifted_view_does) {
    constexpr PixelShift kShift{.x = 0.25, .y = -0.4};
    const dtvr::stereo::EyeCamera camera{
        .camera = {}, .view = kEye, .worldFromEye = dtvr::aboutUp(0.3), .drawnFrom = {}};
    dtvr::stereo::EyeCamera moved = camera;
    moved.view = dtvr::stereo::shifted(kEye, kShift, kWidth, kHeight);
    const dtvr::stereo::ViewMatrices game = dtvr::stereo::eyeMatrices(camera, kDepth);
    const dtvr::stereo::ViewMatrices wanted = dtvr::stereo::eyeMatrices(moved, kDepth);
    const dtvr::stereo::ViewMatrices shifted = dtvr::stereo::shiftedMatrices(game, kShift, kWidth, kHeight);
    const auto times = [](const Matrix4 &matrix, const std::array<double, 4> &point) {
        std::array<double, 4> result{};
        for (std::size_t row = 0; row < 4; row++) {
            for (std::size_t k = 0; k < 4; k++) {
                result.at(row) += static_cast<double>(matrix.at(k * 4 + row)) * point.at(k);
            }
        }
        return result;
    };
    constexpr std::array<std::array<double, 4>, 2> kPoints{{{-1.0, 0.5, -3.0, 1.0}, {40.0, -12.0, -90.0, 1.0}}};
    for (const std::array<double, 4> &point : kPoints) {
        const std::array<double, 4> got = times(shifted.viewProjection, point);
        const std::array<double, 4> want = times(wanted.viewProjection, point);
        CHECK_NEAR(got[0] / got[3], want[0] / want[3], kTolerance);
        CHECK_NEAR(got[1] / got[3], want[1] / want[3], kTolerance);
        const std::array<double, 4> back = times(shifted.inverse, got);
        CHECK_NEAR(back[0] / back[3], point[0], 1e-3);
        CHECK_NEAR(back[2] / back[3], point[2], 1e-3);
    }
    const dtvr::stereo::ViewMatrices same = dtvr::stereo::shiftedMatrices(game, kShift, 0, 0);
    CHECK(same.viewProjection == game.viewProjection);
}

TEST(a_still_point_is_found_in_the_last_picture) {
    constexpr double kTurn = 0.05;  // radians: the head turned and leaned, and moved
    const EyeFrame then = eyeAt({0.0, 1.7, 0.0}, dtvr::aboutUp(0.3));
    const EyeFrame now = eyeAt({0.04, 1.71, -0.2}, dtvr::aboutUp(0.3 + kTurn) * dtvr::aboutBack(kTurn));
    const Matrix4 motion = dtvr::stereo::motionMatrix(now, then);
    constexpr std::array<Vector3, 3> kPoints{{{-1.0, 0.5, -3.0}, {-40.0, 12.0, -90.0}, {-300.0, 0.0, -2500.0}}};
    for (const Vector3 &point : kPoints) {
        const std::array<double, 2> found = moved(motion, pictureOf(now, onSite(point)));
        const std::array<double, 3> was = pictureOf(then, onSite(point));
        CHECK_NEAR(found[0], was[0], kTolerance);
        CHECK_NEAR(found[1], was[1], kTolerance);
    }
    // Nothing moved: every pixel stays where it is.
    const std::array<double, 3> pixel{0.4, -0.7, 0.01};
    const std::array<double, 2> stays = moved(dtvr::stereo::motionMatrix(now, now), pixel);
    CHECK_NEAR(stays[0], pixel[0], kTolerance);
    CHECK_NEAR(stays[1], pixel[1], kTolerance);
}

TEST(a_point_of_the_cab_is_found_by_the_seat) {
    // The machine drove on and turned; the head moved a little over the seat, which is 1.1 m below it.
    constexpr double kQuarter = std::numbers::pi * 0.5;
    const Pose seatThen{.place = onSite({0.0, 0.6, 0.0}), .turn = dtvr::aboutUp(kQuarter)};
    const Pose seatNow{.place = onSite({-0.3, 0.62, 0.01}), .turn = dtvr::aboutUp(kQuarter + 0.02)};
    const auto fromSeat = [](const Pose &seat, const Vector3 &offset) {
        return seat.place + dtvr::rotate(seat.turn, offset);
    };
    const EyeFrame then{
        .place = fromSeat(seatThen, {0.0, 1.1, 0.0}), .worldFromEye = seatThen.turn, .view = kEye, .depth = kDepth};
    const EyeFrame now{.place = fromSeat(seatNow, {0.01, 1.1, -0.02}),
                       .worldFromEye = seatNow.turn * dtvr::aboutUp(0.01),
                       .view = kEye,
                       .depth = kDepth};
    const Matrix4 withSeat = dtvr::stereo::motionMatrix(now, then, seatNow, seatThen);
    // A lever of the cab, at its place over the seat in both frames.
    constexpr Vector3 kLever{0.3, 0.8, -0.7};
    const std::array<double, 2> found = moved(withSeat, pictureOf(now, fromSeat(seatNow, kLever)));
    const std::array<double, 3> was = pictureOf(then, fromSeat(seatThen, kLever));
    CHECK_NEAR(found[0], was[0], kTolerance);
    CHECK_NEAR(found[1], was[1], kTolerance);
    // As a point of the world it would be looked for 0.3 m further on: elsewhere in the picture.
    constexpr double kElsewhere = 0.1;
    const std::array<double, 2> still =
        moved(dtvr::stereo::motionMatrix(now, then), pictureOf(now, fromSeat(seatNow, kLever)));
    CHECK(std::fabs(still[0] - was[0]) > kElsewhere);
}

TEST(depth_tells_the_distance_as_the_game_does) {
    constexpr double kNear = 0.3;
    constexpr double kFurther = 3.0;
    CHECK_NEAR(dtvr::stereo::depthAt(kDepth, kNear), 1.0 - kDepth.scale, kTolerance);
    CHECK(dtvr::stereo::depthAt(kDepth, kFurther) < dtvr::stereo::depthAt(kDepth, 2.0));  // reversed: nearer is greater
}

TEST(a_jump_of_the_camera_is_a_cut) {
    constexpr Vector3 kHead{0.0, 1.7, 0.0};
    constexpr Vector3 kStep{0.5, 1.7, -0.3};  // as far as the fastest machine goes in a frame
    constexpr Vector3 kElsewhere{0.0, 1.7, -8.0};
    constexpr double kGlance = 0.2;  // radians
    constexpr double kAbout = 2.0;   // more than a quarter turn
    const EyeFrame then = eyeAt(kHead, {});
    CHECK(!dtvr::stereo::isCut(eyeAt(kStep, dtvr::aboutUp(kGlance)), then));
    CHECK(dtvr::stereo::isCut(eyeAt(kElsewhere, {}), then));
    CHECK(dtvr::stereo::isCut(eyeAt(kHead, dtvr::aboutUp(kAbout)), then));
}
