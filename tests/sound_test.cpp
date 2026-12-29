// The game's sound heard from the player's head: finding the game's function for its sound and the play screen's call
// of it (src/gamedata/sound_places.h), how long a pose of the head holds and what the function is given in the place of
// the game's camera (src/gamedata/head_listener.h), and the head between two eyes (headCamera in
// src/stereo/eye_camera.h).
#include "test.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <numbers>
#include <optional>
#include <span>
#include <vector>
#include "common/geometry.h"
#include "gamedata/head_listener.h"
#include "gamedata/sound_places.h"
#include "stereo/eye_camera.h"

using dtvr::gamedata::findSoundPlaces;
using dtvr::gamedata::HeadListener;
using dtvr::gamedata::HeadPose;
using dtvr::gamedata::ListenerCamera;
using dtvr::stereo::EyeCamera;
using dtvr::stereo::GameCamera;

namespace {

using Code = std::vector<unsigned char>;

// The function's beginning (build 27535554, 0xbb2720), down to its call for so much stack; then, further on, the camera
// kept in r13; then (0xbb27f4) the number 20, the two empty blocks and the camera's yaw, roll and pitch, with what is
// between them left out but for its length.
constexpr std::array<unsigned char, 18> kBeginning{0x41, 0x57, 0xb8, 0x28, 0x38, 0x00, 0x00, 0x41, 0x56,
                                                   0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0xe8};
constexpr std::array<unsigned char, 3> kKept{0x4d, 0x89, 0xc5};
constexpr std::array<unsigned char, 35> kYaw{0xc7, 0x84, 0x24, 0x90, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x41, 0xc5,
                                             0xfe, 0x7f, 0x84, 0x24, 0x94, 0x00, 0x00, 0x00, 0xc5, 0xfe, 0x7f, 0x84,
                                             0x24, 0xa8, 0x00, 0x00, 0x00, 0xc4, 0xc1, 0x7a, 0x10, 0x45, 0x20};
constexpr std::array<unsigned char, 6> kRoll{0xc4, 0xc1, 0x7a, 0x10, 0x45, 0x2c};
constexpr std::array<unsigned char, 6> kPitch{0xc4, 0xc1, 0x7a, 0x10, 0x45, 0x24};
// The play screen's arguments (0x9742fa): mov r8, [rsp + 0x6d8]; mov rcx, [rsp + 0x50f20]; vmovups xmm3, xmm12;
// mov rdx, r14. And those of the player of clips (0x9dcd8a): mov rcx, [rsp + 0x36c90]; vmovups xmm3, xmm13;
// mov r8, rdi; mov rdx, rbx.
constexpr std::array<unsigned char, 23> kPlayArguments{0x4c, 0x8b, 0x84, 0x24, 0xd8, 0x06, 0x00, 0x00,
                                                       0x48, 0x8b, 0x8c, 0x24, 0x20, 0x0f, 0x05, 0x00,
                                                       0xc5, 0x78, 0x11, 0xe3, 0x4c, 0x89, 0xf2};
constexpr std::array<unsigned char, 18> kClipArguments{0x48, 0x8b, 0x8c, 0x24, 0x90, 0x6c, 0x03, 0x00, 0xc5,
                                                       0x78, 0x11, 0xeb, 0x49, 0x89, 0xf8, 0x48, 0x89, 0xda};

constexpr unsigned char kCall = 0xe8;
constexpr std::size_t kFunctionAt = 0x40;
constexpr std::size_t kBetween = 0x20;  // bytes between the pieces

void add(Code &code, std::span<const unsigned char> piece) {
    code.insert(code.end(), piece.begin(), piece.end());
}

// A call of the function with these arguments before it. Where it returns to.
std::size_t addCall(Code &code, std::span<const unsigned char> arguments, std::size_t function = kFunctionAt) {
    add(code, arguments);
    code.push_back(kCall);
    const auto end = static_cast<std::uint32_t>(code.size() + sizeof(std::uint32_t));
    const std::uint32_t distance = static_cast<std::uint32_t>(function) - end;  // the 32 bits wrap
    std::array<unsigned char, sizeof distance> bytes{};
    std::memcpy(bytes.data(), &distance, sizeof distance);
    add(code, bytes);
    code.resize(code.size() + kBetween);
    return end;
}

// The function, with the camera kept by these bytes.
Code functionCode(std::span<const unsigned char> kept = kKept) {
    Code code(kFunctionAt);
    add(code, kBeginning);
    code.resize(code.size() + kBetween);
    add(code, kept);
    code.resize(code.size() + kBetween);
    add(code, kYaw);
    code.resize(code.size() + kBetween / 2);
    add(code, kRoll);
    code.resize(code.size() + kBetween);
    add(code, kPitch);
    code.resize(code.size() + kBetween);
    return code;
}

std::optional<dtvr::gamedata::SoundPlaces> placesIn(const Code &code, bool isCode = true) {
    std::vector<std::byte> bytes;
    std::ranges::transform(code, std::back_inserter(bytes), [](unsigned char value) { return std::byte{value}; });
    return findSoundPlaces({.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = isCode}}});
}

constexpr double kTolerance = 1e-6;

}  // namespace

TEST(the_sounds_function_is_found_with_the_play_screens_call_of_it) {
    Code code = functionCode();
    addCall(code, kClipArguments);
    CHECK(!placesIn(code));  // the clips' call only: whose camera is the player's?
    const std::size_t play = addCall(code, kPlayArguments);
    addCall(code, kPlayArguments, kFunctionAt + 1);  // another function's
    const auto found = placesIn(code);
    CHECK(found && found->function == kFunctionAt && found->playReturn == play);
    CHECK(!placesIn(code, false));  // not in code
    addCall(code, kPlayArguments);
    CHECK(!placesIn(code));  // twice: which one?
}

TEST(the_sounds_function_must_read_its_third_argument) {
    constexpr std::array<unsigned char, 3> kOther{0x4d, 0x89, 0xc4};  // mov r12, r8: not what the angles are read by
    Code other = functionCode(kOther);
    addCall(other, kPlayArguments);
    CHECK(!placesIn(other));
    Code whole = functionCode();
    addCall(whole, kPlayArguments);
    CHECK(placesIn(whole).has_value());
    const auto roll = std::ranges::search(whole, kRoll);
    constexpr unsigned char kNotRoll = 0x28;
    roll.back() = kNotRoll;
    CHECK(!placesIn(whole));
}

TEST(a_pose_of_the_head_holds_for_a_moment_only) {
    HeadListener listener;
    constexpr std::uint64_t kStart = 1000;  // milliseconds
    constexpr HeadPose kPose{.place = {1.0, 2.0, 3.0}, .yaw = 0.5F};
    CHECK(listener.recent(0) == nullptr && listener.recent(kStart) == nullptr);  // never in the headset
    listener.moved(kPose, kStart);
    const HeadPose *const now = listener.recent(kStart);
    CHECK(now != nullptr && now->place == kPose.place && now->yaw == kPose.yaw);
    CHECK(listener.recent(kStart + HeadListener::kHoldsMs) != nullptr);
    CHECK(listener.recent(kStart + HeadListener::kHoldsMs + 1) == nullptr);  // the headset off, or a site loading
    listener.moved({}, kStart * 2);
    CHECK(listener.recent(kStart * 2) != nullptr);
}

TEST(the_sound_is_given_a_copy_of_the_games_camera_with_the_head_in_it) {
    constexpr GameCamera kGame{.position = {10.0, 20.0, 30.0, 4.0},
                               .yaw = 1.0F,
                               .pitch = 0.1F,
                               .fovDegrees = 60.0F,
                               .roll = 0.2F,
                               .nearM = 0.3F,
                               .farM = 2000.0F};
    constexpr HeadPose kPose{.place = {11.0, 21.0, 31.0}, .yaw = -1.0F, .pitch = -0.1F, .roll = -0.2F};
    static_assert(ListenerCamera::kGameBytes == dtvr::stereo::kGameCameraBytes);
    static_assert(sizeof(ListenerCamera) == sizeof(GameCamera) && alignof(ListenerCamera) == alignof(GameCamera));
    const ListenerCamera copy = dtvr::gamedata::withHead(&kGame, kPose);
    GameCamera given;
    std::memcpy(&given, copy.bytes.data(), sizeof given);
    CHECK(std::ranges::equal(std::span(given.position).first(3), kPose.place));
    CHECK(given.yaw == kPose.yaw && given.pitch == kPose.pitch && given.roll == kPose.roll);
    CHECK(given.position[3] == kGame.position[3] && given.fovDegrees == kGame.fovDegrees);
    CHECK(given.nearM == kGame.nearM && given.farM == kGame.farM);
}

// On a bike: however the rider's head turns, the bike under them is as far away as from the game's camera, and in the
// middle; what is to the head's left is heard on the left.
TEST(on_a_bike_the_sound_is_as_far_from_it_as_in_the_game) {
    constexpr dtvr::Vector3 kHead{100.0, 11.7, -40.0};    // metres
    constexpr dtvr::Vector3 kEngine{100.0, 10.4, -40.0};  // below it
    constexpr dtvr::Vector3 kCamera{103.0, 12.6, -36.0};  // the game's, 5 m behind and to the right
    constexpr double kLevel = 5.0;
    const auto far = [](const dtvr::Vector3 &apart) {
        return std::sqrt(dot(apart, apart));
    };
    constexpr int kSteps = 24;  // of 15 degrees, all the way round
    for (int step = 0; step < kSteps; step++) {
        const double yaw = (2.0 * step / kSteps - 1.0) * std::numbers::pi;
        const HeadPose head{
            .place = {kHead.x, kHead.y, kHead.z}, .yaw = static_cast<float>(yaw), .pitch = -1.0F, .roll = 0.1F};
        const HeadPose heard = dtvr::gamedata::heardFromBehind(head, {kCamera.x, kCamera.y, kCamera.z});
        CHECK(heard.yaw == head.yaw && heard.pitch == head.pitch && heard.roll == head.roll);
        const dtvr::Vector3 place{heard.place[0], heard.place[1], heard.place[2]};
        CHECK_NEAR(far(kEngine - place), far(kEngine - kCamera), kTolerance);
        const dtvr::Vector3 right{std::cos(yaw), 0.0, std::sin(yaw)};
        CHECK_NEAR(dot(kEngine - place, right), 0.0, kTolerance);
        const dtvr::Vector3 toTheLeft = kHead - right * kLevel - place;
        CHECK_NEAR(dot(toTheLeft, right) / far({toTheLeft.x, 0.0, toTheLeft.z}), -std::sqrt(0.5), kTolerance);
    }
}

// The pose is a frame old: on a bike it goes on with the game's camera, but not with its jump, and elsewhere it stays.
TEST(on_a_bike_the_place_goes_along_with_the_games_camera) {
    using Place = std::array<double, 3>;  // metres
    constexpr Place kThen{0.0, 2.0, 5.0};
    constexpr Place kNow{0.1, 2.0, 4.6};      // 40 m/s at 100 frames a second
    constexpr Place kBehind{0.0, 2.0, -5.0};  // the game looks behind
    constexpr HeadPose kHead{.place = {0.0, 1.7, 0.0}};
    const HeadPose heard = dtvr::gamedata::heardFromBehind(kHead, kThen);
    const auto near = [](const Place &place, const Place &wanted) {
        return std::ranges::equal(place, wanted,
                                  [](double one, double other) { return std::fabs(one - other) < kTolerance; });
    };
    CHECK(near(placeNow(heard, kThen), kThen));
    CHECK(near(placeNow(heard, kNow), kNow));
    CHECK(near(placeNow(heard, kBehind), kThen));
    CHECK(near(placeNow(kHead, kNow), kHead.place));
    const GameCamera game{.position = {kNow[0], kNow[1], kNow[2], 0.0}};
    GameCamera given;
    std::memcpy(&given, dtvr::gamedata::withHead(&game, heard).bytes.data(), sizeof given);
    CHECK(near({given.position[0], given.position[1], given.position[2]}, kNow));
}

TEST(the_head_is_midway_between_canted_eyes) {
    constexpr double kQuarter = std::numbers::pi / 2.0;
    constexpr double kCant = std::numbers::pi / 18.0;
    constexpr double kDown = std::numbers::pi / 6.0;
    constexpr std::array<double, 3> kMiddle{5.0, 1.5, 7.0};  // metres, between the eyes
    constexpr double kApart = 0.03;                          // from there to each
    constexpr std::array<double, 3> kFrom{4.9, 1.6, 7.0};    // the one camera behind them
    // The head turned a quarter to the right and looking down; each eye's picture turned outwards.
    const dtvr::Rotation head = dtvr::aboutUp(-kQuarter) * dtvr::aboutRight(-kDown);
    EyeCamera left;
    left.worldFromEye = head * dtvr::aboutUp(kCant);
    left.camera.position = {kMiddle[0], kMiddle[1], kMiddle[2] - kApart, 0.0};
    EyeCamera right;
    right.worldFromEye = head * dtvr::aboutUp(-kCant);
    right.camera.position = {kMiddle[0], kMiddle[1], kMiddle[2] + kApart, 0.0};
    const GameCamera own = headCamera(left, right);
    CHECK_NEAR(own.yaw, kQuarter, kTolerance);
    CHECK_NEAR(own.pitch, -kDown, kTolerance);
    CHECK_NEAR(own.roll, 0.0, kTolerance);
    CHECK_NEAR(own.position[0], kMiddle[0], kTolerance);
    CHECK_NEAR(own.position[1], kMiddle[1], kTolerance);
    CHECK_NEAR(own.position[2], kMiddle[2], kTolerance);
    // Both drawn from one camera behind them: the eyes' own places count, not that camera's.
    for (EyeCamera *eye : {&left, &right}) {
        const double z = eye->camera.position[2];
        eye->camera.position = {kFrom[0], kFrom[1], kFrom[2], 0.0};
        eye->drawnFrom = {kMiddle[0] - kFrom[0], kMiddle[1] - kFrom[1], z - kFrom[2]};
    }
    const GameCamera paired = headCamera(left, right);
    CHECK_NEAR(paired.position[0], kMiddle[0], kTolerance);
    CHECK_NEAR(paired.position[1], kMiddle[1], kTolerance);
    CHECK_NEAR(paired.position[2], kMiddle[2], kTolerance);
    CHECK_NEAR(paired.yaw, kQuarter, kTolerance);
}
