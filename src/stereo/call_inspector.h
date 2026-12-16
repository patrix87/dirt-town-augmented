// call_inspector.h - watching game functions of unknown signature: how often each is called, and how often with
// the arguments that are looked for.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace dtvr::stereo {

constexpr std::size_t kMostInspected = 6;

// The first four arguments, as the registers have them: whole numbers and pointers; anything where the function takes
// fewer, or fractions.
using Arguments = std::array<std::uint64_t, 4>;

// Whether these are the arguments that are looked for. Called on every thread that calls the function.
using ArgumentTest = std::function<bool(const Arguments &)>;

// Starts watching the first kMostInspected of these functions; false when none could be hooked. Not from inside one of
// them.
bool startInspecting(std::span<void *const> functions, ArgumentTest test);

void stopInspecting();

// The places, in the list, of the functions seen in so many frames with the right arguments in nearly every call, and
// not called more than a few times a frame. Writes what was seen to the log.
std::vector<std::size_t> matchingFunctions(std::span<void *const> functions, std::uint32_t frames);

}  // namespace dtvr::stereo
