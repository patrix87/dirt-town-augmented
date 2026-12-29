// walk_way_test.cpp - walking where the player looks: the head's turn from the game's camera, the push turned by it,
// and finding the game's code that reads the walk's controls.
#include "test.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <span>
#include <vector>
#include "common/walk_way.h"
#include "gamedata/player_places.h"

using dtvr::Vector3;
using dtvr::WalkPush;

namespace {

constexpr double kTolerance = 1e-5;  // the pushes are floats, as the game has them
constexpr double kDegree = std::numbers::pi / 180.0;

// The walk's direction in the world, x and z, as the game makes it of a push and its camera's yaw (build 27535554,
// 0x97ac55): ahead times (sin, -cos) plus right times (cos, sin).
Vector3 gameWalk(const WalkPush &push, double cameraYaw) {
    const double sine = std::sin(cameraYaw);
    const double cosine = std::cos(cameraYaw);
    return {push.ahead * sine + push.right * cosine, 0.0, push.right * sine - push.ahead * cosine};
}

// Where a heading points, level: radians, positive to the right, 0 along -z.
Vector3 along(double heading) {
    return {std::sin(heading), 0.0, -std::cos(heading)};
}

// The play screen's code that reads the two walk controls, build 27535554, at 0x97ac25 in dirttown.exe; the two
// calls' distances are made to reach kReader in a small program (the game's are -0x96a0a2 and -0x96a0b9).
constexpr std::size_t kBefore = 64;  // bytes of other code before it
constexpr std::size_t kReader = 16;  // where the function it calls begins
constexpr std::array<unsigned char, 66> kWalkRead{
    0xba, 0x10, 0x00, 0x00, 0x00, 0x48, 0x89, 0xf9, 0xe8, 0xc3, 0xff, 0xff, 0xff, 0x49, 0x89, 0xe9, 0x45,
    0x89, 0xe0, 0xba, 0x11, 0x00, 0x00, 0x00, 0x48, 0x89, 0xf9, 0xc5, 0x78, 0x10, 0xc0, 0xe8, 0xac, 0xff,
    0xff, 0xff, 0xc5, 0xf8, 0x10, 0xf0, 0x4c, 0x8d, 0x84, 0x24, 0xf8, 0x09, 0x00, 0x00, 0xc4, 0xc1, 0x7a,
    0x10, 0x86, 0xe0, 0x5c, 0x03, 0x00, 0x48, 0x8d, 0x94, 0x24, 0xfc, 0x09, 0x00, 0x00, 0xe8};
// The same in build 27700264 (Steam's beta "staging5"), at 0x92abe1: each control's number after its other arguments.
constexpr std::array<unsigned char, 78> kNewWalkRead{
    0xba, 0x11, 0x00, 0x00, 0x00, 0x48, 0x89, 0xf1, 0xe8, 0xc3, 0xff, 0xff, 0xff, 0x48, 0x89, 0xf1,
    0x4d, 0x89, 0xe1, 0x45, 0x89, 0xf8, 0xba, 0x12, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x10, 0xc0, 0xe8,
    0xac, 0xff, 0xff, 0xff, 0x4c, 0x8d, 0x84, 0x24, 0x48, 0x0d, 0x00, 0x00, 0x48, 0x8d, 0x94, 0x24,
    0x4c, 0x0d, 0x00, 0x00, 0xc5, 0xf8, 0x10, 0xf0, 0xc5, 0xfa, 0x10, 0x87, 0x00, 0x3d, 0x02, 0x00,
    0xe8, 0xda, 0x98, 0xf7, 0x00, 0x48, 0x89, 0xf9, 0xc5, 0xfa, 0x10, 0xac, 0x24, 0x48};
constexpr std::size_t kAheadAt = 1;
constexpr std::size_t kAheadCallAt = 9;  // the call's distance, four bytes, the lowest first
constexpr std::size_t kRightAt = 20;
constexpr std::size_t kRightCallAt = 32;

std::vector<std::byte> codeWith(int copies, std::span<const unsigned char> read) {
    std::vector<std::byte> bytes(kBefore);
    for (int copy = 0; copy < copies; ++copy) {
        for (const unsigned char value : read) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        bytes.resize(bytes.size() + kBefore);
    }
    return bytes;
}

dtvr::gamedata::Program programOf(const std::vector<std::byte> &bytes, bool code) {
    return {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = code}}};
}

}  // namespace

TEST(head_turn_is_from_the_games_camera_and_positive_to_the_right) {
    constexpr double kYaw = 50.0 * kDegree;
    constexpr double kTurn = 30.0 * kDegree;
    CHECK_NEAR(dtvr::headTurn(along(kYaw), kYaw).value_or(1.0), 0.0, kTolerance);
    CHECK_NEAR(dtvr::headTurn(along(kYaw + kTurn), kYaw).value_or(0.0), kTurn, kTolerance);
    CHECK_NEAR(dtvr::headTurn(along(kYaw - kTurn), kYaw).value_or(0.0), -kTurn, kTolerance);
    // Looking up or down does not turn the walk, nor does the sight's length; over the shoulder is within half a turn.
    const Vector3 raised = along(kYaw + kTurn) * 3.0 + Vector3{0.0, 5.0, 0.0};
    CHECK_NEAR(dtvr::headTurn(raised, kYaw).value_or(0.0), kTurn, kTolerance);
    constexpr double kBehind = 170.0 * kDegree;
    CHECK_NEAR(dtvr::headTurn(along(-kBehind), kBehind).value_or(0.0), 20.0 * kDegree, kTolerance);
    // Straight up, or not a number: no turn is known.
    CHECK(!dtvr::headTurn({0.0, 1.0, 0.0}, kYaw));
    CHECK(!dtvr::headTurn(along(kYaw), std::numeric_limits<double>::quiet_NaN()));
    CHECK(!dtvr::headTurn({std::numeric_limits<double>::quiet_NaN(), 0.0, -1.0}, kYaw));
}

TEST(pushing_ahead_walks_where_the_head_looks) {
    constexpr double kYaw = -110.0 * kDegree;  // the game's camera, turned by the mouse
    for (const double degrees : {0.0, 25.0, -90.0, 135.0}) {
        const double head = kYaw + degrees * kDegree;  // where the head looks, in the world
        const double turn = dtvr::headTurn(along(head), kYaw).value_or(0.0);
        // Ahead goes where the head looks, right goes to its right, and a diagonal keeps its length.
        const Vector3 ahead = gameWalk(dtvr::turnedPush({.ahead = 1.0f, .right = 0.0f}, turn), kYaw);
        CHECK_NEAR(ahead.x, along(head).x, kTolerance);
        CHECK_NEAR(ahead.z, along(head).z, kTolerance);
        const Vector3 right = gameWalk(dtvr::turnedPush({.ahead = 0.0f, .right = 1.0f}, turn), kYaw);
        CHECK_NEAR(right.x, along(head + 90.0 * kDegree).x, kTolerance);
        CHECK_NEAR(right.z, along(head + 90.0 * kDegree).z, kTolerance);
        const WalkPush both = dtvr::turnedPush({.ahead = 1.0f, .right = -1.0f}, turn);
        CHECK_NEAR(std::hypot(both.ahead, both.right), std::numbers::sqrt2, kTolerance);
    }
    // The head straight ahead of the camera: the push is the player's.
    const WalkPush same = dtvr::turnedPush({.ahead = 0.4f, .right = -0.7f}, 0.0);
    CHECK_NEAR(same.ahead, 0.4, kTolerance);
    CHECK_NEAR(same.right, -0.7, kTolerance);
}

TEST(walk_controls_are_found_where_the_play_screen_reads_them) {
    const auto found = dtvr::gamedata::findWalkControls(programOf(codeWith(1, kWalkRead), true));
    CHECK(found.has_value());
    const dtvr::gamedata::WalkControls controls = found.value_or(dtvr::gamedata::WalkControls{});
    CHECK(controls.reader == kReader && controls.ahead == 0x10 && controls.right == 0x11);
    CHECK(!dtvr::gamedata::findWalkControls(programOf(codeWith(1, kWalkRead), false)));  // not in code
    CHECK(!dtvr::gamedata::findWalkControls(programOf(codeWith(2, kWalkRead), true)));   // twice: which one?
    const auto next = dtvr::gamedata::findWalkControls(programOf(codeWith(1, kNewWalkRead), true));
    const dtvr::gamedata::WalkControls nextControls = next.value_or(dtvr::gamedata::WalkControls{});
    CHECK(nextControls.reader == kReader && nextControls.ahead == 0x11 && nextControls.right == 0x12);
    // An update gives the controls other numbers: still found.
    constexpr unsigned char kOtherAhead = 0x21;
    constexpr unsigned char kOtherRight = 0x22;
    std::array<unsigned char, kWalkRead.size()> changed = kWalkRead;
    changed.at(kAheadAt) = kOtherAhead;
    changed.at(kRightAt) = kOtherRight;
    const auto moved = dtvr::gamedata::findWalkControls(programOf(codeWith(1, changed), true));
    CHECK(moved.has_value() && moved.value_or(dtvr::gamedata::WalkControls{}).ahead == kOtherAhead);
    // The same control twice, or two functions, or one outside the code: not the code the mod knows.
    changed.at(kRightAt) = kOtherAhead;
    CHECK(!dtvr::gamedata::findWalkControls(programOf(codeWith(1, changed), true)));
    std::array<unsigned char, kWalkRead.size()> other = kWalkRead;
    other.at(kRightCallAt) += 1;
    CHECK(!dtvr::gamedata::findWalkControls(programOf(codeWith(1, other), true)));
    std::array<unsigned char, kWalkRead.size()> outside = kWalkRead;
    constexpr unsigned char kFarBack = 0x10;                        // 240 bytes back: before the program
    constexpr std::array<unsigned char, 2> kAsFarBack{0xf9, 0xfe};  // the same place from the second call, 263 back
    outside.at(kAheadCallAt) = kFarBack;
    outside.at(kRightCallAt) = kAsFarBack[0];
    outside.at(kRightCallAt + 1) = kAsFarBack[1];
    CHECK(!dtvr::gamedata::findWalkControls(programOf(codeWith(1, outside), true)));
}
