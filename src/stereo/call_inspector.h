// call_inspector.h - watching game functions of unknown signature: how often each is called, and how often with the
// game's camera as its fourth argument.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace dtvr::stereo {

constexpr std::size_t kMostInspected = 6;

struct CallCount {
    std::uint32_t calls = 0;
    std::uint32_t withCamera = 0;
};

// Starts watching these functions, at most kMostInspected; false when none could be hooked. Not from inside one of
// them.
bool startInspecting(std::span<void *const> functions);

// What the function at this place in the list was seen doing since.
CallCount inspected(std::size_t index);

void stopInspecting();

}  // namespace dtvr::stereo
