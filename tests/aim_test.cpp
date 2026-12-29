// aim_test.cpp - aiming on foot along the player's line of sight: the ray's maths, the sight of two eyes, and finding
// the game's function that sets its aim.
#include "test.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numbers>
#include <span>
#include <vector>
#include "common/aim_ray.h"
#include "common/aim_spot.h"
#include "gamedata/aim_work.h"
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

// Further in that function, at 0xd263fc, where it calls the function that works out what the ray meets.
constexpr std::array<unsigned char, 29> kWorkCalled{0x48, 0x89, 0xda, 0x48, 0x89, 0xf1, 0xc5, 0xf8, 0x77, 0xe8,
                                                    0xc6, 0xf4, 0xff, 0xff, 0xc5, 0xfe, 0x6f, 0x06, 0x48, 0x89,
                                                    0xd9, 0xc5, 0xfe, 0x7f, 0x83, 0xa0, 0x0a, 0x00, 0x00};
constexpr std::size_t kWorkCalledAt = 0x7c;  // from the setter's beginning
constexpr std::size_t kWorkCallAt = 10;      // in kWorkCalled: the call's distance, from the 4 bytes' end

// That function, at 0xd258d0: its beginning, where it compares the tool with the spray can's (0xd25bd6), and where it
// loads the spray's reach (0xd25dae).
constexpr std::array<unsigned char, 14> kWorkBegins{0x41, 0x57, 0x41, 0x56, 0x57, 0x56, 0x53,
                                                    0x48, 0x81, 0xec, 0x90, 0x02, 0x00, 0x00};
constexpr std::array<unsigned char, 11> kSprayInHand{0x83, 0xbe, 0x88, 0x0a, 0x00, 0x00, 0x08, 0xc5, 0xf9, 0xef, 0xc0};
constexpr std::size_t kSprayInHandAt = 0x306;
constexpr std::array<unsigned char, 17> kSprayReach{0xc5, 0xfa, 0x10, 0xb6, 0xb4, 0x18, 0x01, 0x00, 0xb8,
                                                    0xff, 0xff, 0xff, 0xff, 0x4c, 0x8d, 0x84, 0x24};
constexpr std::size_t kSprayReachAt = 0x4de;
constexpr std::size_t kWorkBytes = 0xaa4;

// The chain's code: a distance compared with its reach (0x124a268), and its angle read (0xe4e307).
constexpr std::array<unsigned char, 16> kChainReached{0xc5, 0xfb, 0x51, 0xc0, 0xc5, 0xfb, 0x5a, 0xc0,
                                                      0xc5, 0xf8, 0x2f, 0x83, 0x88, 0x3d, 0x01, 0x00};
constexpr std::array<unsigned char, 8> kChainAngle{0xc5, 0xfa, 0x59, 0x83, 0xa4, 0x3d, 0x01, 0x00};

constexpr std::size_t kSetterAt = kBefore;
constexpr std::size_t kWorkAt = 0x200;
constexpr std::size_t kChainAt = kWorkAt + kWorkBytes;
constexpr std::size_t kProgramBytes = kChainAt + 0x100;

void put(std::vector<std::byte> &bytes, std::size_t place, std::span<const unsigned char> values) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        bytes.at(place + i) = static_cast<std::byte>(values[i]);
    }
}

// The distance of the setter's call, to the function it calls.
void putCall(std::vector<std::byte> &bytes) {
    const std::size_t call = kSetterAt + kWorkCalledAt + kWorkCallAt;
    constexpr std::uint32_t kLowByte = 0xFF;
    const auto distance = static_cast<std::uint32_t>(kWorkAt - (call + sizeof(std::uint32_t)));
    for (std::size_t i = 0; i < sizeof distance; ++i) {
        bytes.at(call + i) = static_cast<std::byte>((distance >> (8U * i)) & kLowByte);
    }
}

// The setter, the function it calls and the chain's code, each at a place of its own.
std::vector<std::byte> aimCode() {
    std::vector<std::byte> bytes(kProgramBytes);
    put(bytes, kSetterAt, kAimSetter);
    put(bytes, kSetterAt + kWorkCalledAt, kWorkCalled);
    putCall(bytes);
    put(bytes, kWorkAt, kWorkBegins);
    put(bytes, kWorkAt + kSprayInHandAt, kSprayInHand);
    put(bytes, kWorkAt + kSprayReachAt, kSprayReach);
    put(bytes, kChainAt, kChainReached);
    put(bytes, kChainAt + kBefore, kChainAngle);
    return bytes;
}

// The same places of the code in build 27700264 (Steam's beta "staging5"): the setter (0xc44ec0), where it calls the
// function (0xc44f3c), where that compares the tool (0xc446de) and loads the reach, and the chain's reach and angle
// (0xd21b6d and 0xd1e047), with other registers and other code in between.
constexpr std::array<unsigned char, 86> kNewAimSetter{
    0x56, 0x53, 0x48, 0x81, 0xec, 0x28, 0x01, 0x00, 0x00, 0xc4, 0xc1, 0x7a, 0x7e, 0x20, 0xc4, 0xc3, 0xd9, 0x22,
    0x48, 0x08, 0x01, 0xc5, 0xf0, 0x59, 0xc1, 0x48, 0x8d, 0x74, 0x24, 0x6f, 0x48, 0x89, 0xcb, 0x48, 0x83, 0xe6,
    0xe0, 0xc5, 0xfa, 0x16, 0xd8, 0xc5, 0xf8, 0x12, 0xd0, 0xc5, 0xf8, 0x58, 0xc3, 0xc5, 0xfa, 0x10, 0x1d, 0x87,
    0x22, 0xfc, 0x00, 0xc5, 0xf8, 0x58, 0xc2, 0xc5, 0xfe, 0x6f, 0x12, 0xc5, 0xfe, 0x7f, 0x91, 0xe0, 0x32, 0x01,
    0x00, 0xc5, 0xf8, 0x2f, 0xd8, 0x0f, 0x92, 0xc0, 0x88, 0x81, 0xc0, 0x32, 0x01, 0x00};
constexpr std::array<unsigned char, 48> kNewWorkCalled{
    0x48, 0x89, 0xda, 0x48, 0x89, 0xf1, 0xc5, 0xf8, 0x77, 0xe8, 0x36, 0xf4, 0xff, 0xff, 0xc5, 0xfe,
    0x6f, 0x06, 0x48, 0x89, 0xd9, 0x0f, 0xb6, 0x93, 0xc0, 0x32, 0x01, 0x00, 0x4c, 0x8d, 0x4c, 0x24,
    0x20, 0x4c, 0x8d, 0x44, 0x24, 0x30, 0xc5, 0xfe, 0x7f, 0x83, 0x40, 0x08, 0x00, 0x00, 0xc5, 0xfe};
constexpr std::array<unsigned char, 13> kNewSprayInHand{0x83, 0xbe, 0x20, 0x08, 0x00, 0x00, 0x08,
                                                        0x44, 0x0f, 0xb6, 0x54, 0x24, 0x40};
constexpr std::array<unsigned char, 17> kNewSprayReach{0xc5, 0xfa, 0x10, 0xb6, 0xbc, 0xe2, 0x00, 0x00, 0xb8,
                                                       0xff, 0xff, 0xff, 0xff, 0x4c, 0x8d, 0x84, 0x24};
constexpr std::array<unsigned char, 16> kNewChainReached{0xc5, 0xfb, 0x51, 0xc0, 0xc5, 0xfb, 0x5a, 0xc0,
                                                         0xc5, 0xf8, 0x2f, 0x87, 0x60, 0xfe, 0x00, 0x00};
constexpr std::array<unsigned char, 8> kNewChainAngle{0xc5, 0xfa, 0x59, 0x86, 0x7c, 0xfe, 0x00, 0x00};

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

// A world of the game, as far as the function that works out the aim reads it, and that function in its place: it
// tells what it was asked, and gives the record it was told to.
struct AimWorld {
    std::int32_t tool = static_cast<std::int32_t>(dtvr::HandTool::chain);
    float sprayReach = 3.5F;
    float chainReach = 2.5F;
};

constexpr dtvr::gamedata::AimWorkPlaces kWorldPlaces{.function = 0,
                                                     .tool = offsetof(AimWorld, tool),
                                                     .sprayReach = offsetof(AimWorld, sprayReach),
                                                     .chainReach = offsetof(AimWorld, chainReach)};

struct Asked {
    int times = 0;
    AimWorld world;
    std::array<std::byte, dtvr::gamedata::kAimRecordBytes> record{};
};

Asked &asked() {
    static Asked instance;
    return instance;
}

void *workOut(void *record, const void *world) {
    asked().times++;
    std::memcpy(&asked().world, world, sizeof(AimWorld));
    std::memcpy(record, asked().record.data(), asked().record.size());
    return record;
}

// What the function gives: whether there is a point, the point, and the machine it is on, -1 for none.
void answer(bool met, const dtvr::gamedata::WorldPoint &point, std::int32_t machine) {
    constexpr std::size_t kMachineAt = 0x70;
    asked() = {};
    asked().record.at(0) = met ? std::byte{1} : std::byte{0};
    std::memcpy(&asked().record.at(dtvr::gamedata::kAimRecordPointAt), point.data(), sizeof point);
    std::memcpy(&asked().record.at(kMachineAt), &machine, sizeof machine);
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

TEST(two_rays_are_apart_once_the_player_could_see_it) {
    constexpr double kDegree = std::numbers::pi / 180.0;
    const auto turned = [](double degrees) {
        constexpr Vector3 kEyesThere{200.0, 15.0, -50.0};
        return AimRay{.origin = kEyesThere,
                      .direction = {std::sin(degrees * kDegree), 0.0, -std::cos(degrees * kDegree)}};
    };
    const AimRay ray = turned(0.0);
    CHECK(!dtvr::apart(ray, ray));
    constexpr double kHeldStill = 0.03;  // degrees
    constexpr double kSeen = 0.07;
    constexpr double kBehind = 180.0;
    CHECK(!dtvr::apart(ray, turned(kHeldStill)) && !dtvr::apart(turned(-kHeldStill), ray));
    CHECK(dtvr::apart(ray, turned(kSeen)));
    CHECK(dtvr::apart(ray, turned(kBehind)));
    constexpr double kMillimetre = 0.001;
    AimRay moved = ray;
    moved.origin.y += kMillimetre;
    CHECK(!dtvr::apart(ray, moved));
    moved.origin.y += 2.0 * kMillimetre;
    CHECK(dtvr::apart(ray, moved));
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

TEST(what_the_aim_meets_is_found_from_the_function_that_sets_it) {
    const std::vector<std::byte> bytes = aimCode();
    const auto program = programOf(bytes, true);
    CHECK(dtvr::gamedata::findAimSetter(program) == kSetterAt);
    const auto places = dtvr::gamedata::findAimWork(program, kSetterAt);
    CHECK(places.has_value());
    const dtvr::gamedata::AimWorkPlaces found = places.value_or(dtvr::gamedata::AimWorkPlaces{});
    CHECK(found.function == kWorkAt && found.tool == 0xa88);
    CHECK(found.sprayReach == 0x118b4 && found.chainReach == 0x13d88);
    CHECK(!dtvr::gamedata::findAimWork(programOf(bytes, false), kSetterAt));  // not in code
    CHECK(!dtvr::gamedata::findAimWork(program, bytes.size()));               // no such place
}

TEST(what_the_aim_meets_is_found_in_the_next_build_too) {
    std::vector<std::byte> bytes = aimCode();
    put(bytes, kSetterAt, kNewAimSetter);
    put(bytes, kSetterAt + kWorkCalledAt, kNewWorkCalled);
    putCall(bytes);
    put(bytes, kWorkAt + kSprayInHandAt, kNewSprayInHand);
    put(bytes, kWorkAt + kSprayReachAt, kNewSprayReach);
    put(bytes, kChainAt, kNewChainReached);
    put(bytes, kChainAt + kBefore, kNewChainAngle);
    const auto program = programOf(bytes, true);
    CHECK(dtvr::gamedata::findAimSetter(program) == kSetterAt);
    const auto found = dtvr::gamedata::findAimWork(program, kSetterAt).value_or(dtvr::gamedata::AimWorkPlaces{});
    CHECK(found.function == kWorkAt && found.tool == 0x820);
    CHECK(found.sprayReach == 0xe2bc && found.chainReach == 0xfe60);
    // The tool compared in two places that differ: which one?
    constexpr std::size_t kToolAt = 2;  // in kNewSprayInHand
    std::array<unsigned char, kNewSprayInHand.size()> other = kNewSprayInHand;
    other.at(kToolAt) += 4;
    put(bytes, kWorkAt + kSprayInHandAt + kBefore, other);
    CHECK(!dtvr::gamedata::findAimWork(programOf(bytes, true), kSetterAt));
}

TEST(what_the_aim_meets_is_not_found_in_other_code) {
    const auto without = [](std::size_t place) {
        std::vector<std::byte> bytes = aimCode();
        constexpr std::byte kOther{0xCC};
        bytes.at(place) = kOther;
        return dtvr::gamedata::findAimWork(programOf(bytes, true), kSetterAt).has_value();
    };
    CHECK(!without(kSetterAt + kWorkCalledAt));
    CHECK(!without(kSetterAt + kWorkCalledAt + kWorkCallAt + 3));  // the call goes outside the code
    CHECK(!without(kWorkAt));                                      // another beginning
    CHECK(!without(kWorkAt + kSprayInHandAt));
    CHECK(!without(kWorkAt + kSprayReachAt));
    CHECK(!without(kChainAt));            // no distance compared with the chain's reach
    CHECK(!without(kChainAt + kBefore));  // no angle of the chain's
}

TEST(the_chains_reach_is_the_one_beside_its_angle) {
    constexpr std::size_t kPlaceAt = 12;  // in kChainReached
    constexpr unsigned char kMoved = 0x40;
    std::array<unsigned char, kChainReached.size()> other = kChainReached;
    other.at(kPlaceAt) += kMoved;
    // The same code with another place: a reach of something else.
    std::vector<std::byte> bytes = aimCode();
    put(bytes, kChainAt + 2 * kBefore, other);
    const auto places = dtvr::gamedata::findAimWork(programOf(bytes, true), kSetterAt);
    CHECK(places.value_or(dtvr::gamedata::AimWorkPlaces{}).chainReach == 0x13d88);
    // An angle beside that one too: which is the chain's?
    std::array<unsigned char, kChainAngle.size()> angle = kChainAngle;
    constexpr std::size_t kAngleAt = 4;  // in kChainAngle
    angle.at(kAngleAt) += kMoved;
    put(bytes, kChainAt + 3 * kBefore, angle);
    CHECK(!dtvr::gamedata::findAimWork(programOf(bytes, true), kSetterAt));
}

TEST(the_chain_is_asked_for_as_the_spray_can_and_the_world_put_back) {
    const dtvr::gamedata::AimWork work(kWorldPlaces, &workOut);
    AimWorld world;
    CHECK(work.found() && work.toolIn(&world) == static_cast<std::int32_t>(dtvr::HandTool::chain));
    constexpr dtvr::gamedata::WorldPoint kPoint{200.5, 14.25, -48.0, 0.0};
    constexpr std::int32_t kMachine = 3;
    answer(true, kPoint, kMachine);
    const auto onMachine = work.chainAim(&world);
    CHECK(asked().times == 1);
    CHECK(asked().world.tool == static_cast<std::int32_t>(dtvr::HandTool::spray));
    CHECK(asked().world.sprayReach == world.chainReach);
    const AimWorld games;
    CHECK(world.tool == games.tool && world.sprayReach == games.sprayReach && world.chainReach == games.chainReach);
    CHECK(onMachine.has_value());
    const dtvr::gamedata::ChainAim met = onMachine.value_or(dtvr::gamedata::ChainAim{});
    CHECK(met.point == kPoint && met.onObject && met.reachM == games.chainReach);
    answer(true, kPoint, -1);
    constexpr dtvr::gamedata::ChainAim kOnObject{.reachM = 0.0F, .point = std::nullopt, .onObject = true};
    CHECK(!work.chainAim(&world).value_or(kOnObject).onObject);  // the ground
    answer(false, kPoint, -1);
    const auto nothing = work.chainAim(&world);
    CHECK(nothing.has_value() && !nothing.value_or(dtvr::gamedata::ChainAim{}).point);  // no spot
}

TEST(the_chain_is_not_asked_for_with_a_reach_that_is_none) {
    const dtvr::gamedata::AimWork work(kWorldPlaces, &workOut);
    answer(true, {}, -1);
    for (const float reach : {0.0F, -1.0F, 1000.0F, std::numeric_limits<float>::quiet_NaN()}) {
        AimWorld world;
        world.chainReach = reach;
        CHECK(!work.chainAim(&world));
    }
    CHECK(asked().times == 0);
}
