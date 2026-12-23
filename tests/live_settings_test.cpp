// live_settings_test.cpp - which settings the running mod takes at once from its in-game menu
// (src/common/live_settings.h): every line of the settings file is one or the other.
#include "test.h"
#include <algorithm>
#include <array>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include "common/live_settings.h"

namespace {

// The settings file's lines, by name.
std::map<std::string, std::string> linesOf(const dtvr::Settings &settings) {
    std::map<std::string, std::string> lines;
    std::istringstream text(dtvr::formatSettings(settings));
    for (std::string line; std::getline(text, line);) {
        const std::size_t equals = line.find(" = ");
        if (equals != std::string::npos) {
            lines.emplace(line.substr(0, equals), line.substr(equals + 3));
        }
    }
    return lines;
}

// Every setting other than the defaults, and the black ink on machines and on nature with widths of their own.
dtvr::Settings everyOther() {
    constexpr int kResolution = 70;  // percent, as each of the widths
    constexpr std::array<int, 6> kWidths{10, 20, 30, 40, 50, 60};
    constexpr int kMirrorView = 300;
    constexpr dtvr::Vector3 kEyes{0.1, 0.2, 0.3};    // metres
    constexpr dtvr::Vector3 kMirror{5.0, 1.0, 0.0};  // degrees
    dtvr::Settings other{.levelHorizon = true,
                         .seatTravel = true,
                         .mouseLook = false,
                         .hideDriver = false,
                         .firstPerson = false,
                         .viewKey = 'V',
                         .resolution = kResolution,
                         .debug = !dtvr::kDebugBuild,
                         .lookUpOnFoot = true,
                         .launcherStaysOpen = true,
                         .rightEyeDominant = false,
                         .aimFromEye = false,
                         .walkWhereYouLook = false,
                         .lensMask = false,
                         .smoothing = dtvr::Smoothing::taa,
                         .monitorView = dtvr::MonitorView::both,
                         .outlineInk = kWidths[0],
                         .outlineSticks = kWidths[1],
                         .outlineMachines = kWidths[2],
                         .outlineNature = kWidths[3],
                         .outlineWhite = kWidths[4],
                         .outlineColour = kWidths.back(),
                         .anisotropic = false,
                         .improvedMirrors = false,
                         .mirrorView = kMirrorView,
                         .language = "fr"};
    other.keys.set(dtvr::KeyAction::recenter, dtvr::KeyCombo{.key = dtvr::key::kF7, .modifiers = 0});
    other.keys.set(dtvr::KeyAction::recenter, dtvr::PadCombo{.held = dtvr::pad::kNone, .button = dtvr::pad::kButtonY});
    other.eyes.set("truck", kEyes);
    other.mirrors.set("truck_left", kMirror);
    return other;
}

}  // namespace

TEST(live_settings_take_every_line_but_the_start_ones) {
    // What a running game cannot take, by its name in the file; every other line is taken at once.
    constexpr std::array<std::string_view, 7> kAtStart{
        "seat_travel", "anisotropic", "improved_mirrors", "mirror_view", "debug", "language", "launcher_stays_open"};
    dtvr::Settings started;
    started.outlineMachines = 1;  // a width of its own on machines and on nature: changes to them are live
    started.outlineNature = 2;
    const dtvr::Settings wanted = everyOther();
    const auto startLines = linesOf(started);
    const auto wantedLines = linesOf(wanted);
    const auto runningLines = linesOf(dtvr::runningSettings(started, wanted));
    CHECK(runningLines.size() == wantedLines.size());
    for (const auto &[name, value] : wantedLines) {
        const bool atStart = std::ranges::find(kAtStart, name) != kAtStart.end();
        const auto running = runningLines.find(name);
        CHECK(running != runningLines.end());
        if (running == runningLines.end()) {
            continue;
        }
        CHECK(running->second == (atStart ? startLines.at(name) : value));
        CHECK(!atStart || value != startLines.at(name));  // the test changes every line it calls a start one
    }
}

TEST(live_settings_draw_untagged_ink_as_the_ink) {
    const dtvr::Settings started;  // the ink as wide on everything: nothing tagged as the game loads
    const dtvr::Settings wanted = everyOther();
    const dtvr::Settings running = dtvr::runningSettings(started, wanted);
    CHECK(running.outlineMachines == wanted.outlineInk && running.outlineNature == wanted.outlineInk);
    CHECK(running.outlineSticks == wanted.outlineSticks && running.outlineInk == wanted.outlineInk);
    CHECK(dtvr::waitsForRestart(dtvr::StartSetting::machineInk, started));
    CHECK(dtvr::waitsForRestart(dtvr::StartSetting::natureInk, started));
    CHECK(!dtvr::waitsForRestart(dtvr::StartSetting::machineInk, wanted));
    CHECK(!dtvr::waitsForRestart(dtvr::StartSetting::natureInk, wanted));
    CHECK(dtvr::waitsForRestart(dtvr::StartSetting::seatTravel, wanted));
    CHECK(dtvr::waitsForRestart(dtvr::StartSetting::mirrorView, started));
}
