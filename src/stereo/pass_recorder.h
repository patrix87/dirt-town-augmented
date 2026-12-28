// pass_recorder.h - the calls of one pass of the game's renderer, kept to be made again for the other eye right after
// the pass ends (Eye Drawing: One Run), and the shader constants each stage and slot has, which SDL keeps from one pass
// to the next in a command buffer. Pure: what a call is, and how it is made again, is the SDL layer's
// (src/stereo/pass_replay.h); here each is a code and its bytes, in an arena that keeps its largest size, so that after
// the first frames nothing is allocated.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dtvr::stereo {

// What a recorded call is, for the layer that makes it again. The codes from kFirstPush on are the shader constants of
// a stage and slot (pushCode), those from kFirstSamePush on constants that are the same for both eyes; the others are
// that layer's.
using CallCode = std::uint16_t;

constexpr std::size_t kConstantStages = 2;  // vertex and fragment: a render pass has no compute constants
constexpr std::size_t kConstantSlots = 4;   // of a stage, SDL's
constexpr CallCode kFirstPush = 0xFF00;
constexpr CallCode kFirstSamePush = kFirstPush + kConstantStages * kConstantSlots;

constexpr CallCode pushCode(std::size_t stage, std::size_t slot, bool sameForBoth = false) {
    return static_cast<CallCode>((sameForBoth ? kFirstSamePush : kFirstPush) + stage * kConstantSlots + slot);
}

constexpr bool isPush(CallCode code) {
    return code >= kFirstPush && code < kFirstSamePush + kConstantStages * kConstantSlots;
}

constexpr bool isSameForBoth(CallCode code) {
    return code >= kFirstSamePush;
}

constexpr std::size_t stageOf(CallCode code) {
    return (code - kFirstPush) / kConstantSlots % kConstantStages;
}

constexpr std::size_t slotOf(CallCode code) {
    return (code - kFirstPush) % kConstantSlots;
}

struct RecordedCall {
    CallCode code = 0;
    std::uint32_t first = 0;  // where its bytes begin in the arena
    std::uint32_t size = 0;   // how many
};

class PassRecorder {
  public:
    // The most bytes a pass keeps: a pass that would need more is not recorded (overflowed()), as is no pass the game
    // could draw (some 5 000 draws of a few hundred bytes are 1.5 MB).
    static constexpr std::size_t kMostBytes = std::size_t{64} << 20U;

    // A run of the renderer begins: no stage or slot has constants yet.
    void runStarts();

    // A pass begins, to be recorded: header, what it draws into, in the SDL layer's bytes. Its first calls are the
    // constants each stage and slot has now, as the game gave them, so that the pass is played with them.
    void begin(std::span<const std::byte> header);

    // Whether a pass is being recorded.
    bool recording() const {
        return recording_;
    }

    // A call of the pass, while recording.
    void record(CallCode code, std::span<const std::byte> bytes);

    // The game gave constants to a stage and slot, in a pass or between passes, while the renderer runs: given, as the
    // game gave them, recorded in a pass and kept as the slot's; sent, what SDL got for this eye, kept to be given
    // again once the other eye's pass is played (restore). The same bytes, not copied: there was nothing of the eye's
    // to change in them, so nothing of the other's either, and they need not be looked through again.
    void pushed(std::size_t stage, std::size_t slot, std::span<const std::byte> given, std::span<const std::byte> sent);

    // The pass ends: its calls stay until the next begins.
    void end() {
        recording_ = false;
    }

    // The pass would have needed more than kMostBytes, or had a call of a stage or slot SDL has not: it cannot be
    // played again.
    bool overflowed() const {
        return overflowed_;
    }

    std::span<const std::byte> header() const;

    std::span<const RecordedCall> calls() const {
        return calls_;
    }

    std::span<const std::byte> bytesOf(const RecordedCall &call) const;

    // What SDL last got for this stage and slot for the eye drawn, to give again: empty when the slot has none.
    std::span<const std::byte> sent(std::size_t stage, std::size_t slot) const;

    // The bytes kept for a pass now, and for the slots: what the arenas hold.
    std::size_t capacity() const;

  private:
    struct Slot {
        std::vector<std::byte> given;
        std::vector<std::byte> sent;  // only when not the same for both
        bool pushed = false;
        bool sameForBoth = false;
    };

    bool add(std::span<const std::byte> bytes, std::uint32_t &first);

    std::vector<std::byte> arena_;
    std::vector<RecordedCall> calls_;
    std::uint32_t headerSize_ = 0;
    std::array<std::array<Slot, kConstantSlots>, kConstantStages> slots_{};
    bool recording_ = false;
    bool overflowed_ = false;
};

}  // namespace dtvr::stereo
