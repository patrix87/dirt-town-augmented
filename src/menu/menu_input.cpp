// menu_input.cpp - from SDL's events to Dear ImGui's: the keys by where they are, the mouse, the wheel, typed text.
#include "menu/menu_input.h"
#include <array>
#include <bit>
#include "settings_ui/key_capture.h"
#include <imgui.h>

namespace dtvr::menu {
namespace {

using menu_input::Input;

// Dear ImGui's keys the menu uses, by SDL's scancodes (where they are), beside the letters, digits, F keys and the
// keypad's digits, which are in runs.
struct KeyPair {
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
    ImGuiKey key = ImGuiKey_None;
};

constexpr std::array<KeyPair, 25> kKeys{{
    {.scancode = SDL_SCANCODE_RETURN, .key = ImGuiKey_Enter},
    {.scancode = SDL_SCANCODE_ESCAPE, .key = ImGuiKey_Escape},
    {.scancode = SDL_SCANCODE_BACKSPACE, .key = ImGuiKey_Backspace},
    {.scancode = SDL_SCANCODE_TAB, .key = ImGuiKey_Tab},
    {.scancode = SDL_SCANCODE_SPACE, .key = ImGuiKey_Space},
    {.scancode = SDL_SCANCODE_MINUS, .key = ImGuiKey_Minus},
    {.scancode = SDL_SCANCODE_PERIOD, .key = ImGuiKey_Period},
    {.scancode = SDL_SCANCODE_INSERT, .key = ImGuiKey_Insert},
    {.scancode = SDL_SCANCODE_HOME, .key = ImGuiKey_Home},
    {.scancode = SDL_SCANCODE_PAGEUP, .key = ImGuiKey_PageUp},
    {.scancode = SDL_SCANCODE_DELETE, .key = ImGuiKey_Delete},
    {.scancode = SDL_SCANCODE_END, .key = ImGuiKey_End},
    {.scancode = SDL_SCANCODE_PAGEDOWN, .key = ImGuiKey_PageDown},
    {.scancode = SDL_SCANCODE_RIGHT, .key = ImGuiKey_RightArrow},
    {.scancode = SDL_SCANCODE_LEFT, .key = ImGuiKey_LeftArrow},
    {.scancode = SDL_SCANCODE_DOWN, .key = ImGuiKey_DownArrow},
    {.scancode = SDL_SCANCODE_UP, .key = ImGuiKey_UpArrow},
    {.scancode = SDL_SCANCODE_KP_ENTER, .key = ImGuiKey_KeypadEnter},
    {.scancode = SDL_SCANCODE_KP_PERIOD, .key = ImGuiKey_KeypadDecimal},
    {.scancode = SDL_SCANCODE_LCTRL, .key = ImGuiKey_LeftCtrl},
    {.scancode = SDL_SCANCODE_LSHIFT, .key = ImGuiKey_LeftShift},
    {.scancode = SDL_SCANCODE_LALT, .key = ImGuiKey_LeftAlt},
    {.scancode = SDL_SCANCODE_RCTRL, .key = ImGuiKey_RightCtrl},
    {.scancode = SDL_SCANCODE_RSHIFT, .key = ImGuiKey_RightShift},
    {.scancode = SDL_SCANCODE_RALT, .key = ImGuiKey_RightAlt},
}};

ImGuiKey keyOf(SDL_Scancode scancode) {
    const auto offset = [scancode](SDL_Scancode first) {
        return static_cast<int>(scancode) - static_cast<int>(first);
    };
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) {
        return static_cast<ImGuiKey>(ImGuiKey_A + offset(SDL_SCANCODE_A));
    }
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9) {
        return static_cast<ImGuiKey>(ImGuiKey_1 + offset(SDL_SCANCODE_1));
    }
    if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_9) {
        return static_cast<ImGuiKey>(ImGuiKey_Keypad1 + offset(SDL_SCANCODE_KP_1));
    }
    if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12) {
        return static_cast<ImGuiKey>(ImGuiKey_F1 + offset(SDL_SCANCODE_F1));
    }
    if (scancode == SDL_SCANCODE_0 || scancode == SDL_SCANCODE_KP_0) {
        return scancode == SDL_SCANCODE_0 ? ImGuiKey_0 : ImGuiKey_Keypad0;
    }
    for (const KeyPair &pair : kKeys) {
        if (pair.scancode == scancode) {
            return pair.key;
        }
    }
    return ImGuiKey_None;
}

// The mod's modifier bits of SDL's, either side.
std::uint8_t modifiersOf(SDL_Keymod held) {
    unsigned bits = 0U;
    bits |= (held & SDL_KMOD_CTRL) != 0 ? modifier::kCtrl : 0U;
    bits |= (held & SDL_KMOD_SHIFT) != 0 ? modifier::kShift : 0U;
    bits |= (held & SDL_KMOD_ALT) != 0 ? modifier::kAlt : 0U;
    return static_cast<std::uint8_t>(bits);
}

// SDL's left, middle and right buttons as Dear ImGui numbers them.
int buttonOf(Uint8 button) {
    switch (button) {
        case SDL_BUTTON_LEFT:
            return ImGuiMouseButton_Left;
        case SDL_BUTTON_RIGHT:
            return ImGuiMouseButton_Right;
        case SDL_BUTTON_MIDDLE:
            return ImGuiMouseButton_Middle;
        default:
            return -1;
    }
}

// Dear ImGui's key for a step of the keypad.
ImGuiKey keyOf(menu_input::Step step) {
    switch (step) {
        case menu_input::Step::up:
            return ImGuiKey_UpArrow;
        case menu_input::Step::down:
            return ImGuiKey_DownArrow;
        case menu_input::Step::left:
            return ImGuiKey_LeftArrow;
        case menu_input::Step::right:
            return ImGuiKey_RightArrow;
        case menu_input::Step::act:
            return ImGuiKey_Space;
        default:
            return ImGuiKey_None;
    }
}

}  // namespace

Input inputOf(const SDL_Event &event) {
    switch (static_cast<SDL_EventType>(event.type)) {
        case SDL_EVENT_KEY_DOWN:
            return Input::keyDown;
        case SDL_EVENT_KEY_UP:
            return Input::keyUp;
        case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_TEXT_EDITING:
        case SDL_EVENT_TEXT_EDITING_CANDIDATES:
            return Input::text;
        case SDL_EVENT_MOUSE_MOTION:
            return Input::mouseMotion;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return Input::mouseButtonDown;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return Input::mouseButtonUp;
        case SDL_EVENT_MOUSE_WHEEL:
            return Input::mouseWheel;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            return Input::padButtonDown;
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            return Input::padButtonUp;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            return Input::padAxis;
        case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
            return Input::joystickButtonDown;
        case SDL_EVENT_JOYSTICK_BUTTON_UP:
            return Input::joystickButtonUp;
        case SDL_EVENT_JOYSTICK_AXIS_MOTION:
        case SDL_EVENT_JOYSTICK_HAT_MOTION:
        case SDL_EVENT_JOYSTICK_BALL_MOTION:
            return Input::joystickMotion;
        default:
            return Input::other;
    }
}

// A key, by where it is: the keypad's 8, 2, 4, 6 and 5 as the arrows and Space, its 7 and 9 to the tabs before and
// after; a key pressed is also the one chosen for an action, when the player chooses one.
void MenuInput::feedKey(const SDL_KeyboardEvent &key, std::optional<KeyCombo> &keyPressed) {
    ImGuiIO &input = ImGui::GetIO();
    input.AddKeyEvent(ImGuiMod_Ctrl, (key.mod & SDL_KMOD_CTRL) != 0);
    input.AddKeyEvent(ImGuiMod_Shift, (key.mod & SDL_KMOD_SHIFT) != 0);
    input.AddKeyEvent(ImGuiMod_Alt, (key.mod & SDL_KMOD_ALT) != 0);
    const menu_input::Step step = menu_input::keypadStep(static_cast<int>(key.scancode));
    const ImGuiKey imguiKey = step != menu_input::Step::none ? keyOf(step) : keyOf(key.scancode);
    if (imguiKey != ImGuiKey_None) {
        input.AddKeyEvent(imguiKey, key.down);
    }
    if (key.down && !key.repeat) {
        tabSteps_ += step == menu_input::Step::previousTab ? -1 : (step == menu_input::Step::nextTab ? 1 : 0);
    }
    if (!key.repeat) {
        const std::optional<KeyCombo> combo = chooser_.stroke(
            {.key = static_cast<int>(key.scancode), .down = key.down, .modifiers = modifiersOf(key.mod)});
        keyPressed = combo ? combo : keyPressed;
    }
}

bool MenuInput::feedPad(std::uint32_t down) {
    const std::uint32_t changed = down ^ padDown_;
    const std::uint32_t pressed = down & ~padDown_;
    padDown_ = down;
    for (std::uint32_t left = changed; left != 0; left &= left - 1) {
        const int button = std::countr_zero(left);
        if (const ImGuiKey key = settings_ui::padKey(button); key != ImGuiKey_None) {
            ImGui::GetIO().AddKeyEvent(key, (down & (1U << static_cast<unsigned>(button))) != 0);
        }
    }
    const auto wasPressed = [pressed](int button) {
        return (pressed & (1U << static_cast<unsigned>(button))) != 0;
    };
    tabSteps_ += (wasPressed(pad::kRB) ? 1 : 0) - (wasPressed(pad::kLB) ? 1 : 0);
    back_ = back_ || wasPressed(pad::kButtonB);
    return changed != 0;
}

void MenuInput::feed(const SDL_Event &event, const PointerArea &area, std::optional<KeyCombo> &keyPressed) {
    ImGuiIO &input = ImGui::GetIO();
    switch (inputOf(event)) {
        case Input::keyDown:
        case Input::keyUp:
            feedKey(event.key, keyPressed);
            break;
        case Input::text:
            if (event.type == SDL_EVENT_TEXT_INPUT && event.text.text != nullptr) {
                input.AddInputCharactersUTF8(event.text.text);
            }
            break;
        case Input::mouseMotion:
            movePointer(event, area);
            break;
        case Input::mouseButtonDown:
        case Input::mouseButtonUp:
            if (const int button = buttonOf(event.button.button); button >= 0) {
                input.AddMouseButtonEvent(button, event.button.down);
            }
            break;
        case Input::mouseWheel: {
            const float flip = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
            input.AddMouseWheelEvent(-event.wheel.x * flip, event.wheel.y * flip);
            break;
        }
        default:
            break;  // the gamepad is read each frame instead (Menu::frame)
    }
}

// Windows' cursor over the menu's place, or the menu's own pointer moved by the mouse's motion, at the speed of the
// cursor on the window.
void MenuInput::movePointer(const SDL_Event &event, const PointerArea &area) {
    pointer_ = area.cursorShown ? menu_input::under(event.motion.x, event.motion.y, area.density, area.left, area.top)
                                : menu_input::moved(pointer_, event.motion.xrel * area.density,
                                                    event.motion.yrel * area.density, area.width, area.height);
    ImGui::GetIO().AddMousePosEvent(static_cast<float>(pointer_.x), static_cast<float>(pointer_.y));
}

}  // namespace dtvr::menu
