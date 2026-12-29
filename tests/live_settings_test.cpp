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
    constexpr int kFrameRateLimit = 90;              // frames a second
    constexpr dtvr::Vector3 kEyes{0.1, 0.2, 0.3};    // metres
    constexpr dtvr::Vector3 kMirror{5.0, 1.0, 0.0};  // degrees
    dtvr::Settings other{.resolution = kResolution,
                         .debug = !dtvr::kDebugBuild,
                         .lookUpOnFoot = true,
                         .recenterHeadsetWithGame = false,
                         .noGettingInWithChain = true,
                         .launcherStaysOpen = false,
                         .showAdvanced = true,
                         .rightEyeDominant = false,
                         .lensMask = false,
                         .monitorView = dtvr::MonitorView::both,
                         .streamerSmoothing = dtvr::Smoothing::smaa,
                         .anisotropic = false,
                         .improvedMirrors = true,
                         .steadyClock = false,
                         .waitAtFrameEnd = false,
                         .ownHeadsetQueue = false,
                         .eyeDrawing = dtvr::EyeDrawing::sameCamera,
                         .frameRateLimit = kFrameRateLimit,
                         .language = "fr",
                         .vrSoftware = "C:/other.json"};
    // Each mode's settings other than the defaults, and other than the other mode's.
    for (const dtvr::PlayMode mode : {dtvr::PlayMode::vr, dtvr::PlayMode::desktop}) {
        constexpr int kMovement = 900;                         // milliseconds
        constexpr int kTurning = 70;                           // milliseconds
        const int apart = mode == dtvr::PlayMode::vr ? 0 : 1;  // percent
        other.modes[mode] = {.firstPerson = false,
                             .levelHorizon = false,
                             .mouseLook = mode == dtvr::PlayMode::vr,
                             .hideDriver = false,
                             .seatCamera = mode == dtvr::PlayMode::desktop,
                             .seatTravel = mode == dtvr::PlayMode::vr,
                             .footTurn = kTurning + apart,
                             .footBump = kMovement + apart,
                             .driveTurn = kTurning + apart,
                             .driveBump = kMovement + apart,
                             .footTurnBehind = kTurning + apart,
                             .footBumpBehind = kMovement + apart,
                             .driveTurnBehind = kTurning + apart,
                             .driveBumpBehind = kMovement + apart,
                             .smoothing = mode == dtvr::PlayMode::vr ? dtvr::Smoothing::taa : dtvr::Smoothing::smaa,
                             .mirrorView = kMirrorView + apart,
                             .outlineInk = kWidths[0] + apart,
                             .outlineSticks = kWidths[1] + apart,
                             .outlineMachines = kWidths[2] + apart,
                             .outlineNature = kWidths[3] + apart,
                             .outlineWhite = kWidths[4] + apart,
                             .outlineColour = kWidths.back() + apart};
    }
    other.keys.set(dtvr::KeyAction::recenter, dtvr::KeyCombo{.key = dtvr::key::kLetterA, .modifiers = 0});
    other.keys.set(dtvr::KeyAction::recenter,
                   dtvr::PadCombo{.held = {dtvr::pad::kNone}, .button = {dtvr::pad::kButtonY}});
    other.eyes[dtvr::PlayMode::vr].set("truck", kEyes);
    other.eyes[dtvr::PlayMode::desktop].set("walker", kEyes);
    other.mirrors[dtvr::PlayMode::vr].set("truck_left", kMirror);
    other.mirrors[dtvr::PlayMode::desktop].set("truck_right", kMirror);
    return other;
}

}  // namespace

TEST(live_settings_take_every_line_but_the_start_ones) {
    // What a running game cannot take, by its name in the file; every other line is taken at once.
    constexpr std::array<std::string_view, 9> kAtStart{"seat_travel_vr",   "seat_travel_desktop", "anisotropic",
                                                       "improved_mirrors", "own_headset_queue",   "debug",
                                                       "language",         "launcher_stays_open", "vr_software"};
    const dtvr::Settings started;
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

TEST(live_settings_take_each_outline_type_alone) {
    // Each slider moves its own type of outline, whatever the widths the game started with: the pipelines of
    // machines and of the ground and nature are always tagged (product owner, 2026-12-23).
    const dtvr::Settings started;  // the ink as wide on everything
    const dtvr::Settings wanted = everyOther();
    const dtvr::Settings running = dtvr::runningSettings(started, wanted);
    for (const dtvr::PlayMode mode : {dtvr::PlayMode::vr, dtvr::PlayMode::desktop}) {
        const dtvr::ModeSettings &now = running.modes[mode];
        const dtvr::ModeSettings &chosen = wanted.modes[mode];
        CHECK(now.outlineMachines == chosen.outlineMachines && now.outlineNature == chosen.outlineNature);
        CHECK(now.outlineSticks == chosen.outlineSticks && now.outlineInk == chosen.outlineInk);
    }
}

TEST(the_running_mod_keeps_the_launchers_own_options_from_the_file) {
    // The launcher changed its own options while the game ran; the game's menu then saves the rest.
    const dtvr::Settings wanted = everyOther();
    dtvr::Settings inFile;
    inFile.language = "de";
    inFile.launcherStaysOpen = !wanted.launcherStaysOpen;
    inFile.debug = !wanted.debug;
    inFile.vrSoftware = "C:/chosen.json";
    inFile.improvedMirrors = !wanted.improvedMirrors;  // the mod's own: the player's wish wins
    const dtvr::Settings saved = dtvr::settingsToSave(wanted, inFile);
    CHECK(saved.language == "de" && saved.launcherStaysOpen == inFile.launcherStaysOpen && saved.debug == inFile.debug);
    CHECK(saved.vrSoftware == inFile.vrSoftware);
    CHECK(saved.improvedMirrors == wanted.improvedMirrors);
    CHECK(saved.modes[dtvr::PlayMode::desktop].mirrorView == wanted.modes[dtvr::PlayMode::desktop].mirrorView);
}

TEST(advanced_stays_open_or_closed_across_the_launcher_and_the_game) {
    // Opened in the game's menu: in the file, and kept there by a launcher that read the file before and changes
    // something else.
    dtvr::Settings inGame;
    inGame.showAdvanced = true;
    const dtvr::Settings inFile =
        dtvr::parseSettings(dtvr::formatSettings(dtvr::settingsToSave(inGame, dtvr::Settings{})));
    CHECK(inFile.showAdvanced);
    const dtvr::Settings before;
    dtvr::Settings after = before;
    after.launcherStaysOpen = false;
    CHECK(dtvr::launcherChanges(before, after, inFile).showAdvanced);
    // Closed in the launcher, it is closed.
    CHECK(!dtvr::launcherChanges(inFile, before, inFile).showAdvanced);
}

TEST(the_launcher_writes_only_what_the_player_changed_in_it) {
    // The launcher read the file; then the game's menu turned Enhanced Mirrors off and a mirror was turned, in a game
    // the launcher may not know of; then the player changed the language and the resolution in the launcher.
    constexpr int kResolution = 80;
    constexpr dtvr::Vector3 kTurned{4.0, -1.0, 0.0};
    const dtvr::Settings before;
    dtvr::Settings inFile = before;
    inFile.improvedMirrors = false;
    inFile.mirrors[dtvr::PlayMode::vr].set("truck_left", kTurned);
    dtvr::Settings after = before;
    after.language = "fr";
    after.resolution = kResolution;
    const dtvr::Settings saved = dtvr::launcherChanges(before, after, inFile);
    CHECK(!saved.improvedMirrors);  // the game's change stays
    CHECK(saved.mirrors[dtvr::PlayMode::vr].at("truck_left").x == kTurned.x);
    CHECK(saved.language == "fr" && saved.resolution == kResolution);  // and the launcher's are in
    CHECK(linesOf(saved) == linesOf([&] {
              dtvr::Settings all = inFile;
              all.language = "fr";
              all.resolution = kResolution;
              return all;
          }()));
    // A line the launcher took away goes; nothing changed there, the file stays as it is.
    dtvr::Settings offset = before;
    offset.eyes[dtvr::PlayMode::vr].set("truck", kTurned);
    CHECK(!dtvr::launcherChanges(offset, before, offset).eyes[dtvr::PlayMode::vr].has("truck"));
    CHECK(linesOf(dtvr::launcherChanges(before, before, inFile)) == linesOf(inFile));
}

// Settings of a few development builds of 2026-12-24, and 1.0.0's V-Sync, all gone: their lines are passed over, what
// is beside them is read, and the next save leaves them out.
TEST(an_older_files_removed_settings_are_passed_over) {
    const dtvr::Settings read =
        dtvr::parseSettings("steady_frame_rate = on\nheadset_refresh_rate = 90\nsmooth_turning = off\nvsync = on\n"
                            "frame_rate_limit = 90\nvsync = game\n");
    constexpr int kLimit = 90;
    CHECK(read.frameRateLimit == kLimit);
    const std::string written = dtvr::formatSettings(read);
    CHECK(written.find("steady_frame_rate") == std::string::npos);
    CHECK(written.find("headset_refresh_rate") == std::string::npos);
    CHECK(written.find("smooth_turning") == std::string::npos);
    CHECK(written.find("vsync") == std::string::npos);
}

TEST(the_wait_at_frame_end_is_on_by_default_saved_and_taken_in_play) {
    CHECK(dtvr::Settings{}.waitAtFrameEnd);
    dtvr::Settings later;
    later.waitAtFrameEnd = false;
    CHECK(!dtvr::parseSettings(dtvr::formatSettings(later)).waitAtFrameEnd);
    CHECK(!dtvr::parseSettings("wait_at_frame_end = off\n").waitAtFrameEnd);
    CHECK(!dtvr::runningSettings(dtvr::Settings{}, later).waitAtFrameEnd);
}

TEST(the_headset_has_a_queue_of_its_own_by_default_and_the_choice_is_saved_for_the_next_start) {
    CHECK(dtvr::Settings{}.ownHeadsetQueue);
    CHECK(dtvr::formatSettings({}).find("own_headset_queue = on\n") != std::string::npos);
    CHECK(!dtvr::parseSettings("own_headset_queue = off\n").ownHeadsetQueue);
    dtvr::Settings chosen;
    chosen.ownHeadsetQueue = false;
    CHECK(!dtvr::parseSettings(dtvr::formatSettings(chosen)).ownHeadsetQueue);
    CHECK(dtvr::runningSettings(dtvr::Settings{}, chosen).ownHeadsetQueue);
}

TEST(the_eyes_are_drawn_in_one_run_by_default_and_the_choice_is_saved_and_taken_in_play) {
    CHECK(dtvr::Settings{}.eyeDrawing == dtvr::EyeDrawing::oneRun);
    for (const dtvr::EyeDrawing drawing : {dtvr::EyeDrawing::twoRuns, dtvr::EyeDrawing::sameCamera}) {
        dtvr::Settings chosen;
        chosen.eyeDrawing = drawing;
        CHECK(dtvr::parseSettings(dtvr::formatSettings(chosen)).eyeDrawing == drawing);
        CHECK(dtvr::runningSettings(dtvr::Settings{}, chosen).eyeDrawing == drawing);
    }
    CHECK(dtvr::parseSettings("eye_drawing = two_runs\n").eyeDrawing == dtvr::EyeDrawing::twoRuns);
    CHECK(dtvr::parseSettings("eye_drawing = sideways\n").eyeDrawing == dtvr::EyeDrawing::oneRun);
}

// The product owner's own settings are everyone's defaults (2026-12-24): nothing heavy is on from the start, and a
// file without a line takes them. The debug log and the language are not his.
TEST(the_defaults_are_the_product_owners_settings) {
    constexpr int kInHeadset = 80;  // percent
    constexpr int kOnMonitor = 100;
    constexpr int kMirrors = 250;
    for (const dtvr::Settings &read : {dtvr::Settings{}, dtvr::parseSettings("")}) {
        const dtvr::ModeSettings &headset = read.modes[dtvr::PlayMode::vr];
        const dtvr::ModeSettings &desktop = read.modes[dtvr::PlayMode::desktop];
        for (const dtvr::ModeSettings &both : {headset, desktop}) {
            CHECK(both.firstPerson && both.levelHorizon && both.hideDriver);
            CHECK(both.smoothing == dtvr::Smoothing::off);
            CHECK(both.mirrorView == kMirrors);
        }
        CHECK(!headset.mouseLook && desktop.mouseLook);
        CHECK(headset.seatCamera && !desktop.seatCamera);
        CHECK(!headset.seatTravel && desktop.seatTravel);
        CHECK(headset.outlineSticks == 0 && desktop.outlineSticks == kOnMonitor);
        for (const int inHeadset : {headset.outlineInk, headset.outlineMachines, headset.outlineNature,
                                    headset.outlineWhite, headset.outlineColour}) {
            CHECK(inHeadset == kInHeadset);
        }
        for (const int onMonitor : {desktop.outlineInk, desktop.outlineMachines, desktop.outlineNature,
                                    desktop.outlineWhite, desktop.outlineColour}) {
            CHECK(onMonitor == kOnMonitor);
        }
        CHECK(!read.improvedMirrors && read.launcherStaysOpen && read.steadyClock && read.waitAtFrameEnd &&
              read.ownHeadsetQueue);
        CHECK(read.eyeDrawing == dtvr::EyeDrawing::oneRun);
        CHECK(read.frameRateLimit == dtvr::kMonitorFrameRate && !read.showAdvanced);
        CHECK(read.debug == dtvr::kDebugBuild && read.language.empty());
    }
}
