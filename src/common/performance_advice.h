// performance_advice.h - the recommendations: from how long a VR session's frames worked (src/common/play_record.h),
// which refresh rate of the headset fits this PC, what keeps it from a faster one, and which settings may help. SteamVR
// shows a game that misses the refresh every second, third or fourth one only, and each change between those stutters:
// a slower rate that nearly every frame makes is smoother than a faster one that few do. Pure code: the menu and the
// launcher both work the advice out when they show it, so they agree. It changes no setting.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "common/play_record.h"
#include "common/settings.h"
#include "common/work_history.h"

namespace dtvr {

// Play to be measured before anything is said: long enough for a drive and some digging.
constexpr double kLeastPlayMs = 180'000.0;

// A rate fits when so many of the frames are done within a refresh, less a margin. Of the sessions recorded on
// 2026-12-23 and 24, the ones that felt right at 90 Hz have 99 % of their frames within it at any margin up to 10 %,
// and one that stuttered 94.5 % without a margin and 87 % with this one. The margin is for what a frame's work does not
// tell: SteamVR's own work on the same graphics card, some 0.3 to 0.5 ms a refresh.
constexpr double kFittingShare = 0.98;
constexpr double kMargin = 0.05;
// A faster rate than the headset is set to has to fit with more room, so that two sessions a little apart do not
// recommend one rate and then the other.
constexpr double kMarginToRaise = 0.10;

// A setting that may help, by what the player does with it.
enum class Remedy : std::uint8_t {
    steamVrScale,   // SteamVR's render resolution down to 100 %
    renderScale,    // the mod's Render Scale down to 100 %
    upscaler,       // this choice of Anti-Aliasing & Upscaling
    lensMask,       // on
    oneRun,         // Eye Drawing: One Run
    mirrorsOff,     // Enhanced Mirrors off
    spectatorView,  // the dominant eye on the monitor in the place of the Streamer View
};

struct Suggestion {
    Remedy remedy = Remedy::steamVrScale;
    int from = 0;                          // percent, of the two scales
    Smoothing smoothing = Smoothing::off;  // of the upscaler

    bool operator==(const Suggestion &) const = default;
};

// What a frame spends too long on for the rate aimed at.
enum class Limit : std::uint8_t {
    processor,
    graphics,
    both,
};

struct Advice {
    enum class State : std::uint8_t {
        nothing,    // no session yet
        measuring,  // more play is needed
        changed,    // the settings are no longer the session's
        ready,
    };

    // How the recommended rate is held.
    enum class Pace : std::uint8_t {
        full,  // a new frame for each refresh
        half,  // for every second one
        none,  // not even that at the slowest rate: the settings first
    };

    State state = State::nothing;
    int minutesLeft = 0;  // while measuring
    Pace pace = Pace::none;
    int rateHz = 0;          // recommended; 0 with Pace::none
    int heldPercent = 0;     // of the frames, that make it
    bool isSet = false;      // the headset is set to it already
    bool anyRate = false;    // the headset's rates are not known: it may not have this one
    bool steamVr = false;    // SteamVR sets the rate, not another app
    int tooHighHz = 0;       // the headset's rate, when it does not fit; 0: it does, or is not known
    int tooHighPercent = 0;  // of the frames, that make it
    int targetHz = 0;        // what the suggestions are for: the headset's rate, or the next faster one; 0: none
    Limit limit = Limit::graphics;
    std::array<std::optional<Suggestion>, 2> suggestions{};

    bool operator==(const Advice &) const = default;
};

// What the advice depends on beside the session.
struct AdviceContext {
    PlaySetup setup;    // as the player has the settings now
    int headsetHz = 0;  // the rate the headset is set to now; 0: as in the session
    bool dlss = false;  // NVIDIA's DLSS can run here
    bool fsr = false;   // AMD's FSR can
};

namespace advice {

// The refresh rates of headsets, whole Hz, the slowest first; a Valve Index has no 72.
constexpr std::array<int, 5> kRates{72, 80, 90, 120, 144};
constexpr int kNotOfIndex = 72;

// The share of the times that are done within so many refreshes, less the margin.
inline double shareAt(const WorkSpread &times, int rateHz, int refreshes, double margin) {
    constexpr double kMsPerSecond = 1000.0;
    return rateHz > 0 ? times.shareWithin(refreshes * kMsPerSecond / rateHz * (1.0 - margin)) : 0.0;
}

inline bool fits(const WorkSpread &times, int rateHz, int refreshes, double margin) {
    return shareAt(times, rateHz, refreshes, margin) >= kFittingShare;
}

// Rounded down: the share asked for (kFittingShare) is said of what fits, never of what just does not.
inline int percent(double share) {
    constexpr double kPercent = 100.0;
    constexpr double kRounding = 1e-6;
    return static_cast<int>(share * kPercent + kRounding);
}

// The rates to choose from, with the one the headset is set to, the slowest first.
inline std::vector<int> rates(int headsetHz, bool valveIndex) {
    std::vector<int> all(kRates.begin(), kRates.end());
    if (valveIndex) {
        std::erase(all, kNotOfIndex);
    }
    if (headsetHz > 0 && std::ranges::find(all, headsetHz) == all.end()) {
        all.insert(std::ranges::upper_bound(all, headsetHz), headsetHz);
    }
    return all;
}

// The fastest rate whose refreshes, so many for each frame, nearly every frame makes; the headset's own, when it fits,
// unless a faster one fits with more room. 0: none.
inline int bestRate(const WorkSpread &longer, const std::vector<int> &rates, int headsetHz, int refreshes) {
    const auto fastest = [&](double margin) {
        int best = 0;
        for (const int rate : rates) {
            best = fits(longer, rate, refreshes, margin) ? rate : best;
        }
        return best;
    };
    const int best = fastest(kMargin);
    if (headsetHz == 0 || best <= headsetHz || !fits(longer, headsetHz, refreshes, kMargin)) {
        return best;
    }
    return std::max(fastest(kMarginToRaise), headsetHz);
}

// The next faster upscaling than this choice: DLSS where it runs, else FSR. Nothing after the fastest.
constexpr std::optional<Smoothing> fasterUpscaler(Smoothing now, bool dlss, bool fsr) {
    switch (now) {
        case Smoothing::dlssUltra:
            return Smoothing::dlssQuality;
        case Smoothing::dlssQuality:
            return Smoothing::dlssBalanced;
        case Smoothing::dlssBalanced:
            return Smoothing::dlssPerformance;
        case Smoothing::fsrQuality:
            return Smoothing::fsrBalanced;
        case Smoothing::fsrBalanced:
            return Smoothing::fsrPerformance;
        case Smoothing::dlssPerformance:
        case Smoothing::fsrPerformance:
            return std::nullopt;
        default:
            break;
    }
    if (dlss) {
        return Smoothing::dlssQuality;
    }
    return fsr ? std::optional(Smoothing::fsrQuality) : std::nullopt;
}

// What may spare the graphics card work, the most first; only what the player has not chosen already.
inline std::vector<Suggestion> forGraphics(const AdviceContext &now) {
    constexpr int kWhole = 100;  // percent
    const PlaySetup &setup = now.setup;
    std::vector<Suggestion> all;
    if (setup.streamerView) {
        all.push_back({.remedy = Remedy::spectatorView});  // the only one the headset's picture loses nothing by
    }
    if (setup.steamVrScale > kWhole) {
        all.push_back({.remedy = Remedy::steamVrScale, .from = setup.steamVrScale});
    }
    if (setup.resolution > kWhole) {
        all.push_back({.remedy = Remedy::renderScale, .from = setup.resolution});
    }
    if (const auto faster = fasterUpscaler(setup.smoothing, now.dlss, now.fsr)) {
        all.push_back({.remedy = Remedy::upscaler, .smoothing = *faster});
    }
    if (!setup.lensMask) {
        all.push_back({.remedy = Remedy::lensMask});
    }
    if (setup.improvedMirrors) {
        all.push_back({.remedy = Remedy::mirrorsOff});
    }
    return all;
}

// The same for the processor, which the pictures' size costs nothing.
inline std::vector<Suggestion> forProcessor(const AdviceContext &now) {
    std::vector<Suggestion> all;
    if (now.setup.eyeDrawing != EyeDrawing::oneRun) {
        all.push_back({.remedy = Remedy::oneRun});
    }
    if (now.setup.streamerView) {
        all.push_back({.remedy = Remedy::spectatorView});
    }
    if (now.setup.improvedMirrors) {
        all.push_back({.remedy = Remedy::mirrorsOff});
    }
    return all;
}

// What keeps the frames from the rate aimed at, and at most two settings that may help: when both the processor and
// the graphics card do, one for each, the one that is further from it first.
inline void suggest(const PlayWork &work, const AdviceContext &now, Advice &advice) {
    const double processor = shareAt(work.processor, advice.targetHz, 1, kMargin);
    const double graphics = shareAt(work.graphics, advice.targetHz, 1, kMargin);
    const bool processorFirst = processor < graphics;
    std::vector<Suggestion> first = processorFirst ? forProcessor(now) : forGraphics(now);
    if (std::max(processor, graphics) < kFittingShare) {
        advice.limit = Limit::both;
        first.resize(std::min<std::size_t>(first.size(), 1));
        for (const Suggestion &other : processorFirst ? forGraphics(now) : forProcessor(now)) {
            if (std::ranges::find(first, other) == first.end()) {
                first.push_back(other);
                break;
            }
        }
    } else {
        advice.limit = processorFirst ? Limit::processor : Limit::graphics;
    }
    for (std::size_t i = 0; i < std::min(first.size(), advice.suggestions.size()); i++) {
        advice.suggestions.at(i) = first.at(i);
    }
}

}  // namespace advice

// From the session measured now, or the last one; nullptr: none.
inline Advice adviceOf(const PlayRecord *record, const AdviceContext &now) {
    constexpr double kMsPerMinute = 60'000.0;
    if (record == nullptr) {
        return {};
    }
    const PlayWork &work = record->work;
    if (work.playedMs < kLeastPlayMs || work.longer.total() == 0) {
        const double left = std::max(kLeastPlayMs - work.playedMs, 0.0) / kMsPerMinute;
        return {.state = Advice::State::measuring, .minutesLeft = std::max(static_cast<int>(std::ceil(left)), 1)};
    }
    if (!isSameSetup(record->setup, now.setup)) {
        return {.state = Advice::State::changed};
    }
    const int headsetHz = now.headsetHz > 0 ? now.headsetHz : record->headsetHz;
    const std::vector<int> rates = advice::rates(headsetHz, record->valveIndex);
    Advice result{.state = Advice::State::ready, .anyRate = !record->valveIndex, .steamVr = record->steamVr};
    int refreshes = 1;
    result.rateHz = advice::bestRate(work.longer, rates, headsetHz, refreshes);
    if (result.rateHz != 0) {
        result.pace = Advice::Pace::full;
        const auto next = std::ranges::upper_bound(rates, result.rateHz);
        result.targetHz = next != rates.end() ? *next : 0;
    } else {
        refreshes = 2;
        result.rateHz = advice::bestRate(work.longer, rates, headsetHz, refreshes);
        result.pace = result.rateHz != 0 ? Advice::Pace::half : Advice::Pace::none;
        result.targetHz = rates.front();
    }
    result.isSet = result.rateHz != 0 && result.rateHz == headsetHz;
    result.heldPercent = advice::percent(advice::shareAt(work.longer, result.rateHz, refreshes, kMargin));
    // The player's own rate comes first: what may help to hold it, and only then a slower one that fits.
    if (headsetHz != 0 && !result.isSet && !advice::fits(work.longer, headsetHz, 1, kMargin)) {
        result.tooHighHz = headsetHz;
        result.tooHighPercent = advice::percent(advice::shareAt(work.longer, headsetHz, 1, kMargin));
        result.targetHz = result.pace == Advice::Pace::full ? headsetHz : result.targetHz;
    }
    if (result.targetHz != 0) {
        advice::suggest(work, now, result);
    }
    return result;
}

}  // namespace dtvr
