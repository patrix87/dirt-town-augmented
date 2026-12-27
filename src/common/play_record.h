// play_record.h - what the mod keeps of the last VR session for the recommendations: how long its frames worked
// (src/common/work_history.h) and with which settings, as a small text file beside the mod's settings. The mod writes
// it, the mod and the launcher read it (src/common/performance_advice.h works the advice out). Nothing in it is about
// the player. Pure code but for reading and writing the file.
#pragma once
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include "common/settings.h"
#include "common/text_file.h"
#include "common/work_history.h"

namespace dtvr {

constexpr const char *kPlayRecordFile = "DirtTownAugmented-performance.txt";  // beside the settings

// What makes a frame in the headset cost more or less, as the mod runs with it.
struct PlaySetup {
    int eyeWidth = 0;  // pixels the headset asks for; 0: not known
    int eyeHeight = 0;
    int steamVrScale = 0;  // SteamVR's render resolution, percent; 0: not known, or chosen by SteamVR
    int resolution = 0;    // the Render Scale, percent
    Smoothing smoothing = Smoothing::off;
    EyeDrawing eyeDrawing = EyeDrawing::twoRuns;
    bool lensMask = false;
    bool improvedMirrors = false;
    int mirrorPercent = 0;      // how wide the game draws them (mirrorDrawnPercent); 0 without the enhanced mirrors
    bool streamerView = false;  // the game drawn once more for the monitor

    bool operator==(const PlaySetup &) const = default;
};

// From the player's settings, in VR. mirrorStart: the mirrors' width the game started with (mirrorStartPercent).
inline PlaySetup setupOf(const Settings &settings, int mirrorStart, int steamVrScale) {
    return {.eyeWidth = 0,
            .eyeHeight = 0,
            .steamVrScale = steamVrScale,
            .resolution = settings.resolution,
            .smoothing = settings.modes[PlayMode::vr].smoothing,
            .eyeDrawing = settings.eyeDrawing,
            .lensMask = settings.lensMask,
            .improvedMirrors = settings.improvedMirrors,
            .mirrorPercent = settings.improvedMirrors ? mirrorDrawnPercent(mirrorStart) : 0,
            .streamerView = settings.monitorView == MonitorView::streamer};
}

// Whether frames cost the same with both, as far as both are known.
inline bool isSameSetup(const PlaySetup &one, PlaySetup other) {
    if (one.eyeWidth == 0 || other.eyeWidth == 0) {
        other.eyeWidth = one.eyeWidth;
        other.eyeHeight = one.eyeHeight;
    }
    if (one.steamVrScale == 0 || other.steamVrScale == 0) {
        other.steamVrScale = one.steamVrScale;
    }
    return one == other;
}

struct PlayRecord {
    PlaySetup setup;
    int headsetHz = 0;        // the rate the headset was set to; 0: not known
    bool steamVr = false;     // SteamVR ran the headset, not another OpenXR runtime
    bool valveIndex = false;  // a Valve Index, whose rates are known
    PlayWork work;

    bool operator==(const PlayRecord &) const = default;
};

namespace play_record {

constexpr int kVersion = 1;  // of the file: another one is not read
constexpr std::string_view kProcessor = "processor";
constexpr std::string_view kGraphics = "graphics";
constexpr std::string_view kLonger = "longer";

inline std::string spreadText(const WorkSpread &spread) {
    std::string text;
    std::size_t end = WorkSpread::kSteps;
    while (end > 0 && spread.counts().at(end - 1) == 0) {
        end--;  // the zeros at the end are left out
    }
    for (std::size_t i = 0; i < end; i++) {
        std::format_to(std::back_inserter(text), " {}", spread.counts().at(i));
    }
    return text;
}

using Lines = std::map<std::string, std::string, std::less<>>;

// A whole number in these bounds; nothing when the line is missing or says anything else.
inline std::optional<int> number(const Lines &lines, std::string_view name, int least, int most) {
    const auto line = lines.find(name);
    if (line == lines.end()) {
        return std::nullopt;
    }
    const std::string &text = line->second;
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    const bool whole = error == std::errc() && end == text.data() + text.size();
    return whole && value >= least && value <= most ? std::optional(value) : std::nullopt;
}

inline std::optional<WorkSpread> spread(const Lines &lines, std::string_view name) {
    constexpr std::uint32_t kMostFrames = 1U << 28U;  // some 20 days at 144 Hz
    const auto line = lines.find(name);
    if (line == lines.end()) {
        return std::nullopt;
    }
    WorkSpread::Counts counts{};
    std::size_t count = 0;
    std::istringstream words(line->second);
    for (std::string word; words >> word;) {
        std::uint32_t value = 0;
        const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), value);
        if (error != std::errc() || end != word.data() + word.size() || value > kMostFrames || count == counts.size()) {
            return std::nullopt;
        }
        counts.at(count++) = value;
    }
    const WorkSpread read(counts);
    return read.total() != 0 ? std::optional(read) : std::nullopt;
}

inline std::optional<PlaySetup> setup(const Lines &lines) {
    constexpr int kMostPixels = 100'000;
    constexpr int kMostScale = 1000;  // percent
    const auto width = number(lines, "eye_width", 0, kMostPixels);
    const auto height = number(lines, "eye_height", 0, kMostPixels);
    const auto scale = number(lines, "steamvr_scale", 0, kMostScale);
    const auto resolution = number(lines, "resolution", kLeastResolution, kMostResolution);
    const auto lensMask = number(lines, "lens_mask", 0, 1);
    const auto mirrors = number(lines, "improved_mirrors", 0, 1);
    const auto mirrorPercent = number(lines, "mirror_percent", 0, kMostMirrorView);
    const auto streamer = number(lines, "streamer_view", 0, 1);  // not in the files of 1.2.0 and before
    const auto smoothing = lines.find("smoothing");
    const auto eyes = lines.find("eye_drawing");
    if (!width || !height || !scale || !resolution || !lensMask || !mirrors || !mirrorPercent ||
        smoothing == lines.end() || eyes == lines.end()) {
        return std::nullopt;
    }
    PlaySetup setup{.eyeWidth = *width,
                    .eyeHeight = *height,
                    .steamVrScale = *scale,
                    .resolution = *resolution,
                    .lensMask = *lensMask != 0,
                    .improvedMirrors = *mirrors != 0,
                    .mirrorPercent = *mirrorPercent,
                    .streamerView = streamer.value_or(0) != 0};
    settings_text::readSmoothing(smoothing->second, setup.smoothing);
    settings_text::readEyeDrawing(eyes->second, setup.eyeDrawing);
    const bool known = settings_text::smoothingText(setup.smoothing) == smoothing->second &&
                       settings_text::eyeDrawingText(setup.eyeDrawing) == eyes->second;
    return known ? std::optional(setup) : std::nullopt;
}

}  // namespace play_record

inline std::string formatPlayRecord(const PlayRecord &record) {
    const PlaySetup &setup = record.setup;
    std::string text =
        "# How long the frames of the last VR session worked, for the launcher's and the menu's recommendations.\n"
        "# The last three lines count frames by their milliseconds of work, in steps of 0.25 ms.\n";
    const auto line = [&text](std::string_view name, const auto &value) {
        std::format_to(std::back_inserter(text), "{} = {}\n", name, value);
    };
    line("version", play_record::kVersion);
    line("eye_width", setup.eyeWidth);
    line("eye_height", setup.eyeHeight);
    line("steamvr_scale", setup.steamVrScale);
    line("resolution", setup.resolution);
    line("smoothing", settings_text::smoothingText(setup.smoothing));
    line("eye_drawing", settings_text::eyeDrawingText(setup.eyeDrawing));
    line("lens_mask", setup.lensMask ? 1 : 0);
    line("improved_mirrors", setup.improvedMirrors ? 1 : 0);
    line("mirror_percent", setup.mirrorPercent);
    line("streamer_view", setup.streamerView ? 1 : 0);
    line("headset_hz", record.headsetHz);
    line("steamvr", record.steamVr ? 1 : 0);
    line("valve_index", record.valveIndex ? 1 : 0);
    line("played_ms", static_cast<int>(record.work.playedMs));
    std::format_to(std::back_inserter(text), "{} ={}\n", play_record::kProcessor,
                   play_record::spreadText(record.work.processor));
    std::format_to(std::back_inserter(text), "{} ={}\n", play_record::kGraphics,
                   play_record::spreadText(record.work.graphics));
    std::format_to(std::back_inserter(text), "{} ={}\n", play_record::kLonger,
                   play_record::spreadText(record.work.longer));
    return text;
}

// Nothing when a line is missing, damaged or out of its bounds, or the file is another version's.
inline std::optional<PlayRecord> parsePlayRecord(const std::string &text) {
    constexpr int kMostHz = 1000;
    constexpr int kMostPlayedMs = 2'000'000'000;  // 23 days
    play_record::Lines lines;
    std::istringstream stream(text);
    for (std::string line; std::getline(stream, line);) {
        const std::size_t equals = line.find('=');
        if (line.starts_with('#') || equals == std::string::npos) {
            continue;
        }
        const std::string_view all(line);
        lines.insert_or_assign(std::string(settings_text::trimmed(all.substr(0, equals))),
                               std::string(settings_text::trimmed(all.substr(equals + 1))));
    }
    if (!play_record::number(lines, "version", play_record::kVersion, play_record::kVersion)) {
        return std::nullopt;
    }
    const std::optional<PlaySetup> setup = play_record::setup(lines);
    const auto rate = play_record::number(lines, "headset_hz", 0, kMostHz);
    const auto steamVr = play_record::number(lines, "steamvr", 0, 1);
    const auto index = play_record::number(lines, "valve_index", 0, 1);
    const auto played = play_record::number(lines, "played_ms", 1, kMostPlayedMs);
    const auto processor = play_record::spread(lines, play_record::kProcessor);
    const auto graphics = play_record::spread(lines, play_record::kGraphics);
    const auto longer = play_record::spread(lines, play_record::kLonger);
    if (!setup || !rate || !steamVr || !index || !played || !processor || !graphics || !longer ||
        graphics->total() != longer->total()) {
        return std::nullopt;
    }
    return PlayRecord{.setup = *setup,
                      .headsetHz = *rate,
                      .steamVr = *steamVr != 0,
                      .valveIndex = *index != 0,
                      .work = {.processor = *processor,
                               .graphics = *graphics,
                               .longer = *longer,
                               .playedMs = static_cast<double>(*played)}};
}

// Nothing without a file, or when it cannot be read as one.
inline std::optional<PlayRecord> loadPlayRecord(const std::filesystem::path &file) {
    const std::optional<std::string> text = readText(file);
    return text ? parsePlayRecord(*text) : std::nullopt;
}

// Whether the file could be written: whole into another file first, so that one cut short never takes its place.
inline bool savePlayRecord(const std::filesystem::path &file, const PlayRecord &record) {
    std::filesystem::path half = file;
    half += ".new";
    std::ofstream stream(half, std::ios::binary);
    stream << formatPlayRecord(record);
    stream.close();
    std::error_code error;
    if (stream.fail()) {
        std::filesystem::remove(half, error);
        return false;
    }
    std::filesystem::rename(half, file, error);
    return !error;
}

}  // namespace dtvr
