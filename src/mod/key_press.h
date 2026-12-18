// key_press.h - pressing a key of the keyboard for the player.
#pragma once
#include <optional>

namespace dtvr {

class KeyPress {
  public:
    // A Windows virtual key code. Nothing happens while the game does not have the keyboard.
    void press(int key, double now);

    // For each frame: lets the key go after a moment, long enough for the game to see it. now: seconds.
    void update(double now);

  private:
    std::optional<int> key_;  // held down
    double since_ = 0.0;
};

}  // namespace dtvr
