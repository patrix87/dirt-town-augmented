// graphics_parts.h - the graphics card's work on a frame, part by part: the marks of time the mod puts into a frame's
// commands with its debug setting, and each part's time worked out from them.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace dtvr {

// The gaps in a frame that are told apart as idle: after commands the game sends before it draws, until its next ones.
// Past so many the last one's marks are set anew, and what was between them before counts as work.
inline constexpr std::size_t kIdleGaps = 8;

// A mark of time: when the graphics card got to this point of a frame's commands. Each mark but the first ends a
// part, which gets the time since the mark before it, in the order the graphics card passed them. The eyes' marks are
// in the order the eyes are drawn: the dominant eye last.
enum class GraphicsMark : std::uint8_t {
    frameBegin,  // on the queue, before the game's first commands of the frame
    idleBegin,   // the game's commands sent before the frame's drawing are done: the first of kIdleGaps pairs
    idleEnd,     // on the queue, before the game's next commands
    beforeSeat = idleBegin + 2 * kIdleGaps,  // the game's renderer is asked where the seat is
    seat,
    beforeStreamer,
    streamer,          // the game's renderer has drawn the Streamer View's picture
    streamerSmoothed,  // its SMAA, or its depth image copied for its TAA
    beforeFirstEye,
    firstEye,          // the game's renderer has drawn the eye, with the lens mask's draw into its depth image
    firstEyeBlack,     // never set: only the eye the monitor shows gets black corners
    firstEyeCopied,    // out of the game's image, where it was not drawn into the mod's
    firstEyeSmoothed,  // SMAA's three passes
    firstEyeDepth,     // the depth image copied for the smoothing over frames
    beforeLastEye,
    lastEye,
    lastEyeBlack,  // the lens mask's black corners, for the monitor
    lastEyeCopied,
    lastEyeSmoothed,
    lastEyeDepth,
    beforeWindow,  // the game copies the dominant eye's picture into its window
    window,
    beforeInterface,  // the game begins to draw its interface onto its window
    panelBegin,       // the game's commands are done, and the mod's copy of the interface begins
    panel,
    smoothingBegin,  // the mod's command list with both eyes' motion pass and DLSS, or the mod's TAA (no motion pass)
    leftMotion,
    leftSmoothed,
    rightMotion,
    rightSmoothed,
    streamerTaaBegin,  // the mod's command list with the Streamer View's TAA
    streamerTaa,
    copyBegin,  // the mod's command list with the copies into the headset's images
    eyesCopied,
    panelsCopied,
    frameEnd,  // on the queue, once the frame is handed to the headset
};

inline constexpr std::size_t kGraphicsMarks = 50;

// The marks around a frame's idle gap of this number, from 0.
constexpr GraphicsMark idleBeginOf(std::size_t gap) {
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): the pairs after the first have numbers, not names
    return static_cast<GraphicsMark>(static_cast<std::size_t>(GraphicsMark::idleBegin) + 2 * gap);
}

constexpr GraphicsMark idleEndOf(std::size_t gap) {
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): as above
    return static_cast<GraphicsMark>(static_cast<std::size_t>(GraphicsMark::idleEnd) + 2 * gap);
}

constexpr bool isIdleEnd(std::size_t mark) {
    constexpr auto kFirst = static_cast<std::size_t>(GraphicsMark::idleEnd);
    return mark >= kFirst && mark < kFirst + 2 * kIdleGaps && (mark - kFirst) % 2 == 0;
}

// The mark of the eye drawn last that stands for this one of the eye drawn first.
constexpr GraphicsMark ofLastEye(GraphicsMark ofFirstEye) {
    constexpr int kEyeMarks =
        static_cast<int>(GraphicsMark::beforeLastEye) - static_cast<int>(GraphicsMark::beforeFirstEye);
    return static_cast<GraphicsMark>(static_cast<int>(ofFirstEye) + kEyeMarks);
}

enum class GraphicsPart : std::uint8_t {
    gameBefore,     // the game's commands before its renderer draws the eyes
    seat,           // the game's renderer asked where the seat is
    streamer,       // the game's renderer for the Streamer View on the monitor
    streamerEdges,  // that picture's smoothing
    firstEye,       // the game's renderer for the eye drawn first
    lastEye,        // and for the dominant eye
    lensBlack,      // the lens mask's black corners in the dominant eye
    eyeCopy,        // the eye drawn first copied out of the game's image
    smaa,           // SMAA, both eyes
    depthCopy,      // the depth images kept for the smoothing over frames, both eyes
    monitor,        // the dominant eye's picture into the game's window
    gameRest,       // the game's other commands after the eyes
    gameInterface,  // the game's interface onto its window, and the window shown
    panel,          // the interface drawn again for its panel in the headset
    motion,         // the motion passes, both eyes
    smoothedLeft,   // the smoothing over frames (TAA, DLAA, DLSS), the left eye
    smoothedRight,  // and the right eye
    headsetEyes,    // the eyes copied into the headset's images
    headsetPanels,  // the panels copied into the headset's images
    headsetEnd,     // what the headset's software puts on the queue when it is given the frame
};

inline constexpr std::size_t kGraphicsParts = 20;

struct GraphicsPartName {
    std::string_view column;  // in the table of frames
    std::string_view words;   // in the log
};

inline constexpr std::array<GraphicsPartName, kGraphicsParts> kGraphicsPartNames{{
    {"gpu_game_before", "the game before the eyes"},
    {"gpu_seat", "asking for the seat"},
    {"gpu_streamer", "the renderer for the Streamer View"},
    {"gpu_streamer_smoothing", "the Streamer View's smoothing"},
    {"gpu_eye_first", "the renderer for the eye drawn first"},
    {"gpu_eye_last", "the renderer for the dominant eye"},
    {"gpu_lens_black", "the lens mask's black corners"},
    {"gpu_eye_copy", "the copy of the eye drawn first"},
    {"gpu_smaa", "SMAA"},
    {"gpu_depth_copy", "the depth kept for the smoothing over frames"},
    {"gpu_monitor", "the monitor's picture"},
    {"gpu_game_rest", "the game's other commands"},
    {"gpu_game_interface", "the game's interface and window"},
    {"gpu_panel", "the interface's panel"},
    {"gpu_motion", "the motion passes"},
    {"gpu_smoothing_left", "the smoothing over frames of the left eye"},
    {"gpu_smoothing_right", "the smoothing over frames of the right eye"},
    {"gpu_headset_eyes", "the eyes into the headset's images"},
    {"gpu_headset_panels", "the panels into the headset's images"},
    {"gpu_headset_end", "the headset's own on the queue"},
}};

// The part each mark ends, by the mark's number. The end of an idle gap ends none, but where its begin is missing.
inline constexpr std::array<GraphicsPart, kGraphicsMarks> kPartEnded{
    GraphicsPart::gameBefore,  // frameBegin: ends nothing
    GraphicsPart::gameBefore,    GraphicsPart::gameBefore, GraphicsPart::gameBefore,    GraphicsPart::gameBefore,
    GraphicsPart::gameBefore,    GraphicsPart::gameBefore, GraphicsPart::gameBefore,    GraphicsPart::gameBefore,
    GraphicsPart::gameBefore,    GraphicsPart::gameBefore, GraphicsPart::gameBefore,    GraphicsPart::gameBefore,
    GraphicsPart::gameBefore,    GraphicsPart::gameBefore, GraphicsPart::gameBefore,    GraphicsPart::gameBefore,
    GraphicsPart::gameBefore,    GraphicsPart::seat,       GraphicsPart::gameBefore,    GraphicsPart::streamer,
    GraphicsPart::streamerEdges, GraphicsPart::gameBefore, GraphicsPart::firstEye,      GraphicsPart::lensBlack,
    GraphicsPart::eyeCopy,       GraphicsPart::smaa,       GraphicsPart::depthCopy,     GraphicsPart::gameBefore,
    GraphicsPart::lastEye,       GraphicsPart::lensBlack,  GraphicsPart::eyeCopy,       GraphicsPart::smaa,
    GraphicsPart::depthCopy,     GraphicsPart::gameRest,   GraphicsPart::monitor,       GraphicsPart::gameRest,
    GraphicsPart::gameInterface, GraphicsPart::panel,      GraphicsPart::gameRest,      GraphicsPart::motion,
    GraphicsPart::smoothedLeft,  GraphicsPart::motion,     GraphicsPart::smoothedRight, GraphicsPart::gameRest,
    GraphicsPart::streamerEdges, GraphicsPart::gameRest,   GraphicsPart::headsetEyes,   GraphicsPart::headsetPanels,
    GraphicsPart::headsetEnd,
};

// Whether a part of the graphics card's work is the mod's own, for the performance view: the game's renderer, for the
// eyes, the Streamer View and the seat, its other commands, its interface and its window are the game's; the lens
// mask's black, the copies, the smoothing and the headset's images are the mod's, and so is what the headset's software
// puts on the queue, which a game played flat would not have.
constexpr bool isModsPart(GraphicsPart part) {
    switch (part) {
        case GraphicsPart::gameBefore:
        case GraphicsPart::seat:
        case GraphicsPart::streamer:
        case GraphicsPart::firstEye:
        case GraphicsPart::lastEye:
        case GraphicsPart::monitor:
        case GraphicsPart::gameRest:
        case GraphicsPart::gameInterface:
            return false;
        default:
            return true;
    }
}

// The graphics card's time of one frame, milliseconds.
struct GraphicsTimes {
    std::array<double, kGraphicsParts> parts{};
    double whole = 0.0;   // from the frame's first mark to its last, without the idle time: the parts' sum
    double queued = 0.0;  // how long the frame's first commands waited on the queue before the graphics card began
    // Between the game's commands sent before the frame's drawing and its next ones, when the graphics card had nothing
    // of the frame to do: no work, and in none of the times above.
    double idle = 0.0;
};

// The mod's share of a frame's time on the graphics card, milliseconds.
inline double modsShare(const GraphicsTimes &times) {
    double share = 0.0;
    for (std::size_t i = 0; i < kGraphicsParts; i++) {
        share += isModsPart(static_cast<GraphicsPart>(i)) ? times.parts.at(i) : 0.0;
    }
    return share;
}

// The work of a frame on the graphics card without what comes after its pictures are in the headset's images, the last
// part: there it mostly waits for the headset's software (5 ms of 13.9 at 72 Hz in the product owner's session of
// 2026-12-24, 0.2 ms when the game is late). Milliseconds; the whole time of a frame the headset got no pictures in.
constexpr double workOf(const GraphicsTimes &times) {
    const auto part = [&times](GraphicsPart which) {
        return times.parts.at(static_cast<std::size_t>(which));
    };
    const bool inHeadset = part(GraphicsPart::headsetEyes) > 0.0 || part(GraphicsPart::headsetPanels) > 0.0;
    return inHeadset ? times.whole - part(GraphicsPart::headsetEnd) : times.whole;
}

// A frame's times from its marks: `ticks` is each mark's time as the graphics card counts it, `set` has a bit for
// each mark the frame's commands had (bit 0: frameBegin). A mark that was set and never run, as in commands the game
// dropped, holds an older frame's time and is left out. The time from an idle gap's begin to its end is no part's.
// Nothing without the frame's first and last mark.
inline std::optional<GraphicsTimes> graphicsTimes(std::span<const std::uint64_t, kGraphicsMarks> ticks,
                                                  std::uint64_t set, double ticksPerMs) {
    struct Passed {
        std::uint64_t tick = 0;
        std::size_t mark = 0;
    };

    const auto isSet = [set](std::size_t mark) {
        return ((set >> mark) & 1U) != 0;
    };
    const std::uint64_t begin = ticks.front();
    const std::uint64_t end = ticks.back();
    if (!isSet(0) || !isSet(kGraphicsMarks - 1) || end < begin || ticksPerMs <= 0.0) {
        return std::nullopt;
    }
    std::array<Passed, kGraphicsMarks> passed{};
    std::size_t count = 0;
    for (std::size_t mark = 1; mark < kGraphicsMarks; mark++) {
        if (isSet(mark) && ticks[mark] >= begin && ticks[mark] <= end) {
            passed.at(count++) = {.tick = ticks[mark], .mark = mark};
        }
    }
    const auto first = passed.begin();
    std::sort(first, first + static_cast<std::ptrdiff_t>(count), [](const Passed &one, const Passed &other) {
        return one.tick != other.tick ? one.tick < other.tick : one.mark < other.mark;
    });
    GraphicsTimes times;
    std::uint64_t last = begin;
    for (std::size_t i = 0; i < count; i++) {
        const Passed &now = passed.at(i);
        const bool idle = isIdleEnd(now.mark) && i > 0 && passed.at(i - 1).mark + 1 == now.mark;
        double &time = idle ? times.idle : times.parts.at(static_cast<std::size_t>(kPartEnded.at(now.mark)));
        time += static_cast<double>(now.tick - last) / ticksPerMs;
        last = now.tick;
    }
    times.whole = static_cast<double>(end - begin) / ticksPerMs - times.idle;
    return times;
}

}  // namespace dtvr
