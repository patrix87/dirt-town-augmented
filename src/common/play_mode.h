// play_mode.h - the two ways the mod plays the game, in VR and on the desktop, and a value the player keeps for each.
// Pure code, for the mod, the settings' tabs and the tests.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace dtvr {

// VR while the headset is worn and shows the game, which it then paces; the desktop when the game is played flat, or
// while the headset is off (StereoView::worn, the one test of it: the frame rate limit, the menu on the monitor and the
// mirrors all follow it). It can change at any frame: the headset taken off is the desktop at once (product owner,
// 2026-12-23).
enum class PlayMode : std::uint8_t {
    vr,
    desktop,
};
constexpr std::size_t kPlayModes = 2;

// Its words in the log: "in VR", "on the desktop".
constexpr std::string_view playModeWords(PlayMode mode) {
    return mode == PlayMode::vr ? "in VR" : "on the desktop";
}

// A value the player keeps for each mode, such as the mirrors' turns: the one of the mode played now is the one used
// and changed, and the other one waits for its mode. Copied as a whole with the settings.
template <typename Value>
class PerMode {
  public:
    constexpr PerMode(Value inVr, Value onDesktop) : values_{std::move(inVr), std::move(onDesktop)} {}

    Value &operator[](PlayMode mode) {
        return values_.at(static_cast<std::size_t>(mode));
    }

    const Value &operator[](PlayMode mode) const {
        return values_.at(static_cast<std::size_t>(mode));
    }

    // Both, VR's first: for reading and writing them all.
    std::array<Value, kPlayModes> &all() {
        return values_;
    }

    const std::array<Value, kPlayModes> &all() const {
        return values_;
    }

  private:
    std::array<Value, kPlayModes> values_;
};

}  // namespace dtvr
