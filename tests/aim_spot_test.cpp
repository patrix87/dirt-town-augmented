// aim_spot_test.cpp - the spot where the tools on foot aim: which tools have one, its size beside the drill's, and
// finding the game's function for its drill's spot.
#include "test.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "common/aim_spot.h"
#include "gamedata/player_places.h"

namespace {

// Where the game's renderer asks for the drill's spot and works out its radius, build 27535554, at 0xcbce70 in
// dirttown.exe.
constexpr std::array<unsigned char, 122> kAsked{
    0x48, 0x8d, 0x96, 0x80, 0x00, 0x00, 0x00, 0x4c, 0x8d, 0x84, 0x24, 0xbf, 0x02, 0x00, 0x00, 0x48, 0x89, 0xe9,
    0xe8, 0x59, 0x4e, 0x10, 0x00, 0x84, 0xc0, 0x0f, 0x84, 0x11, 0xc3, 0xff, 0xff, 0xc5, 0xfd, 0x10, 0x8e, 0x80,
    0x00, 0x00, 0x00, 0xc4, 0xc1, 0x75, 0x5c, 0x0e, 0xc5, 0xd8, 0x57, 0xe4, 0xc5, 0xfa, 0x10, 0x2d, 0x98, 0xc1,
    0x15, 0x01, 0xc5, 0xfd, 0x5a, 0xc9, 0xc5, 0xf0, 0x59, 0xd1, 0xc5, 0xfa, 0x16, 0xc2, 0xc5, 0xe8, 0x12, 0xda,
    0xc5, 0xf8, 0x58, 0xc2, 0xc5, 0xf8, 0x58, 0xc3, 0xc5, 0xfa, 0x10, 0x9d, 0x10, 0x18, 0x01, 0x00, 0xc5, 0xd2,
    0x5f, 0xd3, 0xc5, 0xda, 0x10, 0xc0, 0xc5, 0xfa, 0x51, 0xc0, 0xc5, 0xfa, 0x5e, 0xc2, 0xc5, 0xfa, 0x5f, 0xc6,
    0xc5, 0xfa, 0x59, 0x85, 0x0c, 0x18, 0x01, 0x00, 0xc4, 0xe3, 0x71, 0x21, 0xc8, 0x30};

// The beginning of the function it calls there, at 0xdc1ce0: up to where it gives the aim's point.
constexpr std::array<unsigned char, 0x130> kGiver{
    0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xec, 0x18, 0x01, 0x00, 0x00, 0x48, 0x8d, 0x74, 0x24, 0x5f, 0x48, 0x89, 0xcb,
    0x48, 0x89, 0xd7, 0x4c, 0x89, 0xc5, 0x48, 0x83, 0xe6, 0xe0, 0x80, 0xb9, 0x65, 0x1b, 0x00, 0x00, 0x00, 0x74, 0x10,
    0xe8, 0x35, 0x29, 0xf5, 0xff, 0x41, 0x89, 0xc1, 0x84, 0xc0, 0x0f, 0x85, 0x6a, 0x01, 0x00, 0x00, 0x48, 0x89, 0xd9,
    0xe8, 0x22, 0x29, 0xf5, 0xff, 0x41, 0x89, 0xc1, 0x84, 0xc0, 0x0f, 0x84, 0xd9, 0x00, 0x00, 0x00, 0x83, 0xbb, 0x88,
    0x0a, 0x00, 0x00, 0x04, 0x0f, 0x85, 0x33, 0x01, 0x00, 0x00, 0x0f, 0xb6, 0x83, 0x50, 0x1b, 0x00, 0x00, 0x8d, 0x50,
    0xff, 0x80, 0xfa, 0x02, 0x0f, 0x86, 0x20, 0x01, 0x00, 0x00, 0x84, 0xc0, 0x0f, 0x84, 0xc7, 0x00, 0x00, 0x00, 0x4c,
    0x8b, 0x83, 0x68, 0x57, 0x01, 0x00, 0x48, 0x63, 0x93, 0x14, 0x5c, 0x01, 0x00, 0x48, 0x03, 0x93, 0x90, 0x56, 0x01,
    0x00, 0x4c, 0x39, 0xc2, 0x0f, 0x83, 0x90, 0x01, 0x00, 0x00, 0x48, 0x8b, 0x83, 0x60, 0x57, 0x01, 0x00, 0x48, 0x8b,
    0x04, 0xd0, 0x48, 0x85, 0xc0, 0x0f, 0x84, 0x7c, 0x01, 0x00, 0x00, 0x48, 0x89, 0xc2, 0x48, 0x89, 0xd9, 0xe8, 0x92,
    0x26, 0xf5, 0xff, 0x41, 0xb8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x89, 0xd9, 0x48, 0x89, 0xc2, 0xe8, 0x51, 0xfb, 0xff,
    0xff, 0x84, 0xc0, 0x0f, 0x85, 0x50, 0x01, 0x00, 0x00, 0xc6, 0x45, 0x00, 0x01, 0x45, 0x31, 0xc9, 0x45, 0x31, 0xc0,
    0x48, 0x89, 0xda, 0x48, 0xc7, 0x44, 0x24, 0x28, 0x00, 0x00, 0x00, 0x00, 0x48, 0x89, 0xf1, 0x48, 0xc7, 0x44, 0x24,
    0x20, 0x00, 0x00, 0x00, 0x00, 0xc5, 0xf8, 0x77, 0xe8, 0xbf, 0x46, 0xf6, 0xff, 0x44, 0x0f, 0xb6, 0x0e, 0x45, 0x84,
    0xc9, 0x0f, 0x85, 0xea, 0x00, 0x00, 0x00, 0xc6, 0x45, 0x00, 0x00, 0xc5, 0xfe, 0x6f, 0x83, 0xc0, 0x0a, 0x00, 0x00,
    0x44, 0x0f, 0xb6, 0x8b, 0xa0, 0x0a, 0x00, 0x00, 0xc5, 0xfe, 0x7f, 0x07, 0x45, 0x84, 0xc9, 0x0f, 0x84, 0xa9, 0x00,
    0x00, 0x00, 0xc5, 0xf8, 0x77, 0x44, 0x89, 0xc8, 0x48, 0x81, 0xc4, 0x18, 0x01, 0x00, 0x00, 0x5b, 0x5e, 0x5f, 0x5d};

constexpr std::size_t kBefore = 32;   // bytes of other code before the renderer's
constexpr std::size_t kBetween = 64;  // and between it and the function
constexpr std::size_t kCallAt = 19;   // in kAsked: the call's distance, from the 4 bytes' end
constexpr std::size_t kGiverAt = kBefore + kAsked.size() + kBetween;
constexpr std::uint32_t kLowByte = 0xFF;

void add(std::vector<std::byte> &bytes, std::span<const unsigned char> values) {
    for (const unsigned char value : values) {
        bytes.push_back(static_cast<std::byte>(value));
    }
}

// The renderer's code, copies times, then the function, in a section between other bytes; each call goes to the
// function.
std::vector<std::byte> codeWith(int copies, const std::array<unsigned char, kAsked.size()> &asked,
                                const std::array<unsigned char, kGiver.size()> &giver) {
    std::vector<std::byte> bytes(kBefore);
    std::vector<std::size_t> calls{bytes.size() + kCallAt};
    add(bytes, asked);
    bytes.resize(kGiverAt);
    add(bytes, giver);
    bytes.resize(bytes.size() + kBefore);
    for (int copy = 1; copy < copies; ++copy) {
        calls.push_back(bytes.size() + kCallAt);
        add(bytes, asked);
        bytes.resize(bytes.size() + kBefore);
    }
    for (const std::size_t call : calls) {
        const auto distance = static_cast<std::uint32_t>(kGiverAt - (call + sizeof(std::uint32_t)));
        for (std::size_t i = 0; i < sizeof distance; ++i) {
            bytes[call + i] = static_cast<std::byte>((distance >> (8U * i)) & kLowByte);
        }
    }
    return bytes;
}

dtvr::gamedata::Program programOf(const std::vector<std::byte> &bytes, bool code) {
    return {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = code}}};
}

}  // namespace

TEST(the_drills_spot_is_found_where_the_renderer_asks_for_it) {
    const auto places = dtvr::gamedata::findAimSpot(programOf(codeWith(1, kAsked, kGiver), true));
    CHECK(places.has_value());
    const dtvr::gamedata::AimSpotPlaces found = places.value_or(dtvr::gamedata::AimSpotPlaces{});
    CHECK(found.function == kGiverAt);
    CHECK(found.tool == 0xa88 && found.aimed == 0xaa0 && found.point == 0xac0 && found.size == 0x1180c);
    CHECK(!dtvr::gamedata::findAimSpot(programOf(codeWith(1, kAsked, kGiver), false)));  // not in code
    CHECK(!dtvr::gamedata::findAimSpot(programOf(codeWith(2, kAsked, kGiver), true)));   // twice: which one?
}

TEST(the_drills_spot_is_found_after_an_update_moved_the_worlds_places) {
    constexpr unsigned char kMoved = 0x20;
    constexpr std::size_t kFarAt = 84;       // in kAsked
    constexpr std::size_t kSizeAt = 112;     // in kAsked
    constexpr std::size_t kPointAt = 0x106;  // in kGiver
    constexpr std::size_t kAimedAt = 0x10e;  // in kGiver
    std::array<unsigned char, kAsked.size()> asked = kAsked;
    std::array<unsigned char, kGiver.size()> giver = kGiver;
    asked.at(kFarAt + 1) += kMoved;
    asked.at(kSizeAt + 1) += kMoved;
    giver.at(kPointAt + 1) += kMoved;
    giver.at(kAimedAt + 1) += kMoved;
    const auto places = dtvr::gamedata::findAimSpot(programOf(codeWith(1, asked, giver), true));
    CHECK(places.has_value() && places.value_or(dtvr::gamedata::AimSpotPlaces{}).point == 0x2ac0);
    // The radius and the distance it grows from are neighbours, and so are the aim's byte and its point: not
    // otherwise.
    asked.at(kSizeAt + 1) += kMoved;
    CHECK(!dtvr::gamedata::findAimSpot(programOf(codeWith(1, asked, giver), true)));
    asked.at(kSizeAt + 1) -= kMoved;
    giver.at(kAimedAt + 1) += kMoved;
    CHECK(!dtvr::gamedata::findAimSpot(programOf(codeWith(1, asked, giver), true)));
}

TEST(the_drills_spot_is_not_found_in_another_function) {
    std::array<unsigned char, kGiver.size()> giver = kGiver;
    constexpr unsigned char kPushRsi = 0x56;
    giver.at(0) = kPushRsi;  // another beginning: the arguments may be elsewhere
    CHECK(!dtvr::gamedata::findAimSpot(programOf(codeWith(1, kAsked, giver), true)));
    giver = kGiver;
    constexpr std::size_t kDrillAt = 0x4f;  // the number the tool is compared with
    constexpr unsigned char kAnotherTool = 0x05;
    giver.at(kDrillAt) = kAnotherTool;
    CHECK(!dtvr::gamedata::findAimSpot(programOf(codeWith(1, kAsked, giver), true)));
    // A call that goes outside the code.
    std::vector<std::byte> bytes = codeWith(1, kAsked, kGiver);
    constexpr std::byte kFarAway{0x7F};
    bytes.at(kBefore + kCallAt + 2) = kFarAway;
    CHECK(!dtvr::gamedata::findAimSpot(programOf(bytes, true)));
}

TEST(tools_that_are_aimed_have_a_spot) {
    using dtvr::HandTool;
    for (const HandTool tool :
         {HandTool::sticks, HandTool::chain, HandTool::dynamite, HandTool::anchor, HandTool::spray, HandTool::flags}) {
        CHECK(dtvr::aimsWithSpot(static_cast<std::int32_t>(tool)));
    }
    CHECK(!dtvr::aimsWithSpot(static_cast<std::int32_t>(HandTool::none)));       // nothing in the hand
    CHECK(!dtvr::aimsWithSpot(static_cast<std::int32_t>(HandTool::drill)));      // the game's own spot
    CHECK(!dtvr::aimsWithSpot(static_cast<std::int32_t>(HandTool::camera)));     // it would be in the pictures
    CHECK(!dtvr::aimsWithSpot(static_cast<std::int32_t>(HandTool::detonator)));  // fires from anywhere
    constexpr std::int32_t kUnknown = 10;
    CHECK(!dtvr::aimsWithSpot(kUnknown) && !dtvr::aimsWithSpot(-1));  // not a tool the mod knows
}

TEST(the_spot_is_smaller_than_the_drills_and_the_drills_stays_its_own) {
    constexpr float kDrills = 0.03F;  // metres: the game's drill_dot
    constexpr float kTolerance = 1e-6F;
    dtvr::SpotSize size;
    CHECK(size.forRun(kDrills, false) == kDrills);  // the drill's spot, or none: the game's setting as it is
    const float smaller = size.forRun(kDrills, true);
    CHECK_NEAR(smaller, kDrills * dtvr::kSpotScale, kTolerance);
    CHECK(smaller < kDrills);
    CHECK(size.forRun(smaller, true) == smaller);   // each run after: not smaller and smaller
    CHECK(size.forRun(smaller, false) == kDrills);  // the drill in the hand again: its own size back
    CHECK(size.forRun(kDrills, false) == kDrills);
    // The game read its settings again while the smaller one was there: the new one is the game's.
    constexpr float kNew = 0.05F;
    CHECK(size.forRun(kDrills, true) == smaller);
    CHECK_NEAR(size.forRun(kNew, true), kNew * dtvr::kSpotScale, kTolerance);
    CHECK(size.forRun(kNew, false) == kNew);
}
