// texts.h - every text the player reads, by name, and the language files that give them their words (lang/en.txt).
// Pure code, for the launcher and the tests.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace dtvr {

// Each text, in the order of kTextNames.
enum class Text : std::uint8_t {
    languageName,  // the language's own name for itself, in the launcher's list of languages
    version,
    updateAvailable,
    updateNotes,  // the panel of a newer version: over its notes, then what Update does, or why it is not offered
    updateHow,
    updateUnzipped,
    updateByHand,
    updateGameRunning,
    updateDownloading,
    updateInstall,  // its buttons
    updatePage,
    updateLater,
    updateCancel,
    updateCancelled,  // how a download ended
    updateNoDownload,
    updateNotSaved,
    updateWrongFile,
    updateNotStarted,
    readyToPlay,
    readyVrMissing,
    gameInstalled,
    gameMissing,
    steamRunning,
    steamNotRunning,
    modReady,
    modFilesMissing,
    vrSoftware,  // the list of what can show the game in the headset, beside the tabs' names
    vrSoftwareTip,
    vrSoftwareDefault,
    vrSoftwareNone,
    tabComfort,
    firstPersonView,
    lookUpOnFoot,
    horizonLock,
    mouseLook,
    hideDriver,
    cabCamera,  // the mod's fixed seat or the game's own, for each mode
    cabCameraTip,
    cabCameraSeat,
    cabCameraGame,
    gameCameraTip,  // why a feature of the mod's cab camera is greyed in a mode with the game's
    seatBounces,
    seatBouncesTip,
    tabGraphics,
    resolution,
    dominantEye,
    leftEye,
    rightEye,
    headingAdvice,  // the recommendations, under the Comfort tab's settings
    advicePlay,
    adviceMeasuring,
    adviceChanged,
    adviceRunsWell,
    adviceRunsHalf,
    adviceCanRun,
    adviceTooHigh,
    adviceTooHeavy,
    adviceOnTime,
    adviceSteady,
    adviceBottleneckGpu,
    adviceBottleneckCpu,
    adviceBottleneckBoth,
    adviceTry,
    adviceSet,
    adviceOrSet,
    adviceRateNear,
    adviceInSteamVr,
    adviceInApp,
    adviceSteamVrScale,
    adviceLower,
    adviceChoose,
    adviceTurnOn,
    adviceTurnOff,
    lensMask,
    lensMaskTip,  // what it does, in a tooltip over it
    monitorView,
    monitorEye,
    monitorBoth,
    monitorNone,
    frameRateLimit,  // while the headset does not pace the game: the most frames a second
    frameRateLimitTip,
    frameRateOff,
    vsync,  // and whether the window waits for the monitor
    vsyncTip,
    vsyncGame,
    vsyncOn,
    vsyncOff,
    headingOutlines,
    outlineInk,
    outlineWhite,
    outlineColour,
    outlineInkOther,
    outlineInkMachines,
    outlineInkNature,
    outlineInkSticks,
    outlineInkOtherTip,  // what each type of outline covers, in a tooltip over its row
    outlineInkMachinesTip,
    outlineInkNatureTip,
    outlineInkSticksTip,
    outlineWhiteTip,
    outlineColourTip,
    anisotropic,
    improvedMirrors,
    improvedMirrorsTip,
    mirrorView,
    headingFrameTiming,  // VR only
    steadyClock,
    steadyClockTip,
    waitAtFrameEnd,
    waitAtFrameEndTip,
    eyeDrawing,  // how the renderer draws both eyes, VR only
    eyeDrawingTip,
    eyeDrawingTwo,
    eyeDrawingTwoTip,
    eyeDrawingSame,
    eyeDrawingSameTip,
    eyeDrawingOne,
    eyeDrawingOneTip,
    smoothEdges,
    smoothEdgesTip,
    smoothOff,
    smoothSmaa,
    smoothTaa,
    smoothDlaa,
    smoothDlssUltra,
    smoothDlssQuality,
    smoothDlssBalanced,
    smoothDlssPerformance,
    smoothFsrNative,
    smoothFsrQuality,
    smoothFsrBalanced,
    smoothFsrPerformance,
    smoothNeedsRtx,  // why a choice cannot run on this PC
    smoothNeedsCard,
    smoothFilesMissing,
    keepOpen,
    detailedLog,
    language,
    sameAsWindows,
    tabKeybinds,
    keyRecenter,
    keyHorizon,
    keyFirstPerson,
    keySmoothing,
    keyMenu,
    keyPerformance,
    keyEyesAhead,
    keyEyesBack,
    keyEyesLeft,
    keyEyesRight,
    keyEyesUp,
    keyEyesDown,
    keyLeftMirrorLeft,
    keyLeftMirrorRight,
    keyLeftMirrorUp,
    keyLeftMirrorDown,
    keyMiddleMirrorLeft,
    keyMiddleMirrorRight,
    keyMiddleMirrorUp,
    keyMiddleMirrorDown,
    keyRightMirrorLeft,
    keyRightMirrorRight,
    keyRightMirrorUp,
    keyRightMirrorDown,
    headingMirrors,
    leftMirror,
    middleMirror,
    rightMirror,
    mirrorWayLeft,
    mirrorWayRight,
    mirrorWayUp,
    mirrorWayDown,
    pressAKey,
    keyboard,
    gamepad,
    pressButtons,
    padHint,
    keyGameUses,
    keyUsedTwice,
    resetKeybinds,
    startGame,
    startFlat,
    noVrSoftware,  // why the button to play in VR is greyed
    settingsInGame,
    menuHint,
    afterRestart,
    headingCurrent,
    onFoot,
    offsetNow,
    resetOffset,
    resetMirrors,
    playModeVr,
    playModeDesktop,
    columnVr,  // the settings' columns: VR's, the desktop's, and the one of the mode played now in the game's menu
    columnDesktop,
    columnNow,
    bothModes,  // a setting the mod has once for both modes
    bothModesTip,
    vrOnlyTip,  // why a setting is greyed in a mode's column
    desktopLooksUpTip,
    headsetPace,
    headsetPacesTip,
    saveReport,
    gameDidNotStart,
    couldNotWrite,
    reportSaved,
    messageRecentered,
    messageFirstPersonOn,
    messageFirstPersonOff,
    messageHorizonOn,
    messageHorizonOff,
    messageOffsetReset,
    messageMirrors,
    messageSmoothingSmaa,
    messageSmoothingTaa,
    messageSmoothingDlaa,
    messageSmoothingDlss,
    messageSmoothingOff,
    performanceView,
    perfRefresh,
    perfFrames,
    perfLate,
    perfDropped,
    perfProcessor,
    perfGraphics,
    perfGraphProcessor,
    perfGraphGraphics,
    perfTurn,
    perfMeansLimit,  // the legend: what each line, colour and number means, and the names of the numbers
    perfMeansBars,
    perfMeansSlowBars,
    perfMeansMark,
    perfNameRates,
    perfMeansRates,
    perfNameLate,
    perfMeansLate,
    perfNameDropped,
    perfMeansDropped,
    perfNameTimes,
    perfMeansTimes,
    perfNameTurn,
    perfMeansTurn,
    perfMeansColours,
};
constexpr std::size_t kTexts = 243;

// Their names in the language files.
constexpr std::array<std::string_view, kTexts> kTextNames{
    "language_name",
    "version",
    "update_available",
    "update_notes",
    "update_how",
    "update_unzipped",
    "update_by_hand",
    "update_game_running",
    "update_downloading",
    "update_install",
    "update_page",
    "update_later",
    "update_cancel",
    "update_cancelled",
    "update_no_download",
    "update_not_saved",
    "update_wrong_file",
    "update_not_started",
    "ready_to_play",
    "ready_vr_missing",
    "game_installed",
    "game_missing",
    "steam_running",
    "steam_not_running",
    "mod_ready",
    "mod_files_missing",
    "vr_software",
    "vr_software_tip",
    "vr_software_default",
    "vr_software_none",
    "tab_comfort",
    "first_person_view",
    "look_up_on_foot",
    "horizon_lock",
    "mouse_look",
    "hide_driver",
    "cab_camera",
    "cab_camera_tip",
    "cab_camera_seat",
    "cab_camera_game",
    "game_camera_tip",
    "seat_bounces",
    "seat_bounces_tip",
    "tab_graphics",
    "resolution",
    "dominant_eye",
    "left_eye",
    "right_eye",
    "heading_advice",
    "advice_play",
    "advice_measuring",
    "advice_changed",
    "advice_runs_well",
    "advice_runs_half",
    "advice_can_run",
    "advice_too_high",
    "advice_too_heavy",
    "advice_on_time",
    "advice_steady",
    "advice_bottleneck_gpu",
    "advice_bottleneck_cpu",
    "advice_bottleneck_both",
    "advice_try",
    "advice_set",
    "advice_or_set",
    "advice_rate_near",
    "advice_in_steamvr",
    "advice_in_app",
    "advice_steamvr_scale",
    "advice_lower",
    "advice_choose",
    "advice_turn_on",
    "advice_turn_off",
    "lens_mask",
    "lens_mask_tip",
    "monitor_view",
    "monitor_eye",
    "monitor_both",
    "monitor_none",
    "frame_rate_limit",
    "frame_rate_limit_tip",
    "frame_rate_off",
    "vsync",
    "vsync_tip",
    "vsync_game",
    "vsync_on",
    "vsync_off",
    "heading_outlines",
    "outline_ink",
    "outline_white",
    "outline_colour",
    "outline_ink_other",
    "outline_ink_machines",
    "outline_ink_nature",
    "outline_ink_sticks",
    "outline_ink_other_tip",
    "outline_ink_machines_tip",
    "outline_ink_nature_tip",
    "outline_ink_sticks_tip",
    "outline_white_tip",
    "outline_colour_tip",
    "anisotropic",
    "improved_mirrors",
    "improved_mirrors_tip",
    "mirror_view",
    "heading_frame_timing",
    "steady_clock",
    "steady_clock_tip",
    "wait_at_frame_end",
    "wait_at_frame_end_tip",
    "eye_drawing",
    "eye_drawing_tip",
    "eye_drawing_two",
    "eye_drawing_two_tip",
    "eye_drawing_same",
    "eye_drawing_same_tip",
    "eye_drawing_one",
    "eye_drawing_one_tip",
    "smooth_edges",
    "smooth_edges_tip",
    "smooth_off",
    "smooth_smaa",
    "smooth_taa",
    "smooth_dlaa",
    "smooth_dlss_ultra",
    "smooth_dlss_quality",
    "smooth_dlss_balanced",
    "smooth_dlss_performance",
    "smooth_fsr_native",
    "smooth_fsr_quality",
    "smooth_fsr_balanced",
    "smooth_fsr_performance",
    "smooth_needs_rtx",
    "smooth_needs_card",
    "smooth_files_missing",
    "keep_open",
    "detailed_log",
    "language",
    "same_as_windows",
    "tab_keybinds",
    "key_recenter",
    "key_horizon",
    "key_first_person",
    "key_smoothing",
    "key_menu",
    "key_performance",
    "key_eyes_ahead",
    "key_eyes_back",
    "key_eyes_left",
    "key_eyes_right",
    "key_eyes_up",
    "key_eyes_down",
    "key_left_mirror_left",
    "key_left_mirror_right",
    "key_left_mirror_up",
    "key_left_mirror_down",
    "key_middle_mirror_left",
    "key_middle_mirror_right",
    "key_middle_mirror_up",
    "key_middle_mirror_down",
    "key_right_mirror_left",
    "key_right_mirror_right",
    "key_right_mirror_up",
    "key_right_mirror_down",
    "heading_mirrors",
    "left_mirror",
    "middle_mirror",
    "right_mirror",
    "mirror_way_left",
    "mirror_way_right",
    "mirror_way_up",
    "mirror_way_down",
    "press_a_key",
    "keyboard",
    "gamepad",
    "press_buttons",
    "pad_hint",
    "key_game_uses",
    "key_used_twice",
    "reset_keybinds",
    "start_game",
    "start_flat",
    "no_vr_software",
    "settings_in_game",
    "menu_hint",
    "after_restart",
    "heading_current",
    "on_foot",
    "offset_now",
    "reset_offset",
    "reset_mirrors",
    "play_mode_vr",
    "play_mode_desktop",
    "column_vr",
    "column_desktop",
    "column_now",
    "both_modes",
    "both_modes_tip",
    "vr_only_tip",
    "desktop_looks_up_tip",
    "headset_pace",
    "headset_paces_tip",
    "save_report",
    "game_did_not_start",
    "could_not_write",
    "report_saved",
    "message_recentered",
    "message_first_person_on",
    "message_first_person_off",
    "message_horizon_on",
    "message_horizon_off",
    "message_offset_reset",
    "message_mirrors",
    "message_smoothing_smaa",
    "message_smoothing_taa",
    "message_smoothing_dlaa",
    "message_smoothing_dlss",
    "message_smoothing_off",
    "performance_view",
    "perf_refresh",
    "perf_frames",
    "perf_late",
    "perf_dropped",
    "perf_processor",
    "perf_graphics",
    "perf_graph_processor",
    "perf_graph_graphics",
    "perf_turn",
    "perf_means_limit",
    "perf_means_bars",
    "perf_means_slow_bars",
    "perf_means_mark",
    "perf_name_rates",
    "perf_means_rates",
    "perf_name_late",
    "perf_means_late",
    "perf_name_dropped",
    "perf_means_dropped",
    "perf_name_times",
    "perf_means_times",
    "perf_name_turn",
    "perf_means_turn",
    "perf_means_colours",
};
static_assert(static_cast<std::size_t>(Text::perfMeansColours) + 1 == kTexts, "a name for every text");

// A word in braces in a text, such as {key}, and what it becomes.
struct Fill {
    std::string_view name;
    std::string_view value;
};

// The text with each {name} replaced; a name it is not given stays as it is.
inline std::string filled(std::string_view text, std::initializer_list<Fill> fills) {
    std::string result;
    std::size_t done = 0;  // what is in result already
    while (done < text.size()) {
        const std::size_t open = text.find('{', done);
        const std::size_t close = open == std::string_view::npos ? open : text.find('}', open);
        if (close == std::string_view::npos) {
            break;
        }
        result += text.substr(done, open - done);
        const std::string_view name = text.substr(open + 1, close - open - 1);
        const Fill *fill =
            std::find_if(fills.begin(), fills.end(), [&](const Fill &given) { return given.name == name; });
        result += fill != fills.end() ? fill->value : text.substr(open, close - open + 1);
        done = close + 1;
    }
    result += text.substr(done);
    return result;
}

// The words of every text in one language.
class Texts {
  public:
    const std::string &of(Text text) const {
        return words_.at(static_cast<std::size_t>(text));
    }

    std::string of(Text text, std::initializer_list<Fill> fills) const {
        return filled(of(text), fills);
    }

    // Lines of "name = words" over the words there are: a name it does not know, or a line without words, changes
    // nothing. How many texts it gave words to.
    std::size_t read(std::string_view file) {
        constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";  // Notepad may write one
        if (file.starts_with(kByteOrderMark)) {
            file.remove_prefix(kByteOrderMark.size());
        }
        std::size_t given = 0;
        std::istringstream lines{std::string(file)};
        for (std::string line; std::getline(lines, line);) {
            const std::size_t equals = line.find('=');
            if (line.starts_with('#') || equals == std::string::npos) {
                continue;
            }
            const std::string_view name = trimmed(std::string_view(line).substr(0, equals));
            const std::string_view words = trimmed(std::string_view(line).substr(equals + 1));
            for (std::size_t i = 0; i < kTexts; i++) {
                if (kTextNames.at(i) == name && !words.empty()) {
                    words_.at(i) = words;
                    given++;
                }
            }
        }
        return given;
    }

  private:
    static std::string_view trimmed(std::string_view text) {
        constexpr std::string_view kBlank = " \t\r";
        const std::size_t begin = text.find_first_not_of(kBlank);
        return begin == std::string_view::npos ? std::string_view()
                                               : text.substr(begin, text.find_last_not_of(kBlank) - begin + 1);
    }

    std::array<std::string, kTexts> words_{};
};

constexpr std::string_view kEnglish = "en";
constexpr const char *kLanguageFolder = "lang";  // the language files, beside the mod

// The language to show, by its file's name such as "fr": the player's choice, else Windows' own language (such as
// "fr-CA"), else English. Only one of those there is a file for.
inline std::string chosenLanguage(std::string_view choice, std::string_view windows,
                                  const std::vector<std::string> &available) {
    const auto has = [&](std::string_view code) {
        return std::find(available.begin(), available.end(), code) != available.end();
    };
    if (!choice.empty() && has(choice)) {
        return std::string(choice);
    }
    const std::string_view windowsLanguage = windows.substr(0, windows.find('-'));
    if (!windowsLanguage.empty() && has(windowsLanguage)) {
        return std::string(windowsLanguage);
    }
    return std::string(kEnglish);
}

}  // namespace dtvr
