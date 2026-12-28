// menu.h - the mod's settings menu in the running game: the launcher's own tabs (src/settings_ui), drawn by the mod
// with a Dear ImGui context of its own, a copy apart from the game's. Its key opens and closes it; while it is open it
// has the player's input, and what it changes the mod takes at once (StereoView::applySettings). Flat it is drawn over
// the game's window; in the headset into a picture of its own, on a panel. Closed it costs one atomic load in each of
// the game's input hooks, and nothing is made before it first opens. Everything runs on the game's render thread but
// isOpen().
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include <imgui.h>
#include "common/performance_advice.h"
#include "common/settings.h"
#include "common/texts.h"
#include "common/upscalers.h"
#include "joysticks/joystick_reader.h"
#include "menu/menu_drawing.h"
#include "menu/menu_input.h"
#include "mod/sdl_table.h"
#include "settings_ui/settings_tabs.h"

namespace dtvr::menu {

class Menu {
  public:
    // With SDL's own functions, without any hooks. Nothing is made.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // Whether it is open. From any thread: the input hooks ask it first.
    bool isOpen() const {
        return open_.load(std::memory_order_relaxed);
    }

    // Whether the player is choosing an action's key or buttons: the menu's key is one to choose then.
    bool choosing() const {
        return view_.choosingKey.has_value();
    }

    // What it needs of the joysticks in this frame.
    JoystickUse joystickUse() const {
        if (!isOpen()) {
            return JoystickUse::play;
        }
        return view_.choosingButtons() ? JoystickUse::choosing : JoystickUse::shown;
    }

    // Opens it on the settings the player wants, in a game started with those, in the player's language. The first
    // time it makes its context and reads Windows' font: some tens of milliseconds, once. Whether it opened.
    bool open(const Settings &wanted, const Settings &started, const Texts &texts);
    void close();

    // The settings as the mod took them, which the menu shows from now on: a smoothing that cannot run is the one
    // before it.
    void show(const Settings &taken);

    // Where the player is now, which the Comfort tab shows: nothing outside play.
    void showPlace(const std::optional<settings_ui::CurrentPlace> &place);

    // The joysticks connected, whose names the Controls tab shows.
    void showJoysticks(const std::vector<JoystickName> &names);

    // The recommendations, worked out now and then while it is open: compared, and drawn again when they changed.
    void showAdvice(const Advice &advice);

    // Which of NVIDIA's and AMD's smoothing cannot run here, as far as the mod knows.
    UpscalerSupport upscalers() const {
        return view_.upscalers.value_or(UpscalerSupport{});
    }

    // What the player asked to put back in this frame, at the place shown: the camera offset, the mirrors' turns.
    struct Resets {
        bool offset = false;
        bool mirrors = false;
    };

    Resets takeResets();

    // A smoothing that did not start here: greyed from now on, with why.
    void cannotRun(Smoothing smoothing);

    // An event of the game, while it is open: given to the menu. Whether the game must not see it.
    bool takes(const SDL_Event &event);

    // The game got the image of its window, to be drawn by these commands; image nullptr: none.
    void windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image, Uint32 width,
                        Uint32 height);

    // This frame's menu, while it is open, between the game's frames. now: seconds.
    struct Frame {
        bool changed = false;  // the player changed a setting: settings() has it
        bool closing = false;  // Escape: the player closes it
    };

    // inHeadset: the headset is worn, and the menu is drawn into its own picture for a panel; else on the window.
    // down: the buttons of the game's gamepad that are down now, and the joysticks' while the player chooses one.
    Frame frame(double now, bool inHeadset, const ControllersDown &down);

    // What the player wants now.
    const Settings &settings() const {
        return view_.settings;
    }

    // Over everything the game drew into its window this frame, in the commands that draw it: flat, the menu itself;
    // in the headset, after drawPicture, the same picture scaled to the window's place for it, for the monitor.
    void drawOnWindow(SDL_GPUCommandBuffer *commands);

    // In the headset: into its own picture, in these commands, which the game submits before the frame goes to the
    // headset. The picture is made the first time.
    void drawPicture(SDL_GPUCommandBuffer *commands);

    // The picture for the headset's panel, as drawn in this frame, of premultiplied colours; nullptr when it is not
    // drawn there.
    SDL_GPUTexture *picture() const {
        return pictureDrawn_ ? picture_ : nullptr;
    }

    // Whether that picture is the one the headset was shown last: nothing new was drawn.
    bool unchanged() const {
        return !fresh_;
    }

    // Its width over its height.
    static constexpr double kAspect = static_cast<double>(settings_ui::kMenuWidth) / settings_ui::kMenuHeight;

  private:
    struct ContextEnd {
        void operator()(ImGuiContext *context) const;
    };

    bool makeContext();
    PointerArea pointerArea() const;
    void fitTo(double width, double height);
    void navigate(const ControllersDown &down);

    // Something new for the menu to show: its frames are made again until it settles.
    void wake() {
        idleFrames_ = 0;
    }

    void noteHint();

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    std::atomic<bool> open_ = false;
    bool failed_ = false;  // logged; the menu does not open
    std::unique_ptr<ImGuiContext, ContextEnd> context_;
    settings_ui::SettingsView view_;
    std::string hint_;  // under the tabs, with the menu's key in it
    MenuDrawing drawing_;
    MenuInput input_;
    double lastFrame_ = 0.0;  // seconds
    float scale_ = 0.0f;      // of the layout, as last set
    double width_ = 0.0;      // of the menu, pixels
    double height_ = 0.0;
    bool inHeadset_ = false;     // this frame's menu is for the headset
    bool popupWasOpen_ = false;  // a list was open at the end of the last frame: Escape or B closes it, not the menu
    SDL_GPUTexture *picture_ = nullptr;  // the headset's, made the first time it is drawn there
    bool pictureDrawn_ = false;          // in this frame
    int idleFrames_ = 0;  // made since the player last did something: a few, and then none until the next thing
    bool fresh_ = false;  // this frame's draw data is new

    // This frame's window.
    SDL_GPUCommandBuffer *windowCommands_ = nullptr;
    SDL_Window *window_ = nullptr;
    SDL_GPUTexture *windowImage_ = nullptr;
    Uint32 windowWidth_ = 0;
    Uint32 windowHeight_ = 0;
};

}  // namespace dtvr::menu
