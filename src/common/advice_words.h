// advice_words.h - the recommendations (src/common/performance_advice.h) in the player's words, a line each. Pure
// code, for the settings' tabs and the tests.
#pragma once
#include <optional>
#include <string>
#include <vector>
#include "common/performance_advice.h"
#include "common/settings.h"
#include "common/texts.h"

namespace dtvr {

namespace advice {

constexpr Text upscalerName(Smoothing smoothing) {
    switch (smoothing) {
        case Smoothing::dlssQuality:
            return Text::smoothDlssQuality;
        case Smoothing::dlssBalanced:
            return Text::smoothDlssBalanced;
        case Smoothing::dlssPerformance:
            return Text::smoothDlssPerformance;
        case Smoothing::fsrQuality:
            return Text::smoothFsrQuality;
        case Smoothing::fsrBalanced:
            return Text::smoothFsrBalanced;
        default:
            return Text::smoothFsrPerformance;  // fasterUpscaler gives no other
    }
}

// What to do with a setting, by the names the settings' tabs have for it.
inline std::string remedyWords(const Suggestion &suggestion, const Texts &texts) {
    const std::string from = std::to_string(suggestion.from);
    const auto choose = [&texts](Text setting, Text choice) {
        return texts.of(Text::adviceChoose, {{.name = "setting", .value = texts.of(setting)},
                                             {.name = "choice", .value = texts.of(choice)}});
    };
    switch (suggestion.remedy) {
        case Remedy::steamVrScale:
            return texts.of(Text::adviceSteamVrScale, {{.name = "from", .value = from}});
        case Remedy::renderScale:
            return texts.of(Text::adviceLower, {{.name = "setting", .value = texts.of(Text::resolution)},
                                                {.name = "from", .value = from}});
        case Remedy::upscaler:
            return choose(Text::smoothEdges, upscalerName(suggestion.smoothing));
        case Remedy::oneRun:
            return choose(Text::eyeDrawing, Text::eyeDrawingOne);
        case Remedy::spectatorView:
            return choose(Text::monitorView, Text::monitorEye);
        case Remedy::lensMask:
            return texts.of(Text::adviceTurnOn, {{.name = "setting", .value = texts.of(Text::lensMask)}});
        case Remedy::mirrorsOff:
            break;
    }
    return texts.of(Text::adviceTurnOff, {{.name = "setting", .value = texts.of(Text::improvedMirrors)}});
}

// How many frames make a rate.
inline std::string onTime(int percent, const Texts &texts) {
    return texts.of(Text::adviceOnTime, {{.name = "percent", .value = std::to_string(percent)}});
}

// What the recommended rate gives.
inline std::string resultWords(const Advice &advice, const Texts &texts) {
    if (advice.pace == Advice::Pace::half) {
        return texts.of(Text::adviceSteady, {{.name = "fps", .value = std::to_string(advice.rateHz / 2)}});
    }
    return onTime(advice.heldPercent, texts);
}

// Where to set the headset to the recommended rate: the only thing to do, or instead of what may help.
inline std::string setWords(Text text, const Advice &advice, const Texts &texts) {
    const std::string number = std::to_string(advice.rateHz);
    const std::string rate =
        advice.anyRate ? texts.of(Text::adviceRateNear, {{.name = "rate", .value = number}}) : number + " Hz";
    return texts.of(text,
                    {{.name = "rate", .value = rate},
                     {.name = "place", .value = texts.of(advice.steamVr ? Text::adviceInSteamVr : Text::adviceInApp)},
                     {.name = "result", .value = resultWords(advice, texts)}});
}

// What limits the PC, and what may help.
inline void addSuggestions(const Advice &advice, const Texts &texts, std::vector<std::string> &lines) {
    if (advice.targetHz == 0) {
        return;  // the fastest rate there is
    }
    const Text one = advice.limit == Limit::graphics ? Text::adviceBottleneckGpu : Text::adviceBottleneckCpu;
    lines.push_back(texts.of(advice.limit == Limit::both ? Text::adviceBottleneckBoth : one));
    std::string what;
    for (const std::optional<Suggestion> &suggestion : advice.suggestions) {
        if (suggestion) {
            what += (what.empty() ? "" : ", ") + remedyWords(*suggestion, texts);
        }
    }
    if (!what.empty()) {
        lines.push_back(texts.of(Text::adviceTry, {{.name = "rate", .value = std::to_string(advice.targetHz)},
                                                   {.name = "what", .value = what}}));
    }
}

// The headset's rate does not fit: what may help first, then a rate that fits.
inline void addTooHigh(const Advice &advice, const Texts &texts, std::vector<std::string> &lines) {
    lines.push_back(texts.of(Text::adviceTooHigh, {{.name = "rate", .value = std::to_string(advice.tooHighHz)},
                                                   {.name = "result", .value = onTime(advice.tooHighPercent, texts)}}));
    addSuggestions(advice, texts, lines);
    lines.push_back(setWords(Text::adviceOrSet, advice, texts));
}

// The headset's rate fits, or a faster one does, or it is not known.
inline void addFitting(const Advice &advice, const Texts &texts, std::vector<std::string> &lines) {
    const Text own = advice.pace == Advice::Pace::half ? Text::adviceRunsHalf : Text::adviceRunsWell;
    lines.push_back(
        texts.of(advice.isSet ? own : Text::adviceCanRun, {{.name = "rate", .value = std::to_string(advice.rateHz)},
                                                           {.name = "result", .value = resultWords(advice, texts)}}));
    if (!advice.isSet) {
        lines.push_back(setWords(Text::adviceSet, advice, texts));
    }
    addSuggestions(advice, texts, lines);
}

}  // namespace advice

// The lines under the heading, at most four; without advice yet one, which says what is needed for it.
inline std::vector<std::string> adviceLines(const Advice &advice, const Texts &texts) {
    switch (advice.state) {
        case Advice::State::nothing:
            return {texts.of(Text::advicePlay)};
        case Advice::State::changed:
            return {texts.of(Text::adviceChanged)};
        case Advice::State::measuring:
            return {
                texts.of(Text::adviceMeasuring, {{.name = "minutes", .value = std::to_string(advice.minutesLeft)}})};
        case Advice::State::ready:
            break;
    }
    std::vector<std::string> lines;
    if (advice.pace == Advice::Pace::none) {
        lines.push_back(texts.of(Text::adviceTooHeavy));
        advice::addSuggestions(advice, texts, lines);
    } else if (advice.tooHighHz != 0) {
        advice::addTooHigh(advice, texts, lines);
    } else {
        advice::addFitting(advice, texts, lines);
    }
    return lines;
}

}  // namespace dtvr
