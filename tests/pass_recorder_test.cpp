// pass_recorder_test.cpp - the unit tests of keeping one pass's calls and each slot's constants to play them again.
#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include "stereo/pass_recorder.h"
#include "test.h"

using dtvr::stereo::CallCode;
using dtvr::stereo::PassRecorder;

namespace {

constexpr CallCode kDraw = 7;  // a code of the SDL layer's own
constexpr CallCode kBind = 3;

template <std::size_t kSize>
std::array<std::byte, kSize> bytes(unsigned char value) {
    std::array<std::byte, kSize> filled{};
    filled.fill(static_cast<std::byte>(value));
    return filled;
}

bool same(std::span<const std::byte> one, std::span<const std::byte> other) {
    return one.size() == other.size() && std::equal(one.begin(), one.end(), other.begin());
}

}  // namespace

TEST(a_pass_keeps_its_calls_in_order_with_their_bytes_and_its_header) {
    PassRecorder recorder;
    recorder.runStarts();
    const auto header = bytes<24>(1);
    recorder.begin(header);
    CHECK(recorder.recording());
    const auto pipeline = bytes<8>(2);
    const auto draw = bytes<20>(3);
    recorder.record(kBind, pipeline);
    recorder.record(kDraw, draw);
    recorder.end();
    CHECK(!recorder.recording());
    CHECK(same(recorder.header(), header));
    CHECK(recorder.calls().size() == 2);
    CHECK(recorder.calls()[0].code == kBind && same(recorder.bytesOf(recorder.calls()[0]), pipeline));
    CHECK(recorder.calls()[1].code == kDraw && same(recorder.bytesOf(recorder.calls()[1]), draw));
    recorder.record(kDraw, draw);  // after its end: not part of it
    CHECK(recorder.calls().size() == 2);
}

TEST(a_pass_begins_with_the_constants_each_slot_had_before_it) {
    PassRecorder recorder;
    recorder.runStarts();
    const auto view = bytes<64>(4);
    const auto viewForEye = bytes<64>(5);
    const auto lights = bytes<32>(6);
    recorder.pushed(0, 0, view, viewForEye);  // between passes, as the game gives its view block
    recorder.pushed(1, 2, lights, lights);
    recorder.begin(bytes<4>(0));
    CHECK(recorder.calls().size() == 2);
    CHECK(recorder.calls()[0].code == dtvr::stereo::pushCode(0, 0));
    CHECK(same(recorder.bytesOf(recorder.calls()[0]), view));  // as the game gave it, to be made the other eye's
    CHECK(dtvr::stereo::isPush(recorder.calls()[1].code) && dtvr::stereo::stageOf(recorder.calls()[1].code) == 1 &&
          dtvr::stereo::slotOf(recorder.calls()[1].code) == 2);
    // In the pass: recorded, and what SDL got kept to be given again after the other eye's pass.
    const auto object = bytes<16>(7);
    const auto objectForEye = bytes<16>(8);
    recorder.pushed(0, 1, object, objectForEye);
    CHECK(recorder.calls().size() == 3 && same(recorder.bytesOf(recorder.calls()[2]), object));
    CHECK(same(recorder.sent(0, 0), viewForEye));
    CHECK(same(recorder.sent(0, 1), objectForEye));
    CHECK(recorder.sent(1, 0).empty());
}

// What the mod left as the game gave it for the eye drawn has nothing of an eye's in it.
TEST(constants_sent_as_given_are_the_same_for_both_eyes) {
    using dtvr::stereo::isSameForBoth;
    PassRecorder recorder;
    recorder.runStarts();
    const auto view = bytes<64>(4);
    const auto viewForEye = bytes<64>(5);
    const auto material = bytes<32>(6);
    recorder.pushed(1, 2, material, material);
    recorder.begin(bytes<4>(0));
    recorder.pushed(0, 0, view, viewForEye);
    recorder.pushed(1, 3, material, material);
    const auto calls = recorder.calls();
    CHECK(calls.size() == 3);
    CHECK(isSameForBoth(calls[0].code) && !isSameForBoth(calls[1].code) && isSameForBoth(calls[2].code));
    CHECK(dtvr::stereo::isPush(calls[2].code) && dtvr::stereo::stageOf(calls[2].code) == 1 &&
          dtvr::stereo::slotOf(calls[2].code) == 3);
    CHECK(same(recorder.bytesOf(calls[2]), material) && same(recorder.sent(1, 3), material));
}

TEST(a_run_starts_with_no_constants_in_any_slot) {
    PassRecorder recorder;
    const auto view = bytes<64>(4);
    recorder.pushed(0, 0, view, view);
    recorder.runStarts();
    recorder.begin(bytes<4>(0));
    CHECK(recorder.calls().empty());
    CHECK(recorder.sent(0, 0).empty());
}

TEST(recording_the_same_pass_again_allocates_nothing) {
    PassRecorder recorder;
    const auto header = bytes<32>(1);
    const auto view = bytes<2128>(2);
    const auto object = bytes<240>(3);
    const auto play = [&] {
        recorder.runStarts();
        recorder.pushed(0, 0, view, view);
        recorder.begin(header);
        constexpr int kDraws = 100;
        constexpr std::size_t kDrawBytes = 20;
        for (int i = 0; i < kDraws; i++) {
            recorder.pushed(0, 1, object, object);
            recorder.record(kDraw, std::span(object).first(kDrawBytes));
        }
        recorder.end();
    };
    play();
    const std::size_t held = recorder.capacity();
    const std::byte *const arena = recorder.header().data();
    for (int frame = 0; frame < 3; frame++) {
        play();
    }
    CHECK(recorder.capacity() == held);
    CHECK(recorder.header().data() == arena);
    CHECK(recorder.calls().size() == 201);
}

TEST(constants_of_a_slot_sdl_has_not_make_the_pass_unplayable) {
    PassRecorder recorder;
    recorder.runStarts();
    recorder.begin(bytes<4>(0));
    const auto block = bytes<16>(1);
    recorder.pushed(0, dtvr::stereo::kConstantSlots, block, block);
    CHECK(recorder.overflowed());
    recorder.begin(bytes<4>(0));
    CHECK(!recorder.overflowed());
}
