// advanced_settings.h - the settings of the Camera tab, and those of the Graphics tab under Advanced, closed at first:
// how many of them are not at their defaults, which its heading says, so that a player, or someone who helps them, sees
// that something hidden matters; and all of them put back. And the one Outline Width in sight, for three types of
// outline at once. Pure code, for the settings' tabs and the tests.
#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include "common/play_mode.h"
#include "common/settings.h"

namespace dtvr {

// Whose settings: the tab's.
enum class AdvancedGroup : std::uint8_t {
    camera,
    graphics,
};

// The width that vehicles, terrain and foliage, and everything else have in common, percent; none when they differ,
// which only their own sliders under Advanced can do.
constexpr std::optional<int> sharedOutline(const ModeSettings &mode) {
    const bool same = mode.outlineMachines == mode.outlineInk && mode.outlineNature == mode.outlineInk;
    return same ? std::optional(mode.outlineInk) : std::nullopt;
}

// Gives the three this width. Not the rings around grade sticks, which are clearest left out in the headset, nor the
// highlights, which tell the player something.
constexpr void shareOutline(ModeSettings &mode, int width) {
    mode.outlineInk = width;
    mode.outlineMachines = width;
    mode.outlineNature = width;
}

namespace advanced_settings {

// The defaults of each mode's column (src/common/settings.h).
inline constexpr ModeSettings kVrDefaults{};

constexpr const ModeSettings &defaultsOf(PlayMode mode) {
    return mode == PlayMode::vr ? kVrDefaults : kDesktopDefaults;
}

// Puts a value back to its default: 1 if it was another, else 0.
template <class Value>
int putBack(Value &value, const Value &byDefault) {
    return std::exchange(value, byDefault) != byDefault ? 1 : 0;
}

// The same for a setting kept for each mode, one row in the tab: 1 if either mode's was another.
template <class Value>
int putBackModes(Settings &settings, Value ModeSettings::*field) {
    int changed = 0;
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        changed = std::max(changed, putBack(settings.modes[mode].*field, defaultsOf(mode).*field));
    }
    return changed;
}

// The three types of outline the Outline Width in sight sets: Advanced's only in a mode where they differ. Where they
// are alike, their width is the one the player sees and chose, whatever the default.
inline int putBackMixedOutlines(Settings &settings) {
    int machines = 0;
    int nature = 0;
    int other = 0;
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        ModeSettings &now = settings.modes[mode];
        if (!sharedOutline(now)) {
            const ModeSettings &byDefault = defaultsOf(mode);
            machines = std::max(machines, putBack(now.outlineMachines, byDefault.outlineMachines));
            nature = std::max(nature, putBack(now.outlineNature, byDefault.outlineNature));
            other = std::max(other, putBack(now.outlineInk, byDefault.outlineInk));
        }
    }
    return machines + nature + other;
}

}  // namespace advanced_settings

// Puts the tab's advanced settings back to their defaults, each mode's own, and nothing else. How many were not at
// theirs, a setting with a column for each mode counted once, as it is one row to look for.
inline int resetAdvanced(Settings &settings, AdvancedGroup group) {
    using advanced_settings::putBack;
    using advanced_settings::putBackModes;
    const Settings defaults;
    if (group == AdvancedGroup::camera) {
        int changed = putBack(settings.lookUpOnFoot, defaults.lookUpOnFoot) +
                      putBack(settings.soundFollowsHead, defaults.soundFollowsHead) +
                      putBack(settings.noGettingInWithChain, defaults.noGettingInWithChain) +
                      putBackModes(settings, &ModeSettings::mouseLook) +
                      putBackModes(settings, &ModeSettings::hideDriver);
        for (const DampingSetting &damping : kDampings) {
            changed += putBackModes(settings, damping.field);
        }
        return changed;
    }
    return putBackModes(settings, &ModeSettings::mirrorView) + putBack(settings.lensMask, defaults.lensMask) +
           putBack(settings.anisotropic, defaults.anisotropic) + putBack(settings.steadyClock, defaults.steadyClock) +
           putBack(settings.waitAtFrameEnd, defaults.waitAtFrameEnd) +
           putBack(settings.ownHeadsetQueue, defaults.ownHeadsetQueue) +
           putBack(settings.eyeDrawing, defaults.eyeDrawing) + advanced_settings::putBackMixedOutlines(settings) +
           putBackModes(settings, &ModeSettings::outlineSticks) + putBackModes(settings, &ModeSettings::outlineWhite) +
           putBackModes(settings, &ModeSettings::outlineColour);
}

// How many of the tab's advanced settings are not at their defaults. Copies the settings, so that one list says which
// they are: for a frame of the launcher or of the open menu, not of the game.
inline int advancedChanges(const Settings &settings, AdvancedGroup group) {
    Settings copy = settings;
    return resetAdvanced(copy, group);
}

}  // namespace dtvr
