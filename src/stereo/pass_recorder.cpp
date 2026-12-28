// pass_recorder.cpp - one pass's calls and the constants of each slot, in arenas that keep their largest size.
#include "stereo/pass_recorder.h"
#include <algorithm>

namespace dtvr::stereo {

void PassRecorder::runStarts() {
    for (auto &stage : slots_) {
        for (Slot &slot : stage) {
            slot.pushed = false;
        }
    }
    recording_ = false;
}

void PassRecorder::begin(std::span<const std::byte> header) {
    arena_.clear();  // keeps its capacity
    calls_.clear();
    overflowed_ = false;
    recording_ = true;
    std::uint32_t first = 0;
    add(header, first);
    headerSize_ = static_cast<std::uint32_t>(header.size());
    for (std::size_t stage = 0; stage < kConstantStages; stage++) {
        for (std::size_t slot = 0; slot < kConstantSlots; slot++) {
            const Slot &held = slots_.at(stage).at(slot);
            if (held.pushed) {
                record(pushCode(stage, slot, held.sameForBoth), held.given);
            }
        }
    }
}

bool PassRecorder::add(std::span<const std::byte> bytes, std::uint32_t &first) {
    if (arena_.size() + bytes.size() > kMostBytes) {
        overflowed_ = true;
        return false;
    }
    first = static_cast<std::uint32_t>(arena_.size());
    arena_.insert(arena_.end(), bytes.begin(), bytes.end());
    return true;
}

void PassRecorder::record(CallCode code, std::span<const std::byte> bytes) {
    if (!recording_ || overflowed_) {
        return;
    }
    RecordedCall call{.code = code, .first = 0, .size = static_cast<std::uint32_t>(bytes.size())};
    if (add(bytes, call.first)) {
        calls_.push_back(call);
    }
}

void PassRecorder::pushed(std::size_t stage, std::size_t slot, std::span<const std::byte> given,
                          std::span<const std::byte> sent) {
    if (stage >= kConstantStages || slot >= kConstantSlots) {
        overflowed_ = overflowed_ || recording_;
        return;
    }
    Slot &held = slots_.at(stage).at(slot);
    held.given.assign(given.begin(), given.end());  // keeps its capacity
    held.pushed = true;
    held.sameForBoth = given.data() == sent.data();
    if (!held.sameForBoth) {
        held.sent.assign(sent.begin(), sent.end());
    }
    record(pushCode(stage, slot, held.sameForBoth), given);
}

std::span<const std::byte> PassRecorder::header() const {
    return std::span(arena_).first(std::min<std::size_t>(headerSize_, arena_.size()));
}

std::span<const std::byte> PassRecorder::bytesOf(const RecordedCall &call) const {
    if (static_cast<std::size_t>(call.first) + call.size > arena_.size()) {
        return {};
    }
    return std::span(arena_).subspan(call.first, call.size);
}

std::span<const std::byte> PassRecorder::sent(std::size_t stage, std::size_t slot) const {
    if (stage >= kConstantStages || slot >= kConstantSlots || !slots_.at(stage).at(slot).pushed) {
        return {};
    }
    const Slot &held = slots_.at(stage).at(slot);
    return held.sameForBoth ? held.given : held.sent;
}

std::size_t PassRecorder::capacity() const {
    std::size_t bytes = arena_.capacity() + calls_.capacity() * sizeof(RecordedCall);
    for (const auto &stage : slots_) {
        for (const Slot &slot : stage) {
            bytes += slot.given.capacity() + slot.sent.capacity();
        }
    }
    return bytes;
}

}  // namespace dtvr::stereo
