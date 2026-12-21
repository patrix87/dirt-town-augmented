// aim_test.cpp - aiming on foot along the player's line of sight: the ray's maths, the sight of two eyes, and finding
// the game's function that sets its aim.
#include "test.h"
#include <array>
#include <cstddef>
#include <limits>
#include <numbers>
#include <vector>
#include "common/aim_ray.h"
#include "gamedata/player_places.h"
#include "stereo/eye_camera.h"

using dtvr::AimRay;
using dtvr::EyeView;
using dtvr::Vector3;
using dtvr::stereo::GameCamera;

namespace {

constexpr double kTolerance = 1e-6;
constexpr double kQuarterTurn = std::numbers::pi * 0.5;

// The beginning of the game's function that sets its aim, build 27535554, at 0xd26380 in dirttown.exe.
constexpr std::array<unsigned char, 86> kAimSetter{
    0x56, 0x53, 0x48, 0x81, 0xec, 0xf8, 0x00, 0x00, 0x00, 0xc4, 0xc1, 0x7a, 0x7e, 0x20, 0xc4, 0xc3, 0xd9, 0x22,
    0x48, 0x08, 0x01, 0xc5, 0xf0, 0x59, 0xc1, 0x48, 0x8d, 0x74, 0x24, 0x3f, 0x48, 0x89, 0xcb, 0x48, 0x83, 0xe6,
    0xe0, 0xc5, 0xfa, 0x16, 0xd8, 0xc5, 0xf8, 0x12, 0xd0, 0xc5, 0xf8, 0x58, 0xc3, 0xc5, 0xfa, 0x10, 0x1d, 0x67,
    0x02, 0x10, 0x01, 0xc5, 0xf8, 0x58, 0xc2, 0xc5, 0xfe, 0x6f, 0x12, 0xc5, 0xfe, 0x7f, 0x91, 0xe0, 0x49, 0x02,
    0x00, 0xc5, 0xf8, 0x2f, 0xd8, 0x0f, 0x92, 0xc0, 0x88, 0x81, 0xd8, 0x49, 0x02, 0x00};

constexpr std::size_t kBefore = 32;  // bytes of other code before the function

// The function, copies times, in a section between other bytes.
std::vector<std::byte> codeWith(int copies, const std::array<unsigned char, kAimSetter.size()> &function) {
    std::vector<std::byte> bytes(kBefore);
    for (int copy = 0; copy < copies; ++copy) {
        for (const unsigned char value : function) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        bytes.resize(bytes.size() + kBefore);
    }
    return bytes;
}

dtvr::gamedata::Program programOf(const std::vector<std::byte> &bytes, bool code) {
    return {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = code}}};
}

void checkVector(const Vector3 &actual, const Vector3 &expected) {
    CHECK_NEAR(actual.x, expected.x, kTolerance);
    CHECK_NEAR(actual.y, expected.y, kTolerance);
    CHECK_NEAR(actual.z, expected.z, kTolerance);
}

// A level camera of the game that looks along -z, and an eye of a headset.
constexpr GameCamera kCamera{.position = {100.0, 20.0, -300.0, 0.0},
                             .yaw = 0.0f,
                             .pitch = 0.0f,
                             .fovDegrees = 55.0f,
                             .roll = 0.0f,
                             .nearM = 0.5f,
                             .farM = 1000.0f,
                             .padding = {}};

EyeView eyeAt(const Vector3 &position, const dtvr::Rotation &orientation) {
    return {.position = position, .orientation = orientation, .left = -1.0, .right = 1.0, .up = 1.0, .down = -1.0};
}

}  // namespace

TEST(heading_is_the_game_cameras_yaw) {
    CHECK_NEAR(dtvr::headingOf({0.0, 0.0, -1.0}).value_or(1.0), 0.0, kTolerance);
    CHECK_NEAR(dtvr::headingOf({3.0, -1.0, 0.0}).value_or(0.0), kQuarterTurn, kTolerance);  // +x is to the right
    CHECK_NEAR(dtvr::headingOf({-1.0, 0.5, 0.0}).value_or(0.0), -kQuarterTurn, kTolerance);
    CHECK(!dtvr::headingOf({0.0, -1.0, 0.0}));  // straight down: no heading
    CHECK(!dtvr::headingOf({std::numeric_limits<double>::quiet_NaN(), 0.0, -1.0}));
}

TEST(a_ray_seen_from_a_camera_comes_back_into_the_world) {
    constexpr Vector3 kPlace{12.0, 3.0, -7.0};
    constexpr double kHeading = 0.7;
    const AimRay world{.origin = {10.0, 1.7, 3.0}, .direction = {0.6, 0.0, -0.8}};
    const AimRay seen = dtvr::seenFrom(kPlace, kHeading, world);
    const AimRay back = dtvr::inWorld(kPlace, kHeading, seen);
    checkVector(back.origin, world.origin);
    checkVector(back.direction, world.direction);
    // A camera that looks along +x has what is ahead of it, -z for it, at +x in the world.
    const AimRay ahead = dtvr::inWorld({}, kQuarterTurn, {.origin = {0.0, 0.0, -2.0}, .direction = {0.0, 0.0, -1.0}});
    checkVector(ahead.origin, {2.0, 0.0, 0.0});
    checkVector(ahead.direction, {1.0, 0.0, 0.0});
}

TEST(the_sight_moves_and_turns_with_the_games_camera) {
    // The frame is drawn with the game's camera 3 m behind the walker's eyes and 1 m above them, looking along -z;
    // the player looks 0.6 down, at 0.8 ahead.
    constexpr Vector3 kCameraThen{10.0, 2.7, 8.0};
    const AimRay sight{.origin = {10.0, 1.7, 5.0}, .direction = {0.0, -0.6, -0.8}};
    const AimRay seen = dtvr::seenFrom(kCameraThen, 0.0, sight);
    // The game aims with its camera 10 m further along x, turned a quarter to the right and looking down; its ray
    // may have any length.
    const AimRay game{.origin = {20.0, 2.7, 8.0}, .direction = {2.4, -1.8, 0.0}};
    const auto now = dtvr::sightNow(game, seen);
    CHECK(now.has_value());
    constexpr Vector3 kEyesNow{23.0, 1.7, 8.0};  // 3 m ahead of the camera is +x now, 1 m below
    constexpr Vector3 kLooksNow{0.8, -0.6, 0.0};
    checkVector(now.value_or(AimRay{}).origin, kEyesNow);
    checkVector(now.value_or(AimRay{}).direction, kLooksNow);
    // The same camera as when the frame was drawn: the sight itself, whatever the camera's tilt.
    const auto same = dtvr::sightNow({.origin = kCameraThen, .direction = {0.0, -0.5, -1.0}}, seen);
    checkVector(same.value_or(AimRay{}).origin, sight.origin);
    checkVector(same.value_or(AimRay{}).direction, sight.direction);
}

TEST(the_game_keeps_its_aim_when_a_ray_is_no_ray) {
    const AimRay seen{.origin = {0.0, -1.0, -3.0}, .direction = {0.0, 0.0, -1.0}};
    constexpr double kNotANumber = std::numeric_limits<double>::quiet_NaN();
    CHECK(dtvr::sightNow({.origin = {}, .direction = {0.0, 0.0, -1.0}}, seen).has_value());
    CHECK(!dtvr::sightNow({.origin = {}, .direction = {0.0, -1.0, 0.0}}, seen));  // straight down
    CHECK(!dtvr::sightNow({.origin = {}, .direction = {}}, seen));                // no length
    CHECK(!dtvr::sightNow({.origin = {kNotANumber, 0.0, 0.0}, .direction = {0.0, 0.0, -1.0}}, seen));
    CHECK(!dtvr::sightNow({.origin = {}, .direction = {0.0, 0.0, -1.0}}, {.origin = {}, .direction = {}}));
    CHECK(!dtvr::sightNow({.origin = {}, .direction = {0.0, 0.0, -1.0}},
                          {.origin = {0.0, kNotANumber, 0.0}, .direction = {0.0, 0.0, -1.0}}));
}

TEST(the_sight_is_from_the_dominant_eye_straight_ahead_of_the_head) {
    // A headset whose pictures each face 5 degrees outwards, as a Valve Index's; the eyes 6.4 cm apart, the head
    // 20 cm to the right of where the player recentered and turned a quarter to the left.
    constexpr double kOutwards = 5.0 * std::numbers::pi / 180.0;
    constexpr double kHalfApart = 0.032;
    const dtvr::Rotation head = dtvr::aboutUp(kQuarterTurn);
    const Vector3 middle{0.2, 0.0, 0.0};
    const EyeView left = eyeAt(middle + dtvr::rotate(head, {-kHalfApart, 0.0, 0.0}), head * dtvr::aboutUp(kOutwards));
    const EyeView right = eyeAt(middle + dtvr::rotate(head, {kHalfApart, 0.0, 0.0}), head * dtvr::aboutUp(-kOutwards));
    const auto leftEye = dtvr::stereo::eyeCamera(kCamera, {}, left, 1.0);
    const auto rightEye = dtvr::stereo::eyeCamera(kCamera, {}, right, 1.0);
    const AimRay sight = dtvr::stereo::sightRay(rightEye, leftEye);
    // The head looks along -x; its right eye is then 3.2 cm towards -z of the head's middle.
    checkVector(sight.direction, {-1.0, 0.0, 0.0});
    constexpr Vector3 kHead{100.2, 20.0, -300.0};  // in the world: the game's camera and the 20 cm
    checkVector(sight.origin, kHead + Vector3{0.0, 0.0, -kHalfApart});
    const AimRay other = dtvr::stereo::sightRay(leftEye, rightEye);
    checkVector(other.direction, sight.direction);
    checkVector(other.origin, kHead + Vector3{0.0, 0.0, kHalfApart});
}

TEST(aim_setter_is_found_by_its_beginning) {
    const auto place = dtvr::gamedata::findAimSetter(programOf(codeWith(1, kAimSetter), true));
    CHECK(place.has_value() && place.value_or(0) == kBefore);
    CHECK(!dtvr::gamedata::findAimSetter(programOf(codeWith(1, kAimSetter), false)));  // not in code
    CHECK(!dtvr::gamedata::findAimSetter(programOf(codeWith(2, kAimSetter), true)));   // twice: which one?
    // An update moves the ray in the world: still found, as long as its flag stays beside its origin.
    constexpr std::size_t kOriginAt = 69;
    constexpr std::size_t kFlagAt = 82;
    constexpr unsigned char kMoved = 0x20;
    std::array<unsigned char, kAimSetter.size()> moved = kAimSetter;
    moved.at(kOriginAt + 1) += kMoved;
    moved.at(kFlagAt + 1) += kMoved;
    CHECK(dtvr::gamedata::findAimSetter(programOf(codeWith(1, moved), true)).has_value());
    moved.at(kFlagAt + 1) += kMoved;
    CHECK(!dtvr::gamedata::findAimSetter(programOf(codeWith(1, moved), true)));
}
