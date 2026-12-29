// The game's own controls for the view (src/gamedata/view_controls.h): finding what the game does with a press of
// "Change view" in code and a table as the game's builds have them.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>
#include "gamedata/view_controls.h"

using dtvr::gamedata::findChangeView;
using dtvr::gamedata::Program;

namespace {

// How a build of the game has the pieces.
struct Build {
    std::vector<unsigned char> key;     // a key's press, up to the call's distance (0x97ff2f; 0x92fb76)
    std::vector<unsigned char> button;  // a gamepad's button (0x9695c8; 0x918f9b)
    std::size_t rowBytes = 0;           // of the table of controls
};

const Build &publicBuild() {
    static const Build kBuild{
        .key = {0x0f, 0xb6, 0x52, 0x28, 0x45, 0x31, 0xc0, 0x48, 0x8d, 0x8c, 0x24, 0x60, 0x25, 0x00, 0x00, 0xe8},
        .button = {0x0f, 0xb6, 0x13, 0x49, 0x8b, 0x4f, 0x28, 0x41, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xe8},
        .rowBytes = 0x70};
    return kBuild;
}

const Build &betaBuild() {
    static const Build kBuild{
        .key = {0x0f, 0xb6, 0x50, 0x28, 0x45, 0x31, 0xc0, 0x48, 0x8d, 0x8c, 0x24, 0x60, 0x25, 0x00, 0x00, 0xe8},
        .button = {0x0f, 0xb6, 0x13, 0x49, 0x8b, 0x4e, 0x28, 0x41, 0xb8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xc3, 0x01,
                   0xe8},
        .rowBytes = 0x78};
    return kBuild;
}

constexpr std::size_t kDispatchAt = 0x20;
constexpr std::size_t kOtherAt = 0x30;  // another function
constexpr std::size_t kCodeBytes = 0x200;
constexpr std::size_t kBetween = 0x10;  // bytes between the pieces
constexpr std::size_t kNamesAt = 0x300;
constexpr std::size_t kNameBytes = 0x20;
constexpr std::size_t kProgramBytes = 0x400;
constexpr std::size_t kActionAt = 0x28;
constexpr std::byte kAction{19};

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
    }

    // A call of the function at that place.
    void call(std::span<const unsigned char> piece, std::size_t function) {
        std::ranges::transform(piece, &bytes_.at(filled_), [](unsigned char value) { return std::byte{value}; });
        filled_ += piece.size();
        const auto distance = static_cast<std::uint32_t>(function - (filled_ + sizeof(std::uint32_t)));  // it wraps
        std::memcpy(&bytes_.at(filled_), &distance, sizeof distance);
        filled_ += sizeof distance + kBetween;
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
    alignas(std::uintptr_t) std::array<std::byte, kProgramBytes> bytes_{};
    std::size_t rowBytes_;
    std::size_t filled_ = 0x40;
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
    FakeProgram twice(publicBuild());
    twice.row(2, std::string_view("player.camera\0", 14));  // two of that name
    CHECK(!findChangeView(twice.program()));
}
