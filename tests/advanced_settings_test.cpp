// advanced_settings_test.cpp - what the tabs keep under Advanced (src/common/advanced_settings.h): how many settings
// are not at their mode's defaults, all of them put back and nothing else, and the one Outline Width for three types.
#include "test.h"
#include "common/advanced_settings.h"
#include "common/settings.h"

namespace {

using dtvr::advancedChanges;
using dtvr::AdvancedGroup;
using dtvr::PlayMode;

}  // namespace

TEST(nothing_advanced_is_changed_from_the_start) {
    const dtvr::Settings defaults;
    CHECK(!defaults.showAdvanced);
    CHECK(advancedChanges(defaults, AdvancedGroup::camera) == 0);
    CHECK(advancedChanges(defaults, AdvancedGroup::graphics) == 0);
}

TEST(each_mode_is_compared_with_the_defaults_of_its_own_column) {
    // The desktop's default is Free Look in Cab on, VR's off: each the other way counts, both as one row.
    dtvr::Settings settings;
    settings.modes[PlayMode::vr].mouseLook = true;
    CHECK(advancedChanges(settings, AdvancedGroup::camera) == 1);
    settings.modes[PlayMode::desktop].mouseLook = false;
    CHECK(advancedChanges(settings, AdvancedGroup::camera) == 1);
    settings.lookUpOnFoot = true;
    settings.modes[PlayMode::desktop].hideDriver = false;
    CHECK(advancedChanges(settings, AdvancedGroup::camera) == 3);
    settings.modes[PlayMode::vr].footBump = dtvr::kNoDamping;
    settings.modes[PlayMode::vr].driveTurnBehind = dtvr::kNoDamping;
    CHECK(advancedChanges(settings, AdvancedGroup::camera) == 5);
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 0);  // the other tab's own
}

TEST(every_advanced_setting_of_the_graphics_tab_counts_and_the_ones_in_sight_do_not) {
    constexpr int kOther = 40;  // percent, of any width
    dtvr::Settings settings;
    settings.improvedMirrors = true;
    settings.performanceView = true;
    settings.frameRateLimit = 0;
    settings.resolution = kOther;
    settings.monitorView = dtvr::MonitorView::none;
    settings.modes[PlayMode::vr].smoothing = dtvr::Smoothing::taa;
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 0);
    settings.lensMask = false;
    settings.anisotropic = false;
    settings.steadyClock = false;
    settings.waitAtFrameEnd = false;
    settings.ownHeadsetQueue = false;
    settings.eyeDrawing = dtvr::EyeDrawing::twoRuns;
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 6);
    dtvr::ModeSettings &headset = settings.modes[PlayMode::vr];
    headset.mirrorView = kOther;
    headset.outlineSticks = kOther;
    headset.outlineWhite = kOther;
    headset.outlineColour = kOther;
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 10);
}

TEST(the_outline_width_in_sight_sets_three_types_and_is_none_when_they_differ) {
    constexpr int kWidth = 30;  // percent
    dtvr::Settings settings;
    dtvr::ModeSettings &headset = settings.modes[PlayMode::vr];
    CHECK(dtvr::sharedOutline(headset) == dtvr::kDefaultOutline);
    CHECK(dtvr::sharedOutline(settings.modes[PlayMode::desktop]) == dtvr::kMostOutline);
    headset.outlineNature = kWidth;
    CHECK(!dtvr::sharedOutline(headset));
    // One of its own: that is Advanced's, and only that one is not at its default.
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 1);
    dtvr::shareOutline(headset, kWidth);
    CHECK(headset.outlineMachines == kWidth && headset.outlineNature == kWidth && headset.outlineInk == kWidth);
    CHECK(headset.outlineSticks == dtvr::kLeastOutline && headset.outlineWhite == dtvr::kDefaultOutline &&
          headset.outlineColour == dtvr::kDefaultOutline);
    // Alike, their width is the one in sight: nothing hidden matters.
    CHECK(dtvr::sharedOutline(headset) == kWidth);
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 0);
}

TEST(advanced_settings_are_put_back_and_nothing_else) {
    constexpr int kWidth = 30;  // percent
    dtvr::Settings settings;
    settings.showAdvanced = true;
    settings.improvedMirrors = true;
    settings.lookUpOnFoot = true;
    settings.soundFollowsHead = false;
    settings.noGettingInWithChain = true;
    settings.lensMask = false;
    settings.modes[PlayMode::vr].outlineNature = kWidth;            // apart from the others: Advanced's
    dtvr::shareOutline(settings.modes[PlayMode::desktop], kWidth);  // the player's own, in sight
    settings.modes[PlayMode::desktop].outlineSticks = kWidth;
    CHECK(dtvr::resetAdvanced(settings, AdvancedGroup::graphics) == 3);
    CHECK(advancedChanges(settings, AdvancedGroup::graphics) == 0);
    CHECK(settings.lensMask);
    CHECK(dtvr::sharedOutline(settings.modes[PlayMode::vr]) == dtvr::kDefaultOutline);
    CHECK(dtvr::sharedOutline(settings.modes[PlayMode::desktop]) == kWidth);
    CHECK(settings.modes[PlayMode::desktop].outlineSticks == dtvr::kMostOutline);
    CHECK(settings.showAdvanced && settings.improvedMirrors && settings.lookUpOnFoot);  // not that tab's advanced
    CHECK(dtvr::resetAdvanced(settings, AdvancedGroup::camera) == 3 && !settings.lookUpOnFoot);
    CHECK(settings.soundFollowsHead && !settings.noGettingInWithChain);
}
