// eye_angles_test.cpp - the unit tests of how the log tells a headset's displays: their turns and how far they see.
#include <cmath>
#include <numbers>
#include "common/eye_angles.h"
#include "test.h"

namespace {

constexpr double kRadians = std::numbers::pi / 180.0;  // per degree
constexpr double kClose = 1e-6;
constexpr double kLeft = -55.0;  // degrees from ahead, each edge of the left eye's picture
constexpr double kRight = 40.0;
constexpr double kUp = 48.0;
constexpr double kDown = -50.0;

dtvr::EyeView turned(const dtvr::Rotation &head, double outDegrees) {
    return {.position = {},
            .orientation = head * dtvr::aboutUp(outDegrees * kRadians),
            .left = std::tan(kLeft * kRadians),
            .right = std::tan(kRight * kRadians),
            .up = std::tan(kUp * kRadians),
            .down = std::tan(kDown * kRadians)};
}

}  // namespace

TEST(the_eyes_of_an_angled_display_are_told_by_their_turns_however_the_head_is_held) {
    const dtvr::Rotation head = dtvr::aboutUp(1.1) * dtvr::aboutRight(-0.7) * dtvr::aboutBack(0.3);
    const dtvr::EyeView left = turned(head, 10.0);
    const dtvr::EyeView right = turned(head, -10.0);
    CHECK_NEAR(dtvr::angleBetweenEyes(left, right), 20.0, kClose);
    const dtvr::Rotation middle = dtvr::middleOf(left.orientation, right.orientation);
    const dtvr::EyeAngles angles = dtvr::eyeAngles(left, middle);
    CHECK_NEAR(angles.turnRight, -10.0, kClose);
    CHECK_NEAR(angles.turnUp, 0.0, kClose);
    CHECK_NEAR(angles.left, kLeft, kClose);
    CHECK_NEAR(angles.right, kRight, kClose);
    CHECK_NEAR(angles.up, kUp, kClose);
    CHECK_NEAR(angles.down, kDown, kClose);
}

TEST(flat_displays_face_the_same_way) {
    CHECK_NEAR(dtvr::angleBetweenEyes(turned({}, 0.0), turned({}, 0.0)), 0.0, kClose);
}
