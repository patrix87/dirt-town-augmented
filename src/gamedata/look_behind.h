// look_behind.h - when the game takes its own control "Look behind" for a tap: held it turns the view back, and let go
// sooner than the game's limit it centres it. Pure code, for the hook on the reading
// (src/gamedata/look_behind_hook.cpp) and the tests.
#pragma once
#include <optional>
#include <utility>

namespace dtvr::gamedata {

// The time is a clock's that never goes back and not the frames' sum: nothing asks while the game shows a menu or
// loads, and a control let go meanwhile was held for that long, so it is no late tap.
class TapWatch {
  public:
    // limit: the game's, seconds.
    explicit TapWatch(double limit = 0.0) : limit_(limit) {}

    // Once a frame, as the game asks. down: what the game is told. seconds: now.
    void read(bool down, double seconds) {
        if (down) {
            since_ = since_.value_or(seconds);
        } else if (const std::optional<double> since = std::exchange(since_, std::nullopt)) {
            tapped_ = tapped_ || seconds - *since < limit_;  // the game centres its camera now
        }
    }

    // Whether the game centred its camera since the last call.
    bool takeTap() {
        return std::exchange(tapped_, false);
    }

  private:
    double limit_;
    std::optional<double> since_;  // when it went down, seconds
    bool tapped_ = false;
};

}  // namespace dtvr::gamedata
