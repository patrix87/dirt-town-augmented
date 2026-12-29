// game_code_test.cpp - reading a program for what it calls before one of its functions, as the mod finds the game's
// function that sets the size of the scene.
#include "test.h"
#include <cstddef>
#include <vector>
#include "stereo/game_code.h"

namespace {

// Each keeps something on the stack, as a function has an entry in the program's table only then; each its own size, as
// the linker makes one of two functions that are alike.
constexpr int kSome = 64;
constexpr int kMore = 96;
constexpr int kMost = 128;

__declspec(noinline) void setSize(int size) {
    volatile int kept[kSome] = {};
    kept[0] = size;
}

__declspec(noinline) void setLight(int light) {
    volatile int kept[kMore] = {};
    kept[1] = light;
}

__declspec(noinline) int draw(int frame) {
    volatile int kept[kMost] = {};
    kept[2] = frame;
    return kept[2];
}

// Each does something after it has drawn: a function that ends with a call may jump there instead.
__declspec(noinline) int drawMenu(int frame) {
    setLight(frame);
    setSize(frame);
    return draw(frame) + 1;
}

__declspec(noinline) int drawGarage(int frame) {
    setSize(frame + 1);
    const int drawn = draw(frame + 2);
    setLight(frame);
    return drawn;
}

__declspec(noinline) int drawMap(int frame) {
    setSize(frame);
    setLight(frame + 3);
    return draw(frame + 1) + 2;
}

}  // namespace

TEST(what_a_program_calls_before_a_function_is_found_the_most_frequent_first) {
    CHECK(drawMenu(1) == 2);
    CHECK(drawGarage(2) == 4);
    CHECK(drawMap(3) == 6);
    const std::vector<void *> before = dtvr::stereo::callsBefore(reinterpret_cast<const void *>(&draw));
    CHECK(before.size() == 2);
    CHECK(!before.empty() && before.front() == reinterpret_cast<void *>(&setSize));
    CHECK(before.size() == 2 && before.back() == reinterpret_cast<void *>(&setLight));
}

TEST(nothing_is_called_before_what_is_no_function) {
    int local = 0;
    CHECK(dtvr::stereo::callsBefore(&local).empty());
}
