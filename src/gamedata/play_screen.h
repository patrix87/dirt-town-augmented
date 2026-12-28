// play_screen.h - what the game's play screen keeps in its own stack frame: whether its action wheel, the circular
// menu, is open. The mouse and the right stick then move on the wheel, and the game's camera stands still.
#pragma once
#include <cstddef>
#include <optional>
#include "gamedata/player_places.h"

namespace dtvr::gamedata {

// Render thread, once per frame. Consume even in a cab, where Dirt Town handles the change itself.
bool takeChangeView();

class PlayScreen {
  public:
    // Once, before the first frame: finds the wheel in the game's code, and says in the log when it is not found; then
    // wheelOpen says false.
    void find();

    // On the render thread, in a call of the game's renderer: world is the world it is given, stack where that call's
    // return address is on the stack. Whether the action wheel is open. False when that is not known: the renderer is
    // not called by the play screen (the main menu), or the wheel's byte is not one (then once in the log, and never
    // again). The play screen is looked for among the callers when world or stack change, and the log says what was
    // found; a frame costs two comparisons and one byte read.
    bool wheelOpen(const void *world, const void *stack);

  private:
    void look(const void *world, const void *stack, std::size_t wheelAt);

    std::optional<PlayScreenPlaces> places_;
    const std::byte *begin_ = nullptr;  // the play screen's code
    const std::byte *end_ = nullptr;
    const void *world_ = nullptr;  // the call the play screen was last looked for from
    const void *stack_ = nullptr;
    const std::byte *wheel_ = nullptr;  // the wheel's byte, when the play screen was among that call's callers
    bool looked_ = false;
    int lines_ = 0;  // written to the log about where the play screen is
};

}  // namespace dtvr::gamedata
