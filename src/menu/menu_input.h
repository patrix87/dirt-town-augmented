// menu_input.h - the game's SDL events into the menu's Dear ImGui context, while the menu is open. On the game's
// render thread, from its SDL_PollEvent (src/mod/sdl_hooks.cpp); nothing of SDL's state is changed.
#pragma once
#include <cstdint>
#include <optional>
#include <utility>
#include "common/keys.h"
#include "common/menu_input.h"
#include "mod/sdl_table.h"

namespace dtvr::menu {

// What kind of input an SDL event is.
menu_input::Input inputOf(const SDL_Event &event);

// Where the menu is, for the mouse: its picture's size, and on the flat game's window its place in the window's
// pixels, with so many of them to one of SDL's points. cursorShown: the game shows Windows' cursor, which then points
// in the menu; else the menu draws a pointer of its own, which the mouse's motion moves.
struct PointerArea {
    double width = 0.0;
    double height = 0.0;
    double left = 0.0;
    double top = 0.0;
    double density = 1.0;
    bool cursorShown = false;
};

class MenuInput {
  public:
    // The menu's own pointer in the middle of a picture of this size.
    void center(double width, double height) {
        pointer_ = {.x = width * 0.5, .y = height * 0.5};
    }

    // The event into the current Dear ImGui context. keyPressed: a key pressed, by where it is, with the modifiers
    // held, for choosing an action's key.
    void feed(const SDL_Event &event, const PointerArea &area, std::optional<KeyCombo> &keyPressed);

    // The gamepad's buttons the mod knows that are down now (a bit for each of SDL's numbers), into the current Dear
    // ImGui context as they change: the D-pad goes through the settings, A acts. Whether one changed.
    bool feedPad(std::uint32_t down);

    // The tabs the player asked to go on by since the last time, by the keypad's 7 and 9 and the gamepad's LB and RB:
    // -1 the one before.
    int takeTabSteps() {
        return std::exchange(tabSteps_, 0);
    }

    // Whether the gamepad's B was pressed since the last time: it closes the menu, as Escape does.
    bool takeBack() {
        return std::exchange(back_, false);
    }

  private:
    void feedKey(const SDL_KeyboardEvent &key, std::optional<KeyCombo> &keyPressed);
    void movePointer(const SDL_Event &event, const PointerArea &area);

    menu_input::Pointer pointer_;
    std::uint32_t padDown_ = 0;  // the gamepad's buttons, as last fed
    int tabSteps_ = 0;
    bool back_ = false;
};

}  // namespace dtvr::menu
