// gamedata_test.cpp - finding the function a game reads its settings with, in a made-up program.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>
#include "gamedata/named_reader.h"
#include "gamedata/player_places.h"
#include "gamedata/view_record.h"

using dtvr::gamedata::DrawListPlaces;
using dtvr::gamedata::findPlayerPlaces;
using dtvr::gamedata::findReader;
using dtvr::gamedata::Followed;
using dtvr::gamedata::isRideIn;
using dtvr::gamedata::kRideMachineAt;
using dtvr::gamedata::kRideRecordBytes;
using dtvr::gamedata::kRideRiderAt;
using dtvr::gamedata::looksLikeName;
using dtvr::gamedata::machineClass;
using dtvr::gamedata::Program;
using dtvr::gamedata::riderEntryIn;
using dtvr::gamedata::viewIn;
using dtvr::gamedata::ViewRecord;

namespace {

constexpr std::size_t kCodeBytes = 256;
constexpr std::size_t kReader = 200;
constexpr std::size_t kOtherReader = 220;

constexpr std::array<unsigned char, 3> kLoadName{0x48, 0x8D, 0x15};               // lea rdx, [rip + distance]
constexpr std::array<unsigned char, 5> kLoadPlace{0x4C, 0x8D, 0x44, 0x24, 0x08};  // lea r8, [rsp + 8]
constexpr std::array<unsigned char, 1> kCall{0xE8};

// Code first, then the names.
class FakeProgram {
  public:
    FakeProgram() : bytes_(kCodeBytes + 1) {}

    std::size_t name(std::string_view text) {
        const std::size_t place = bytes_.size();
        for (const char letter : text) {
            bytes_.push_back(static_cast<std::byte>(letter));
        }
        bytes_.push_back(std::byte{0});
        return place;
    }

    // lea rdx, [name]; lea r8, [rsp + 8]; call reader
    void call(std::size_t name, std::size_t reader) {
        constexpr std::size_t kGap = 3;
        put(kLoadName);
        putDistance(name);
        put(kLoadPlace);
        put(kCall);
        putDistance(reader);
        next_ += kGap;
    }

    Program program() const {
        return {.bytes = bytes_,
                .sections = {{.begin = 0, .size = kCodeBytes, .code = true},
                             {.begin = kCodeBytes, .size = bytes_.size() - kCodeBytes, .code = false}}};
    }

  private:
    void put(std::span<const unsigned char> values) {
        for (const unsigned char value : values) {
            bytes_.at(next_) = static_cast<std::byte>(value);
            next_++;
        }
    }

    void putDistance(std::size_t target) {
        const auto distance = static_cast<std::int32_t>(static_cast<std::ptrdiff_t>(target) -
                                                        static_cast<std::ptrdiff_t>(next_ + sizeof(std::int32_t)));
        std::memcpy(&bytes_.at(next_), &distance, sizeof distance);
        next_ += sizeof distance;
    }

    std::vector<std::byte> bytes_;
    std::size_t next_ = 0;
};

}  // namespace

TEST(reader_is_found_by_the_names_it_gets) {
    FakeProgram game;
    const std::size_t share = game.name("cab.share");
    const std::size_t pitch = game.name("cab.pitch");
    game.call(share, kReader);
    game.call(pitch, kReader);
    CHECK(findReader(game.program(), {"cab.share", "cab.pitch"}) == kReader);
    CHECK(!findReader(game.program(), {"cab.share", "cab.missing"}));
    CHECK(!findReader(game.program(), {"share"}));  // only the end of a name
}

TEST(reader_must_be_the_same_for_every_name) {
    FakeProgram game;
    const std::size_t share = game.name("cab.share");
    const std::size_t pitch = game.name("cab.pitch");
    game.call(share, kReader);
    game.call(pitch, kOtherReader);
    CHECK(!findReader(game.program(), {"cab.share", "cab.pitch"}));
    CHECK(findReader(game.program(), {"cab.pitch"}) == kOtherReader);
}

// As in build 27700264, at 0x5534c: the function that reads all the camera's settings (0x53cc0) looks each name up
// itself and keeps the value in the object it was given in rcx.
TEST(a_setting_read_in_place_is_found_by_its_name) {
    constexpr std::array<unsigned char, 22> kLoader{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56,
                                                    0x53, 0x48, 0x81, 0xec, 0x48, 0x01, 0x00, 0x00, 0x48, 0x89, 0xcb};
    constexpr std::array<unsigned char, 73> kLookedUp{
        0x48, 0x8d, 0x05, 0x00, 0x00, 0x00, 0x00, 0x48, 0xc7, 0x44, 0x24, 0x40, 0x10, 0x00, 0x00,
        0x00, 0x48, 0x89, 0x44, 0x24, 0x48, 0xe8, 0xaa, 0x52, 0x22, 0x01, 0xc5, 0xfa, 0x10, 0x8b,
        0x38, 0x01, 0x00, 0x00, 0x48, 0x8d, 0x8c, 0x24, 0xc0, 0x00, 0x00, 0x00, 0x48, 0x89, 0x84,
        0x24, 0xc0, 0x00, 0x00, 0x00, 0xe8, 0x1d, 0x5c, 0x22, 0x01, 0x48, 0x8d, 0x54, 0x24, 0x40,
        0x48, 0x8d, 0x4c, 0x24, 0x58, 0xc5, 0xfa, 0x11, 0x83, 0x38, 0x01, 0x00, 0x00};
    constexpr std::size_t kLoaderAt = 32;
    constexpr std::size_t kNameLoadedAt = 0x100;
    constexpr std::size_t kNameAt = 0x201;  // after a zero
    constexpr std::size_t kBytes = 0x240;
    constexpr std::size_t kLoadBytes = 7;
    std::vector<std::byte> bytes(kBytes);
    const auto put = [&bytes](std::span<const unsigned char> code, std::size_t place) {
        std::ranges::transform(code, bytes.begin() + static_cast<std::ptrdiff_t>(place),
                               [](unsigned char value) { return std::byte{value}; });
    };
    const auto find = [&bytes](std::string_view name) {
        return dtvr::gamedata::findKeptSetting(
            {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = true}}}, name);
    };
    constexpr std::string_view kName = "cab.share";
    put(kLoader, kLoaderAt);
    put(kLookedUp, kNameLoadedAt);
    constexpr std::uint32_t kDistance = kNameAt - (kNameLoadedAt + kLoadBytes);
    std::memcpy(&bytes.at(kNameLoadedAt + 3), &kDistance, sizeof kDistance);
    std::memcpy(&bytes.at(kNameAt), kName.data(), kName.size());
    const auto setting = find(kName);
    CHECK(setting && setting->loader == kLoaderAt && setting->field == 0x138 && setting->kept == kNameLoadedAt + 65);
    CHECK(!find("cab.pitch"));
    constexpr std::size_t kKeptFieldAt = kNameLoadedAt + 69;
    constexpr std::byte kOtherField{0x3c};
    bytes.at(kKeptFieldAt) = kOtherField;  // kept elsewhere than its default is
    CHECK(!find(kName));
    constexpr std::byte kField{0x38};
    bytes.at(kKeptFieldAt) = kField;
    CHECK(find(kName));
    constexpr std::byte kFromRdx{0xd3};
    bytes.at(kLoaderAt + kLoader.size() - 1) = kFromRdx;  // rbx is not the first argument
    CHECK(!find(kName));
}

namespace {

// The game's check whether the player walks, build 27366926, at 0xcb9f80 in dirttown.exe.
constexpr std::array<unsigned char, 89> kWalksCheck{
    0x48, 0x83, 0xec, 0x28, 0x83, 0xb9, 0xf0, 0x54, 0x01, 0x00, 0x02, 0x74, 0x0b, 0x31, 0xc0, 0x48, 0x83, 0xc4,
    0x28, 0xc3, 0x0f, 0x1f, 0x40, 0x00, 0x8b, 0x81, 0xec, 0x54, 0x01, 0x00, 0x85, 0xc0, 0x78, 0xeb, 0x4c, 0x8b,
    0x81, 0x10, 0x51, 0x01, 0x00, 0x48, 0x8b, 0x91, 0x18, 0x51, 0x01, 0x00, 0x4c, 0x29, 0xc2, 0x48, 0xc1, 0xfa,
    0x03, 0x48, 0x39, 0xd0, 0x73, 0xd1, 0x49, 0x8b, 0x14, 0xc0, 0x48, 0x85, 0xd2, 0x74, 0xc8, 0x48, 0x8b, 0x89,
    0xf0, 0x1f, 0x01, 0x00, 0xe8, 0x4f, 0xc1, 0xfe, 0xff, 0x48, 0x85, 0xc0, 0x0f, 0x95, 0xc0, 0xeb, 0xb6};

constexpr std::size_t kControls = 0x154f0;
constexpr std::size_t kIndex = 0x154ec;
constexpr std::size_t kMachines = 0x15110;

// The check, copies times, in a code section between other bytes.
std::vector<std::byte> codeWith(int copies) {
    constexpr std::size_t kGap = 16;
    std::vector<std::byte> bytes(kGap);
    for (int copy = 0; copy < copies; ++copy) {
        for (const unsigned char value : kWalksCheck) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        bytes.resize(bytes.size() + kGap);
    }
    return bytes;
}

Program programOf(const std::vector<std::byte> &bytes, bool code) {
    return {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = code}}};
}

}  // namespace

TEST(player_places_are_read_from_the_games_check) {
    const std::vector<std::byte> bytes = codeWith(1);
    const auto places = findPlayerPlaces(programOf(bytes, true));
    CHECK(places.has_value());
    CHECK(places.has_value() && places->controls == kControls);
    CHECK(places.has_value() && places->index == kIndex);
    CHECK(places.has_value() && places->machines == kMachines);
}

namespace {

// The same check in build 27535554 (2026-12-20), at 0xd145f0: the machine list is now its pointer and its count.
constexpr std::array<unsigned char, 80> kCountedWalksCheck{
    0x48, 0x83, 0xec, 0x28, 0x83, 0xb9, 0x60, 0x5b, 0x01, 0x00, 0x02, 0x74, 0x0b, 0x31, 0xc0, 0x48,
    0x83, 0xc4, 0x28, 0xc3, 0x0f, 0x1f, 0x40, 0x00, 0x8b, 0x81, 0x5c, 0x5b, 0x01, 0x00, 0x85, 0xc0,
    0x78, 0xeb, 0x48, 0x3b, 0x81, 0x68, 0x57, 0x01, 0x00, 0x73, 0xe2, 0x48, 0x8b, 0x91, 0x60, 0x57,
    0x01, 0x00, 0x48, 0x8b, 0x14, 0xc2, 0x48, 0x85, 0xd2, 0x74, 0xd2, 0x48, 0x8b, 0x89, 0xb0, 0x25,
    0x01, 0x00, 0xe8, 0x39, 0x8c, 0xfe, 0xff, 0x48, 0x85, 0xc0, 0x0f, 0x95, 0xc0, 0xeb, 0xc0, 0x90};

}  // namespace

TEST(player_places_are_read_from_the_updated_games_check) {
    std::vector<std::byte> bytes(16);
    for (const unsigned char value : kCountedWalksCheck) {
        bytes.push_back(static_cast<std::byte>(value));
    }
    bytes.resize(bytes.size() + 16);
    const auto places = findPlayerPlaces(programOf(bytes, true));
    constexpr std::size_t kNewControls = 0x15b60;
    constexpr std::size_t kNewIndex = 0x15b5c;
    constexpr std::size_t kNewMachines = 0x15760;
    CHECK(places.has_value());
    CHECK(places.has_value() && places->controls == kNewControls && places->index == kNewIndex);
    CHECK(places.has_value() && places->machines == kNewMachines && places->counted);
    const auto old = findPlayerPlaces(programOf(codeWith(1), true));
    CHECK(old.has_value() && !old->counted);
}

TEST(player_places_only_in_code_found_once) {
    CHECK(!findPlayerPlaces(programOf(codeWith(1), false)));
    CHECK(!findPlayerPlaces(programOf(codeWith(2), true)));
    CHECK(!findPlayerPlaces(programOf(codeWith(0), true)));
}

namespace {

// Where the game gets the player into a machine and reads the view, build 27366926, at 0x1047694 in dirttown.exe:
// mov edx, [rsi + 0x15500]; sub edx, 1; js.
constexpr std::array<unsigned char, 15> kViewRead{0x8b, 0x96, 0x00, 0x55, 0x01, 0x00, 0x83, 0xea,
                                                  0x01, 0x0f, 0x88, 0xf2, 0x2a, 0x00, 0x00};
constexpr std::size_t kView = 0x15500;

std::vector<std::byte> bytesOf(std::span<const unsigned char> values) {
    std::vector<std::byte> bytes(16);
    for (const unsigned char value : values) {
        bytes.push_back(static_cast<std::byte>(value));
    }
    constexpr std::size_t kAfter = 48;  // bytes, more than the longest pattern looked at
    bytes.resize(bytes.size() + kAfter);
    return bytes;
}

}  // namespace

TEST(view_place_is_read_where_the_player_gets_in) {
    const std::vector<std::byte> bytes = bytesOf(kViewRead);
    CHECK(findViewPlace(programOf(bytes, true), kControls) == kView);
    CHECK(!findViewPlace(programOf(bytes, false), kControls));
    CHECK(!findViewPlace(programOf(bytes, true), kView));  // not after controls
    constexpr std::size_t kSubtracted = 7;
    constexpr unsigned char kSubtractEcx = 0xe9;  // sub ecx, 1: another register than the one loaded
    std::array<unsigned char, kViewRead.size()> other = kViewRead;
    other.at(kSubtracted) = kSubtractEcx;
    CHECK(!findViewPlace(programOf(bytesOf(other), true), kControls));
}

// The same in build 27700264 (Steam's beta "staging5"), at 0xf79ec6: mov edi, [rdi + 0x11a60]; mov ecx, edi; mov [rsp +
// 0x90], edi; sub ecx, 1; js.
TEST(view_place_is_read_where_it_is_kept_first) {
    constexpr std::array<unsigned char, 20> kKept{0x8b, 0xbf, 0x60, 0x1a, 0x01, 0x00, 0x89, 0xf9, 0x89, 0xbc,
                                                  0x24, 0x90, 0x00, 0x00, 0x00, 0x83, 0xe9, 0x01, 0x0f, 0x88};
    constexpr std::size_t kNewControls = 0x11a50;
    CHECK(findViewPlace(programOf(bytesOf(kKept), true), kNewControls) == 0x11a60);
    constexpr std::size_t kSubtracted = 16;
    constexpr unsigned char kSubtractEdx = 0xea;  // sub edx, 1: not the copy
    std::array<unsigned char, kKept.size()> other = kKept;
    other.at(kSubtracted) = kSubtractEdx;
    CHECK(!findViewPlace(programOf(bytesOf(other), true), kNewControls));
}

TEST(view_place_found_twice_must_agree) {
    std::vector<std::byte> bytes = bytesOf(kViewRead);
    const std::vector<std::byte> again = bytesOf(kViewRead);
    bytes.insert(bytes.end(), again.begin(), again.end());
    CHECK(findViewPlace(programOf(bytes, true), kControls) == kView);
    std::array<unsigned char, kViewRead.size()> moved = kViewRead;
    constexpr unsigned char kMoved = 0x08;  // [rsi + 0x15508]
    moved.at(2) = kMoved;
    const std::vector<std::byte> differing = bytesOf(moved);
    bytes.insert(bytes.end(), differing.begin(), differing.end());
    CHECK(!findViewPlace(programOf(bytes, true), kControls));
}

namespace {

// The play screen's copy of the game's view from its record, build 27366926, at 0x910da0 in dirttown.exe:
// cmp byte ptr [r12 + 0x34a25], 0; jne; mov eax, [r12 + 0x34a08]; add eax, 1.
constexpr std::array<unsigned char, 26> kRecordCopy{0x41, 0x80, 0xbc, 0x24, 0x25, 0x4a, 0x03, 0x00, 0x00,
                                                    0x0f, 0x85, 0x8b, 0xf3, 0xff, 0xff, 0x41, 0x8b, 0x84,
                                                    0x24, 0x08, 0x4a, 0x03, 0x00, 0x83, 0xc0, 0x01};
// The same with rbx, which needs neither a REX byte nor an index byte: cmp byte ptr [rbx + 0x34a25], 0; jne;
// mov eax, [rbx + 0x34a08]; add eax, 1.
constexpr std::array<unsigned char, 22> kRecordCopyRbx{0x80, 0xbb, 0x25, 0x4a, 0x03, 0x00, 0x00, 0x0f,
                                                       0x85, 0x00, 0x00, 0x00, 0x00, 0x8b, 0x83, 0x08,
                                                       0x4a, 0x03, 0x00, 0x83, 0xc0, 0x01};
constexpr std::size_t kRecord = 0x34a00;

}  // namespace

TEST(view_record_is_found_where_the_play_screen_copies_it) {
    CHECK(findViewRecord(programOf(bytesOf(kRecordCopy), true)) == kRecord);
    CHECK(findViewRecord(programOf(bytesOf(kRecordCopyRbx), true)) == kRecord);
    CHECK(!findViewRecord(programOf(bytesOf(kRecordCopy), false)));
    std::vector<std::byte> twice = bytesOf(kRecordCopy);
    const std::vector<std::byte> again = bytesOf(kRecordCopyRbx);
    twice.insert(twice.end(), again.begin(), again.end());
    CHECK(!findViewRecord(programOf(twice, true)));  // found once only
    constexpr std::size_t kUnlessPlace = 4;
    constexpr unsigned char kOtherPlace = 0x26;  // not the record's byte that must be 0
    std::array<unsigned char, kRecordCopy.size()> other = kRecordCopy;
    other.at(kUnlessPlace) = kOtherPlace;
    CHECK(!findViewRecord(programOf(bytesOf(other), true)));
}

// The beginning of the game's function that works out a shadow map's matrix (build 27535554, 0xc63de0).
TEST(the_shadow_maps_matrix_is_found_by_its_functions_beginning) {
    constexpr std::array<unsigned char, 100> kBeginning{
        0x48, 0x81, 0xec, 0x08, 0x01, 0x00, 0x00, 0xc5, 0xf8, 0x11, 0xb4, 0x24, 0x80, 0x00, 0x00, 0x00, 0xc5,
        0xf8, 0x11, 0xbc, 0x24, 0x90, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x84, 0x24, 0xa0, 0x00, 0x00, 0x00,
        0xc5, 0x78, 0x11, 0x8c, 0x24, 0xb0, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x94, 0x24, 0xc0, 0x00, 0x00,
        0x00, 0xc5, 0x78, 0x11, 0x9c, 0x24, 0xd0, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xa4, 0x24, 0xe0, 0x00,
        0x00, 0x00, 0xc5, 0x78, 0x11, 0xac, 0x24, 0xf0, 0x00, 0x00, 0x00, 0xc5, 0xfa, 0x10, 0xb4, 0x24, 0x30,
        0x01, 0x00, 0x00, 0xc5, 0x7a, 0x7e, 0x0a, 0xc5, 0xca, 0x59, 0x35, 0x5c, 0x50, 0x1b, 0x01,
    };
    constexpr std::size_t kAt = 32;
    constexpr std::size_t kConstantAt = 97;  // in it: how far away its number is, which an update moves
    constexpr std::size_t kStackAt = 3;      // in it: how much of the stack it takes
    std::vector<std::byte> bytes(kAt);
    const auto add = [&bytes](std::span<const unsigned char> code) {
        std::ranges::transform(code, std::back_inserter(bytes), [](unsigned char value) { return std::byte{value}; });
        bytes.resize(bytes.size() + kAt);
    };
    const auto find = [&bytes](bool code) {
        return dtvr::gamedata::findShadowMatrix(
            {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = code}}});
    };
    add(kBeginning);
    CHECK(find(true) == kAt);
    CHECK(!find(false));  // not in code
    bytes.at(kAt + kConstantAt) = std::byte{1};
    CHECK(find(true) == kAt);
    add(kBeginning);
    CHECK(!find(true));  // twice: which one?
    bytes.at(kAt + kStackAt) = std::byte{1};
    CHECK(find(true) == 2 * kAt + kBeginning.size());  // the first is another function now
}

// The beginning of the game's function (build 27535554, 0x128510).
TEST(the_mirror_cameras_function_is_found_by_how_it_begins) {
    constexpr std::array<unsigned char, 130> kBeginning{
        0x48, 0x81, 0xec, 0x68, 0x01, 0x00, 0x00, 0xc5, 0xf8, 0x11, 0xb4, 0x24, 0xc0, 0x00, 0x00, 0x00, 0xc5,
        0xf8, 0x11, 0xbc, 0x24, 0xd0, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x84, 0x24, 0xe0, 0x00, 0x00, 0x00,
        0xc5, 0x78, 0x11, 0x8c, 0x24, 0xf0, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x94, 0x24, 0x00, 0x01, 0x00,
        0x00, 0xc5, 0x78, 0x11, 0x9c, 0x24, 0x10, 0x01, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xa4, 0x24, 0x20, 0x01,
        0x00, 0x00, 0xc5, 0x78, 0x11, 0xac, 0x24, 0x30, 0x01, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xb4, 0x24, 0x40,
        0x01, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xbc, 0x24, 0x50, 0x01, 0x00, 0x00, 0xc5, 0xfa, 0x10, 0x0d, 0x1b,
        0xa7, 0xc1, 0x01, 0xc5, 0x78, 0x10, 0x02, 0xc5, 0xfa, 0x11, 0x94, 0x24, 0x80, 0x01, 0x00, 0x00, 0x48,
        0x89, 0xc8, 0xc5, 0xfa, 0x10, 0x94, 0x24, 0x90, 0x01, 0x00, 0x00,
    };
    constexpr std::size_t kAt = 48;
    constexpr std::size_t kConstantAt = 101;  // in it: how far away its number is, which an update moves
    constexpr std::size_t kWidthAt = 126;     // in it: where the last argument is
    std::vector<std::byte> bytes(kAt);
    std::ranges::transform(kBeginning, std::back_inserter(bytes), [](unsigned char value) { return std::byte{value}; });
    bytes.resize(bytes.size() + kAt);
    const auto find = [&bytes] {
        return dtvr::gamedata::findMirrorCamera(
            {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = true}}});
    };
    CHECK(find() == kAt);
    bytes.at(kAt + kConstantAt) = std::byte{1};
    CHECK(find() == kAt);
    bytes.at(kAt + kWidthAt) = std::byte{1};
    CHECK(!find());
}

// The beginnings of the game's two functions (build 27535554, 0xca4460 and 0xc80c90), the first one's loop, and the
// renderer's call of the second.
TEST(the_functions_that_draw_the_mirrors_are_found_by_how_they_begin) {
    constexpr std::array<unsigned char, 144> kDraw{
        0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xec, 0xc8, 0x09, 0x00,
        0x00, 0xc5, 0xf8, 0x11, 0xb4, 0x24, 0x50, 0x09, 0x00, 0x00, 0xc5, 0xf8, 0x11, 0xbc, 0x24, 0x60, 0x09, 0x00,
        0x00, 0xc5, 0x78, 0x11, 0x84, 0x24, 0x70, 0x09, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x8c, 0x24, 0x80, 0x09, 0x00,
        0x00, 0xc5, 0x78, 0x11, 0x94, 0x24, 0x90, 0x09, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x9c, 0x24, 0xa0, 0x09, 0x00,
        0x00, 0xc5, 0x78, 0x11, 0xa4, 0x24, 0xb0, 0x09, 0x00, 0x00, 0x4c, 0x8b, 0xbc, 0x24, 0x30, 0x0a, 0x00, 0x00,
        0x4c, 0x89, 0x8c, 0x24, 0x28, 0x0a, 0x00, 0x00, 0x48, 0x89, 0xcb, 0x48, 0x89, 0xd6, 0x4c, 0x89, 0xc5, 0x48,
        0x83, 0xb9, 0xf0, 0x0a, 0x00, 0x00, 0x00, 0x0f, 0x84, 0x2a, 0x2a, 0x2a, 0x2a, 0xc5, 0xfa, 0x10, 0x05, 0x2a,
        0x2a, 0x2a, 0x2a, 0xc5, 0xfa, 0x10, 0x91, 0x5c, 0x06, 0x00, 0x00, 0x48, 0x8b, 0x91, 0x58, 0x0b, 0x00, 0x00};
    constexpr std::array<unsigned char, 31> kLoop{0x4d, 0x69, 0xd5, 0x70, 0x01, 0x00, 0x00, 0x48, 0x8b, 0x94, 0x24,
                                                  0x28, 0x0a, 0x00, 0x00, 0x41, 0xb8, 0x50, 0x08, 0x00, 0x00, 0x4c,
                                                  0x89, 0xe1, 0x4c, 0x03, 0x93, 0xe8, 0x0a, 0x00, 0x00};
    constexpr std::array<unsigned char, 15> kSelect{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                                    0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xec};
    // The renderer's call of it, with its arguments (0xcb5805, the same in build 27700264, at 0xbf96e5).
    constexpr std::array<unsigned char, 108> kSelected{
        0x48, 0x8d, 0x87, 0x44, 0x01, 0x00, 0x00, 0x48, 0x89, 0xd9, 0xc7, 0x44, 0x24, 0x48, 0x00, 0x00, 0x00, 0x00,
        0x48, 0x89, 0x44, 0x24, 0x40, 0x48, 0x8d, 0x87, 0x24, 0x01, 0x00, 0x00, 0x48, 0x8d, 0x97, 0xd0, 0x00, 0x00,
        0x00, 0x41, 0xb9, 0x01, 0x00, 0x00, 0x00, 0xc5, 0xfe, 0x7f, 0x84, 0x24, 0x50, 0x02, 0x00, 0x00, 0xc5, 0xfa,
        0x10, 0x83, 0x60, 0x06, 0x00, 0x00, 0x4c, 0x8d, 0x84, 0x24, 0x50, 0x02, 0x00, 0x00, 0x48, 0x89, 0x44, 0x24,
        0x30, 0x48, 0x89, 0x6c, 0x24, 0x28, 0xc5, 0xfa, 0x11, 0x44, 0x24, 0x38, 0xc5, 0xfa, 0x11, 0x74, 0x24, 0x20,
        0xc5, 0xf8, 0x77, 0xe8, 0x29, 0xb4, 0xfc, 0xff, 0x48, 0x81, 0xc7, 0x70, 0x01, 0x00, 0x00, 0x89, 0x47, 0xb0};
    constexpr std::size_t kDrawAt = 32;
    constexpr std::size_t kLoopAt = kDrawAt + 0x3a0;
    constexpr std::size_t kSelectAt = 0x500;
    constexpr std::size_t kSelectedAt = 0x600;
    constexpr std::size_t kCallAt = kSelectedAt + 0x5e;  // the call's distance
    constexpr std::size_t kBytes = 0x700;                // some after the last piece
    std::vector<std::byte> bytes(kBytes);
    const auto put = [&bytes](std::span<const unsigned char> code, std::size_t place) {
        std::ranges::transform(code, bytes.begin() + static_cast<std::ptrdiff_t>(place),
                               [](unsigned char value) { return std::byte{value}; });
    };
    put(kDraw, kDrawAt);
    put(kLoop, kLoopAt);
    put(kSelect, kSelectAt);
    put(kSelected, kSelectedAt);
    const auto distance = static_cast<std::uint32_t>(kSelectAt - (kCallAt + sizeof(std::uint32_t)));
    std::memcpy(&bytes.at(kCallAt), &distance, sizeof distance);
    const auto find = [&bytes] {
        return dtvr::gamedata::findMirrorDraws(
            {.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = true}}});
    };
    const auto places = find();
    CHECK(places && places->draw == kDrawAt && places->select == kSelectAt);
    bytes.at(kLoopAt + 3) = std::byte{1};  // entries of another size
    CHECK(!find());
    put(kLoop, kLoopAt);
    CHECK(find());
    bytes.at(kSelectAt) = std::byte{1};
    CHECK(!find());
    put(kSelect, kSelectAt);
    constexpr std::size_t kLastArgumentAt = kSelectedAt + 13;  // in kSelected: where the tenth argument goes
    constexpr std::byte kEleventh{0x50};
    bytes.at(kLastArgumentAt) = kEleventh;
    CHECK(!find());
    put(kSelected, kSelectedAt);
    std::memcpy(&bytes.at(kCallAt), &distance, sizeof distance);
    CHECK(find());
    // Build 27700264: the loop is further on, with its mirror and its first argument in other registers.
    constexpr std::array<unsigned char, 31> kNewLoop{0x4d, 0x69, 0xd4, 0x70, 0x01, 0x00, 0x00, 0x48, 0x8b, 0x94, 0x24,
                                                     0x28, 0x0a, 0x00, 0x00, 0x41, 0xb8, 0x50, 0x08, 0x00, 0x00, 0x4c,
                                                     0x89, 0xe9, 0x4c, 0x03, 0x93, 0xe8, 0x0a, 0x00, 0x00};
    put(std::array<unsigned char, kLoop.size()>{}, kLoopAt);
    CHECK(!find());
    constexpr std::size_t kFurtherOn = 0x30;
    put(kNewLoop, kLoopAt + kFurtherOn);
    CHECK(find());
}

TEST(machine_class_is_the_name_without_its_number) {
    CHECK(machineClass("large_loader_2") == "large_loader");
    CHECK(machineClass("large_loader") == "large_loader");
    CHECK(machineClass("dozer_10") == "dozer");
    CHECK(machineClass("walker") == "walker");
    CHECK(machineClass("loader_") == "loader_");
    CHECK(machineClass("a_b2") == "a_b2");
}

TEST(machine_name_looks_like_one) {
    CHECK(looksLikeName("large_loader_2"));
    CHECK(!looksLikeName(""));
    CHECK(!looksLikeName("Loader"));
    CHECK(!looksLikeName("dozer\x01"));
    CHECK(!looksLikeName(std::string_view("abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijkl")));
}

// The F8 dump's bytes in build 27535554, at 0x116907b.
TEST(draw_list_found_in_the_games_dump) {
    constexpr std::array<unsigned char, 22> kDump{0x49, 0x8B, 0x97, 0xB8, 0x6C, 0x01, 0x00, 0x49, 0x8B, 0x87, 0xB0,
                                                  0x6C, 0x01, 0x00, 0x48, 0x8D, 0x14, 0xD2, 0x48, 0xC1, 0xE2, 0x05};
    const std::vector<std::byte> dump = bytesOf(kDump);
    const auto places = findDrawList(programOf(dump, true));
    constexpr std::size_t kList = 0x16cb0;
    constexpr std::size_t kCount = 0x16cb8;
    CHECK(places.has_value() && places->list == kList && places->count == kCount);
    CHECK(!findDrawList(programOf(dump, false)));
    std::vector<std::byte> twice = dump;
    twice.insert(twice.end(), dump.begin(), dump.end());
    CHECK(!findDrawList(programOf(twice, true)));
    // Build 27700264, at 0x105664c: the world is in another register.
    constexpr std::array<unsigned char, 22> kNewDump{0x49, 0x8B, 0x96, 0xA8, 0x24, 0x01, 0x00, 0x49, 0x8B, 0x86, 0xA0,
                                                     0x24, 0x01, 0x00, 0x48, 0x8D, 0x14, 0xD2, 0x48, 0xC1, 0xE2, 0x05};
    const std::vector<std::byte> next = bytesOf(kNewDump);
    const auto moved = findDrawList(programOf(next, true));
    CHECK(moved.has_value() && moved->list == 0x124a0 && moved->count == 0x124a8);
}

// As in build 27535554: the second part of a step begins by reading the mark of a step begun (0x11ae400), the first
// part by calling the second (0x11b3e80), and sets the mark further on (0x11b9cf9), and the play screen calls the
// function between steps (0xe85e30, at 0x973f2a). Each function here is its pushes, a filler for the registers it
// saves, and the code that tells it.
TEST(step_functions_found_by_how_they_begin) {
    constexpr std::array<unsigned char, 15> kBegins{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                                    0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
    constexpr std::array<unsigned char, 20> kMarkRead{0x0F, 0xB6, 0x81, 0x88, 0x75, 0x01, 0x00, 0x49, 0x89, 0xCC,
                                                      0x88, 0x84, 0x24, 0xD3, 0x00, 0x00, 0x00, 0x84, 0xC0, 0x75};
    constexpr std::array<unsigned char, 1> kCallsSecond{0xE8};
    constexpr std::array<unsigned char, 8> kMarks{0x41, 0xC6, 0x86, 0x88, 0x75, 0x01, 0x00, 0x01};
    constexpr std::array<unsigned char, 15> kCallsBetween{0x48, 0x8B, 0x05, 0xAF, 0x86, 0x5A, 0x01, 0x4C,
                                                          0x89, 0xF1, 0xC5, 0xFA, 0x11, 0x00, 0xE8};
    constexpr std::size_t kFiller = 0x60;
    constexpr std::byte kNoOperation{0x90};
    constexpr std::size_t kBegun = 0x17588;
    std::vector<std::byte> code;
    const auto add = [&](std::span<const unsigned char> bytes) {
        for (const unsigned char value : bytes) {
            code.push_back(std::byte{value});
        }
    };
    const auto begin = [&] {
        const std::size_t place = code.size();
        add(kBegins);
        code.resize(code.size() + kFiller, kNoOperation);
        return place;
    };
    // A call to a place, its distance counted from its own end: backwards here, so the 32 bits wrap.
    const auto callTo = [&](std::size_t place) {
        const auto distance = static_cast<std::uint32_t>(place - (code.size() + sizeof(std::uint32_t)));
        for (std::size_t i = 0; i < sizeof distance; ++i) {
            code.push_back(std::byte{static_cast<unsigned char>(distance >> (8U * i))});
        }
    };
    const std::size_t second = begin();
    add(kMarkRead);
    const std::size_t between = begin();
    const std::size_t caller = begin();  // it calls the second too, but does not set the mark
    add(kCallsSecond);
    callTo(second);
    const std::size_t first = begin();
    add(kCallsSecond);
    callTo(second);
    const std::size_t called = code.size();
    add(kMarks);
    const std::size_t withoutBetween = code.size();
    add(kCallsBetween);
    callTo(between);
    const auto found = findStepFunctions(programOf(code, true));
    CHECK(caller < first);
    CHECK(found.has_value() && found->first == first && found->second == second && found->between == between &&
          found->begun == kBegun);
    CHECK(!findStepFunctions(programOf(code, false)));
    // Without the play screen's call: the two parts alone.
    const std::vector<std::byte> parts(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(withoutBetween));
    const auto alone = findStepFunctions(programOf(parts, true));
    CHECK(alone.has_value() && alone->first == first && alone->second == second && !alone->between);
    // The first part calls another function than the one that reads the mark: not the game as it is known.
    std::vector<std::byte> other = parts;
    other.at(called - 1) ^= std::byte{1};  // of the call's distance
    CHECK(!findStepFunctions(programOf(other, true)));
    // The mark set nowhere, or in two places.
    other = parts;
    other.at(called + 1) = kNoOperation;
    CHECK(!findStepFunctions(programOf(other, true)));
    other = parts;
    for (const unsigned char value : kMarks) {
        other.push_back(std::byte{value});
    }
    CHECK(!findStepFunctions(programOf(other, true)));
    // The mark read in two places: not known which.
    std::vector<std::byte> twice = parts;
    for (const unsigned char value : kMarkRead) {
        twice.push_back(std::byte{value});
    }
    CHECK(!findStepFunctions(programOf(twice, true)));
}

// The bytes of build 27535554: where the game adds a figure to its table (0xeab937), and a look-up of the player's
// walker (0xe89667).
TEST(figures_table_found_where_the_game_fills_it) {
    constexpr std::array<unsigned char, 65> kAdded{
        0x48, 0x8B, 0x86, 0x98, 0x70, 0x01, 0x00, 0x48, 0x3B, 0x86, 0xA0, 0x70, 0x01, 0x00, 0x0F, 0x84, 0xA0,
        0x6F, 0x00, 0x00, 0x48, 0x8B, 0xBC, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0x89, 0xC2, 0x48, 0xC1, 0xE2,
        0x05, 0x48, 0x03, 0x96, 0x90, 0x70, 0x01, 0x00, 0x48, 0x89, 0x3A, 0x48, 0x8B, 0xBC, 0x24, 0xA0, 0x00,
        0x00, 0x00, 0x4C, 0x89, 0x6A, 0x08, 0x48, 0x89, 0x7A, 0x10, 0x48, 0x89, 0x6A, 0x18};
    constexpr std::array<unsigned char, 17> kLookUp{0x48, 0x63, 0x93, 0x14, 0x5C, 0x01, 0x00, 0x48, 0x03,
                                                    0x93, 0x90, 0x56, 0x01, 0x00, 0x4C, 0x39, 0xC2};
    std::vector<std::byte> code = bytesOf(kAdded);
    const std::vector<std::byte> lookUp = bytesOf(kLookUp);
    code.insert(code.end(), lookUp.begin(), lookUp.end());
    code.insert(code.end(), lookUp.begin(), lookUp.end());  // many look-ups, all of the same place
    const auto places = findFigures(programOf(code, true));
    constexpr std::size_t kTable = 0x17090;
    constexpr std::size_t kPlayer = 0x15c14;
    CHECK(places.has_value() && places->table == kTable && places->player == kPlayer);
    std::array<unsigned char, kLookUp.size()> otherLookUp =
        kLookUp;  // a look-up of another place: the code is not as expected
    constexpr std::size_t kPlayerByte = 3;
    constexpr unsigned char kOtherPlayer = 0x18;
    otherLookUp.at(kPlayerByte) = kOtherPlayer;
    std::vector<std::byte> other = code;
    const std::vector<std::byte> otherBytes = bytesOf(otherLookUp);
    other.insert(other.end(), otherBytes.begin(), otherBytes.end());
    CHECK(!findFigures(programOf(other, true)));
    CHECK(!findFigures(programOf(lookUp, true)));
}

// The same in build 27700264 (Steam's beta "staging5"), at 0xd8f4af and 0x903cc9: other registers, none reloaded.
TEST(figures_table_found_in_the_next_build_too) {
    constexpr std::array<unsigned char, 49> kAdded{
        0x49, 0x8b, 0x86, 0x80, 0x26, 0x01, 0x00, 0x49, 0x3b, 0x86, 0x88, 0x26, 0x01, 0x00, 0x0f, 0x84, 0x7f,
        0x91, 0x00, 0x00, 0x48, 0x89, 0xc2, 0x48, 0xc1, 0xe2, 0x05, 0x49, 0x03, 0x96, 0x78, 0x26, 0x01, 0x00,
        0x4c, 0x89, 0x3a, 0x48, 0x89, 0x5a, 0x08, 0x48, 0x89, 0x6a, 0x10, 0x48, 0x89, 0x7a, 0x18};
    constexpr std::array<unsigned char, 17> kLookUp{0x48, 0x63, 0x96, 0x14, 0x1b, 0x01, 0x00, 0x48, 0x03,
                                                    0x96, 0x50, 0x17, 0x01, 0x00, 0x4c, 0x39, 0xc2};
    std::vector<std::byte> code = bytesOf(kAdded);
    const std::vector<std::byte> lookUp = bytesOf(kLookUp);
    code.insert(code.end(), lookUp.begin(), lookUp.end());
    const auto places = findFigures(programOf(code, true));
    CHECK(places.has_value() && places->table == 0x12678 && places->player == 0x11b14);
}

// The bytes of build 27535554: where the game notes the rider's entry of the draw list in its table of dirt bikes and
// snowmobiles (0xeac510), and where it goes through that table for a frame (0xe867f1).
TEST(rides_table_found_where_the_game_notes_the_rider) {
    constexpr std::array<unsigned char, 37> kNoted{0x48, 0x39, 0xC5, 0x48, 0x8B, 0x96, 0xB8, 0x6C, 0x01, 0x00,
                                                   0x48, 0x8B, 0x86, 0x48, 0x70, 0x01, 0x00, 0x41, 0x8D, 0x4E,
                                                   0xFF, 0x41, 0x0F, 0x94, 0xC0, 0x4A, 0x89, 0x54, 0x20, 0x10,
                                                   0x48, 0x3B, 0x96, 0xC0, 0x6C, 0x01, 0x00};
    constexpr std::array<unsigned char, 27> kPassed{0x48, 0x3B, 0x9E, 0x50, 0x70, 0x01, 0x00, 0x0F, 0x83,
                                                    0xBC, 0x03, 0x00, 0x00, 0x48, 0x89, 0xDA, 0x48, 0x89,
                                                    0xF1, 0x4C, 0x8B, 0xAE, 0x48, 0x70, 0x01, 0x00, 0xE8};
    constexpr DrawListPlaces kDrawList{.list = 0x16cb0, .count = 0x16cb8};
    constexpr std::size_t kTable = 0x17048;
    const std::vector<std::byte> noted = bytesOf(kNoted);
    const std::vector<std::byte> passed = bytesOf(kPassed);
    std::vector<std::byte> code = noted;
    code.insert(code.end(), passed.begin(), passed.end());
    const auto places = findRides(programOf(code, true), kDrawList);
    CHECK(places.has_value() && places->table == kTable);
    CHECK(!findRides(programOf(code, true), {.list = 0x16cc0, .count = 0x16cc8}));  // of another list
    CHECK(!findRides(programOf(noted, true), kDrawList));
    CHECK(!findRides(programOf(passed, true), kDrawList));
    std::vector<std::byte> twice = code;
    twice.insert(twice.end(), noted.begin(), noted.end());
    CHECK(!findRides(programOf(twice, true), kDrawList));
}

// The same in build 27700264 (Steam's beta "staging5"), at 0xd8ff09 and 0xd7a1a0.
TEST(rides_table_found_in_the_next_build_too) {
    constexpr std::array<unsigned char, 32> kNoted{0x49, 0x39, 0xc6, 0x49, 0x8b, 0x97, 0xa8, 0x24, 0x01, 0x00, 0x49,
                                                   0x8b, 0x87, 0x30, 0x26, 0x01, 0x00, 0x0f, 0x94, 0xc1, 0x48, 0x89,
                                                   0x54, 0x18, 0x10, 0x49, 0x3b, 0x97, 0xb0, 0x24, 0x01, 0x00};
    constexpr std::array<unsigned char, 27> kPassed{0x48, 0x3b, 0xae, 0x38, 0x26, 0x01, 0x00, 0x0f, 0x83,
                                                    0x72, 0x02, 0x00, 0x00, 0x48, 0x89, 0xea, 0x48, 0x89,
                                                    0xf1, 0x48, 0x8b, 0x9e, 0x30, 0x26, 0x01, 0x00, 0xe8};
    std::vector<std::byte> code = bytesOf(kNoted);
    const std::vector<std::byte> passed = bytesOf(kPassed);
    code.insert(code.end(), passed.begin(), passed.end());
    const auto places = findRides(programOf(code, true), {.list = 0x124a0, .count = 0x124a8});
    CHECK(places.has_value() && places->table == 0x12630);
    CHECK(!findRides(programOf(code, true), {.list = 0x124a8, .count = 0x124b0}));  // of another list
}

TEST(the_riders_entry_is_the_one_on_the_players_bike) {
    constexpr std::size_t kNumbers = kRideRecordBytes / sizeof(std::int64_t);
    constexpr std::size_t kRider = kRideRiderAt / sizeof(std::int64_t);
    constexpr std::size_t kMachine = kRideMachineAt / sizeof(std::int64_t);
    std::array<std::int64_t, 2 * kNumbers> records{};
    records.at(kRider) = -1;  // parked
    records.at(kMachine) = 3;
    constexpr std::int64_t kEntry = 120;
    constexpr std::int32_t kRidden = 5;
    records.at(kNumbers + kRider) = kEntry;
    records.at(kNumbers + kMachine) = kRidden;
    CHECK(riderEntryIn(records, kRidden) == kEntry);
    CHECK(!riderEntryIn(records, 3));
    CHECK(!riderEntryIn(records, 4));
    CHECK(!riderEntryIn({}, kRidden));
    CHECK(isRideIn(records, kRidden) && isRideIn(records, 3));  // parked too
    CHECK(!isRideIn(records, 4) && !isRideIn({}, kRidden));
}

TEST(the_record_of_the_view_says_what_it_follows_and_its_camera) {
    std::array<std::byte, ViewRecord::kBytes> record{};
    const auto put = [&record](std::size_t place, auto value) {
        std::memcpy(&record.at(place), &value, sizeof value);
    };
    constexpr std::int32_t kMachine = 7;
    constexpr std::array<double, 3> kPivot{1.0, 2.0, 3.0};
    constexpr std::array<double, 3> kLookAt{4.0, 5.0, 6.0};
    constexpr float kElevation = 0.25F;
    constexpr float kDistance = 6.0F;
    constexpr float kRaise = 0.75F;
    constexpr float kLookUp = 0.125F;
    CHECK(!viewIn(record));  // before a site is loaded
    put(ViewRecord::kTargetAt, std::uint8_t{2});
    put(ViewRecord::kIndexAt, kMachine);
    put(ViewRecord::kPivotAt, kPivot);
    put(ViewRecord::kLookAtAt, kLookAt);
    put(ViewRecord::kYawAt, 0.5F);
    put(ViewRecord::kElevationAt, kElevation);
    put(ViewRecord::kDistanceAt, kDistance);
    put(ViewRecord::kRaiseAt, kRaise);
    put(ViewRecord::kLookUpAt, kLookUp);
    const auto view = viewIn(record);
    CHECK(view.has_value() && view->followed == Followed::ride && view->machine == kMachine);
    CHECK(view && view->chase.pivot.y == kPivot[1] && view->chase.lookAt.z == kLookAt[2] && view->chase.yaw == 0.5);
    CHECK(view && view->chase.elevation == kElevation && view->chase.distance == kDistance &&
          view->chase.raise == kRaise);
    CHECK(view && view->chase.lookUp == kLookUp && !view->chase.behindMachine);
    put(ViewRecord::kTargetAt, std::uint8_t{1});
    const auto onMachine = viewIn(record);
    CHECK(onMachine && onMachine->chase.behindMachine);
    put(ViewRecord::kTargetAt, std::uint8_t{4});
    CHECK(!viewIn(record));
}

namespace {

// Where the play screen names what the player is in, build 27535554, at 0x97e9f9; the two texts' distances are made to
// reach the texts of a small program (the game's are 0x1450b56 and 0x1450b35).
constexpr std::size_t kWheelCodeAt = 16;
constexpr std::size_t kSecondCodeAt = 64;
constexpr std::size_t kTextsAt = 128;  // "wheel", "prompt", "ride" and "play", as the game has them
constexpr std::size_t kPlayTextAt = kTextsAt + 18;
constexpr std::array<unsigned char, 26> kWheelNamed{0x48, 0x8d, 0x15, 0x7b, 0x00, 0x00, 0x00, 0x80, 0xbc,
                                                    0x24, 0xb0, 0x20, 0x00, 0x00, 0x00, 0x48, 0x8d, 0x05,
                                                    0x5a, 0x00, 0x00, 0x00, 0x48, 0x0f, 0x45, 0xd0};
constexpr std::size_t kPlayDistanceAt = 3;
constexpr std::size_t kWheelDistanceAt = 18;

// A program with that code once, or twice with the second's texts as given, and the texts after the code.
std::vector<std::byte> wheelProgram(std::string_view texts, std::size_t secondPlay = 0, std::size_t secondWheel = 0) {
    std::vector<std::byte> bytes(kTextsAt);
    std::ranges::transform(kWheelNamed, bytes.begin() + kWheelCodeAt,
                           [](unsigned char value) { return static_cast<std::byte>(value); });
    if (secondPlay != 0) {
        std::ranges::transform(kWheelNamed, bytes.begin() + kSecondCodeAt,
                               [](unsigned char value) { return static_cast<std::byte>(value); });
        constexpr std::size_t kDistanceBytes = 4;
        bytes[kSecondCodeAt + kPlayDistanceAt] =
            static_cast<std::byte>(secondPlay - (kSecondCodeAt + kPlayDistanceAt + kDistanceBytes));
        bytes[kSecondCodeAt + kWheelDistanceAt] =
            static_cast<std::byte>(secondWheel - (kSecondCodeAt + kWheelDistanceAt + kDistanceBytes));
    }
    for (const char letter : texts) {
        bytes.push_back(static_cast<std::byte>(letter));
    }
    return bytes;
}

Program wheelSections(const std::vector<std::byte> &bytes, bool code) {
    return {.bytes = bytes,
            .sections = {{.begin = 0, .size = kTextsAt, .code = code},
                         {.begin = kTextsAt, .size = bytes.size() - kTextsAt, .code = false}}};
}

}  // namespace

TEST(action_wheel_is_found_where_the_play_screen_names_it) {
    using dtvr::gamedata::findActionWheel;
    using namespace std::string_view_literals;
    constexpr std::string_view kTexts = "wheel\0prompt\0ride\0play\0"sv;
    constexpr std::size_t kWheel = 0x20b0;
    const std::vector<std::byte> game = wheelProgram(kTexts);
    const auto places = findActionWheel(wheelSections(game, true));
    CHECK(places.has_value() && places->code == kWheelCodeAt && places->wheel == kWheel);
    CHECK(!findActionWheel(wheelSections(game, false)));  // not in code
    // Other texts: code of that shape names other things, as the game's at 0xa7b284 and 0xb27384.
    CHECK(!findActionWheel(wheelSections(wheelProgram("wheels\0prompt\0ride\0play\0"sv), true)));
    CHECK(!findActionWheel(wheelSections(wheelProgram("wheel\0prompt\0ride\0plays\0"sv), true)));
    constexpr std::size_t kPromptTextAt = kTextsAt + 6;
    constexpr std::size_t kRideTextAt = kTextsAt + 13;
    const std::vector<std::byte> others = wheelProgram(kTexts, kRideTextAt, kPromptTextAt);
    const auto among = findActionWheel(wheelSections(others, true));
    CHECK(among.has_value() && among->code == kWheelCodeAt);
    // The same texts named twice: which one is the play screen?
    CHECK(!findActionWheel(wheelSections(wheelProgram(kTexts, kPlayTextAt, kTextsAt), true)));
    // Texts outside the program.
    CHECK(!findActionWheel(wheelSections(wheelProgram(""sv), true)));
}

TEST(change_view_uses_the_games_digital_action_number) {
    using dtvr::gamedata::findChangeView;
    constexpr std::size_t kData = 64;
    constexpr std::size_t kRow = 112;
    constexpr std::size_t kAction = kData + 40;
    constexpr std::size_t kFunction = 32;
    constexpr std::size_t kName = kData + 2 * kRow;
    constexpr char kNames[] = "player.camera\0player.camera_behind";
    constexpr unsigned char kCode[] = {0x0F, 0xB6, 0x13, 0x49, 0x8B, 0x4F, 0x28, 0x41, 0xB8,
                                       1,    0,    0,    0,    0xE8, 14,   0,    0,    0,
                                       0x48, 0x83, 0xC3, 1,    0x48, 0x39, 0xDE, 0x75, 0xE5};
    constexpr unsigned char kStart[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                        0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
    std::array<std::byte, kName + sizeof kNames> bytes{};
    std::memcpy(bytes.data(), kCode, sizeof kCode);
    std::memcpy(&bytes[kFunction], kStart, sizeof kStart);
    std::memcpy(&bytes[kName], kNames, sizeof kNames);
    const auto camera = reinterpret_cast<std::uintptr_t>(&bytes[kName]);
    const auto behind = reinterpret_cast<std::uintptr_t>(&bytes[kName + sizeof "player.camera"]);
    std::memcpy(&bytes[kData], &camera, sizeof camera);
    std::memcpy(&bytes[kData + kRow], &behind, sizeof behind);
    const Program program{.bytes = bytes, .sections = {{0, kData, true}, {kData, bytes.size() - kData, false}}};
    constexpr std::uint8_t kMoved = 37;
    bytes[kAction] = std::byte{kMoved};
    CHECK(!findChangeView(program));
    bytes[kAction + 1] = std::byte{1};
    const auto view = findChangeView(program);
    CHECK(view && view->dispatch == kFunction && view->action == kMoved);
    bytes[kName] = std::byte{};
    CHECK(!findChangeView(program));
    bytes[kName] = std::byte{'p'};
    bytes[kFunction] = std::byte{};
    CHECK(!findChangeView(program));
}
