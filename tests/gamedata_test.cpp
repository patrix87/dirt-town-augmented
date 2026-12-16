// gamedata_test.cpp - finding the function a game reads its settings with, in a made-up program.
#include "test.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>
#include "gamedata/named_reader.h"

using dtvr::gamedata::findReader;
using dtvr::gamedata::Program;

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
