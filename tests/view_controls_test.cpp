// The game's own controls for the view (src/gamedata/view_controls.h, src/gamedata/look_behind.h): finding what the
// game does with a press of "Change view" and where it asks for "Look behind", in code and a table as the game's builds
// have them; and what the mod tells it of a tap and a hold of that one.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>
#include "gamedata/look_behind.h"
#include "gamedata/view_controls.h"

using dtvr::gamedata::findChangeView;
using dtvr::gamedata::findLookBehind;
using dtvr::gamedata::Program;
using dtvr::gamedata::TapWatch;

namespace {

// How a build of the game has the pieces.
struct Build {
    std::vector<unsigned char> key;     // a key's press, up to the call's distance (0x97ff2f; 0x92fb76)
    std::vector<unsigned char> button;  // a gamepad's button (0x9695c8; 0x918f9b)
    std::vector<unsigned char> behind;  // Look behind asked for, up to the call's distance (0x972037; 0x9216e2)
    std::vector<unsigned char> down;    // and while it is down, after the call and the jump (0x972054; 0x9216fc)
    std::vector<unsigned char> letGo;   // where the jump goes (0x976340; 0x92336d)
    std::size_t rowBytes = 0;           // of the table of controls
    unsigned char control = 0;          // Look behind's number
};

const Build &publicBuild() {
    static const Build kBuild{
        .key = {0x0f, 0xb6, 0x52, 0x28, 0x45, 0x31, 0xc0, 0x48, 0x8d, 0x8c, 0x24, 0x60, 0x25, 0x00, 0x00, 0xe8},
        .button = {0x0f, 0xb6, 0x13, 0x49, 0x8b, 0x4f, 0x28, 0x41, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xe8},
        .behind = {0x49, 0x89, 0xe9, 0x45, 0x89, 0xe0, 0xba, 0x15, 0x00, 0x00, 0x00, 0xe8},
        .down = {0xc5, 0xfb, 0x10, 0x9c, 0x24, 0xe0, 0x06, 0x00, 0x00, 0xc5, 0xe3, 0x58, 0x94, 0x24,
                 0x70, 0x06, 0x00, 0x00, 0xc5, 0xfb, 0x11, 0x94, 0x24, 0xe0, 0x06, 0x00, 0x00},
        .letGo = {0xc5, 0xfb, 0x10, 0x94, 0x24, 0xe0, 0x06, 0x00, 0x00, 0xc5, 0xf9, 0x57, 0xc0, 0xc5,
                  0xf9, 0x2f, 0xd0, 0x0f, 0x86, 0x18, 0xbd, 0xff, 0xff, 0xc5, 0xfb, 0x10, 0x05, 0x49,
                  0xd0, 0x45, 0x01, 0xc5, 0xf9, 0x2f, 0xc2, 0x0f, 0x87, 0x35, 0x5f, 0x00, 0x00, 0x48,
                  0xc7, 0x84, 0x24, 0xe0, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        .rowBytes = 0x70,
        .control = 0x15};
    return kBuild;
}

const Build &betaBuild() {
    static const Build kBuild{
        .key = {0x0f, 0xb6, 0x50, 0x28, 0x45, 0x31, 0xc0, 0x48, 0x8d, 0x8c, 0x24, 0x60, 0x25, 0x00, 0x00, 0xe8},
        .button = {0x0f, 0xb6, 0x13, 0x49, 0x8b, 0x4e, 0x28, 0x41, 0xb8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xc3, 0x01,
                   0xe8},
        .behind = {0xba, 0x16, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x8c, 0x24, 0xb0, 0x00, 0x00, 0x00, 0xe8},
        .down = {0xc5, 0xfb, 0x10, 0xb4, 0x24, 0x30, 0x06, 0x00, 0x00, 0xc5, 0xcb, 0x58, 0xb4, 0x24,
                 0xf0, 0x05, 0x00, 0x00, 0xc5, 0xfb, 0x11, 0xb4, 0x24, 0x30, 0x06, 0x00, 0x00},
        .letGo = {0xc5, 0xfb, 0x10, 0xb4, 0x24, 0x30, 0x06, 0x00, 0x00, 0xc5, 0xf9, 0x57, 0xc0, 0xc5,
                  0xf9, 0x2f, 0xf0, 0x0f, 0x86, 0x93, 0xe3, 0xff, 0xff, 0xc5, 0xfb, 0x10, 0x05, 0x6c,
                  0x2e, 0x2a, 0x01, 0xc5, 0xf9, 0x2f, 0xc6, 0x0f, 0x87, 0x78, 0x10, 0x00, 0x00, 0x48,
                  0xc7, 0x84, 0x24, 0x30, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        .rowBytes = 0x78,
        .control = 0x16};
    return kBuild;
}

constexpr std::size_t kDispatchAt = 0x20;
constexpr std::size_t kOtherAt = 0x30;  // another function
constexpr std::size_t kCodeBytes = 0x200;
constexpr std::size_t kBetween = 0x10;  // bytes between the pieces
constexpr std::size_t kNamesAt = 0x400;
constexpr std::size_t kNameBytes = 0x20;
constexpr std::size_t kLimitAt = 0x480;
constexpr std::size_t kProgramBytes = 0x500;
constexpr std::size_t kActionAt = 0x28;
constexpr std::size_t kControlAt = 0x2A;
constexpr std::byte kAction{19};
constexpr std::size_t kReaderAt = 0x30;  // the function that says whether a control is down
constexpr double kLimit = 0.25;          // seconds, a tap

// A program with those pieces, in memory where it stays: its table points into it.
class FakeProgram {
  public:
    explicit FakeProgram(const Build &build) : rowBytes_(build.rowBytes) {
        call(build.key, kDispatchAt);
        call(build.key, kDispatchAt);
        call(build.button, kDispatchAt);
        row(0, "player.grid");
        row(1, "player.camera");
        row(2, "player.camera_behind");
        at(1, kActionAt) = kAction;
        at(1, kActionAt + 1) = std::byte{1};
        at(2, kControlAt) = std::byte{build.control};
        askForBehind(build);
        std::memcpy(&bytes_.at(kLimitAt), &kLimit, sizeof kLimit);
    }

    // Where the play screen asks for Look behind and counts how long it is down, and where it is let go.
    void askForBehind(const Build &build) {
        constexpr std::array<unsigned char, 4> kIfNot{0x84, 0xc0, 0x0f, 0x84};  // test al, al; je
        constexpr std::size_t kLimitDistanceAt = 27;
        put(build.behind);
        putDistance(kReaderAt);
        put(kIfNot);
        letGoAt_ = filled_ + sizeof(std::uint32_t) + build.down.size() + kBetween;
        putDistance(letGoAt_);
        put(build.down);
        filled_ = letGoAt_;
        put(std::span(build.letGo).first(kLimitDistanceAt));
        putDistance(kLimitAt);
        put(std::span(build.letGo).subspan(kLimitDistanceAt + sizeof(std::uint32_t)));
        filled_ += kBetween;
    }

    std::byte &letGo(std::size_t place) {
        return bytes_.at(letGoAt_ + place);
    }

    void setLimit(double seconds) {
        std::memcpy(&bytes_.at(kLimitAt), &seconds, sizeof seconds);
    }

    // A call of the function at that place.
    void call(std::span<const unsigned char> piece, std::size_t function) {
        put(piece);
        putDistance(function);
        filled_ += kBetween;
    }

    // A row of the table with its name.
    void row(std::size_t index, std::string_view name) {
        const std::size_t text = kNamesAt + index * kNameBytes;
        std::ranges::transform(name, &bytes_.at(text), [](char letter) { return static_cast<std::byte>(letter); });
        const auto pointer = reinterpret_cast<std::uintptr_t>(&bytes_.at(text));
        std::memcpy(&at(index, 0), &pointer, sizeof pointer);
    }

    std::byte &at(std::size_t row, std::size_t place) {
        return bytes_.at(kCodeBytes + row * rowBytes_ + place);
    }

    Program program() const {
        return {.bytes = bytes_,
                .sections = {{.begin = 0, .size = kCodeBytes, .code = true},
                             {.begin = kCodeBytes, .size = kProgramBytes - kCodeBytes, .code = false}}};
    }

  private:
    void put(std::span<const unsigned char> piece) {
        std::ranges::transform(piece, &bytes_.at(filled_), [](unsigned char value) { return std::byte{value}; });
        filled_ += piece.size();
    }

    void putDistance(std::size_t place) {
        const auto distance = static_cast<std::uint32_t>(place - (filled_ + sizeof(std::uint32_t)));  // it wraps
        std::memcpy(&bytes_.at(filled_), &distance, sizeof distance);
        filled_ += sizeof distance;
    }

    alignas(std::uintptr_t) std::array<std::byte, kProgramBytes> bytes_{};
    std::size_t rowBytes_;
    std::size_t filled_ = 0x40;
    std::size_t letGoAt_ = 0;
};

}  // namespace

TEST(change_view_is_found_in_both_builds) {
    for (const Build *build : {&publicBuild(), &betaBuild()}) {
        const FakeProgram game(*build);
        const auto view = findChangeView(game.program());
        CHECK(view && view->dispatch == kDispatchAt && view->action == std::to_integer<std::uint8_t>(kAction));
    }
}

TEST(change_view_is_left_alone_where_the_games_code_is_another) {
    for (const Build *build : {&publicBuild(), &betaBuild()}) {
        FakeProgram apart(*build);
        apart.call(build->key, kOtherAt);  // one press goes to another function
        CHECK(!findChangeView(apart.program()));
        FakeProgram twice(*build);
        twice.call(build->button, kDispatchAt);
        CHECK(!findChangeView(twice.program()));
    }
}

TEST(change_view_is_left_alone_where_the_games_table_is_another) {
    FakeProgram none(publicBuild());
    none.at(1, kActionAt) = std::byte{0};  // no action
    CHECK(!findChangeView(none.program()));
    FakeProgram flag(publicBuild());
    flag.at(1, kActionAt + 1) = std::byte{0};  // a press does none
    CHECK(!findChangeView(flag.program()));
    FakeProgram named(publicBuild());
    named.row(1, "player.camerb");
    CHECK(!findChangeView(named.program()));
    constexpr std::string_view kSameName("player.camera\0", sizeof "player.camera");  // with its end
    FakeProgram twice(publicBuild());
    twice.row(2, kSameName);  // two of that name
    CHECK(!findChangeView(twice.program()));
}

TEST(look_behind_is_found_in_both_builds) {
    for (const Build *build : {&publicBuild(), &betaBuild()}) {
        const FakeProgram game(*build);
        const auto behind = findLookBehind(game.program());
        CHECK(behind && behind->reader == kReaderAt && behind->control == build->control && behind->limit == kLimit);
    }
}

TEST(look_behind_is_left_alone_where_the_game_is_another) {
    constexpr std::size_t kClockAt = 5;       // where it is let go: the clock's place in the stack frame, as read
    constexpr std::size_t kClockEndsAt = 45;  // and as set to 0
    for (const Build *build : {&publicBuild(), &betaBuild()}) {
        FakeProgram twice(*build);
        twice.askForBehind(*build);
        CHECK(!findLookBehind(twice.program()));
        for (const std::size_t place : {std::size_t{0}, kClockAt, kClockEndsAt}) {  // other code, or another clock
            FakeProgram other(*build);
            other.letGo(place) ^= std::byte{1};
            CHECK(!findLookBehind(other.program()));
        }
        for (const double seconds : {0.0, -kLimit, 60.0}) {
            FakeProgram limit(*build);
            limit.setLimit(seconds);
            CHECK(!findLookBehind(limit.program()));
        }
        FakeProgram control(*build);
        control.at(2, kControlAt) = std::byte{1};  // the table has another control there
        CHECK(!findLookBehind(control.program()));
        FakeProgram named(*build);
        named.row(2, "player.camera_behinc");
        CHECK(!findLookBehind(named.program()));
    }
}

namespace {

// The game asking for the control in each frame, at 100 frames a second.
struct Asking {
    TapWatch watch{kLimit};
    double seconds = 1000.0;
    int taps = 0;

    void frames(int number, bool down) {
        constexpr double kFrame = 0.01;
        for (int i = 0; i < number; i++) {
            seconds += kFrame;
            watch.read(down, seconds);
            taps += watch.takeTap() ? 1 : 0;
        }
    }
};

constexpr int kShort = 10;  // frames, a tap
constexpr int kLongPress = 40;

}  // namespace

TEST(a_tap_counts_as_it_is_let_go_and_a_hold_never) {
    Asking game;
    game.frames(kShort, true);
    CHECK(game.taps == 0);  // not yet known what it is
    game.frames(1, false);
    CHECK(game.taps == 1);
    game.frames(kShort, false);
    game.frames(kLongPress, true);
    game.frames(kShort, false);
    CHECK(game.taps == 1);
    game.frames(1, true);  // two with a single frame between
    game.frames(1, false);
    game.frames(1, true);
    game.frames(1, false);
    CHECK(game.taps == 3);
}

TEST(a_control_let_go_while_the_game_did_not_ask_is_no_late_tap) {
    Asking game;  // as in its own menu
    game.frames(1, true);
    game.seconds += 1.0;
    game.frames(kShort, false);
    CHECK(game.taps == 0);
}
