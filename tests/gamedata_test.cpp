// gamedata_test.cpp - finding the function a game reads its settings with, in a made-up program.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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
