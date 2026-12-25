// steamvr_settings.h - what the recommendations need of SteamVR's own settings, from the text of the file Steam keeps
// them in (config/steamvr.vrsettings, JSON): the render resolution and the headset's refresh rate the player chose
// there, and which headset it is. Only ever read. Pure code, for the mod, the launcher and the tests.
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace dtvr {

constexpr const char *kDirtTownAppId = "5275590";  // Dirt Town on Steam (appmanifest_5275590.acf)

struct SteamVrSettings {
    // Percent of the pixels the headset asks for at 100 %, the player's for all games times their own for Dirt Town;
    // 0: not known, or SteamVR chooses it.
    int renderScale = 0;
    int refreshHz = 0;        // 0: not set, the headset's own
    bool valveIndex = false;  // the headset SteamVR saw last

    bool operator==(const SteamVrSettings &) const = default;
};

namespace steamvr {

// The single values of a JSON text of objects, by their path, such as "steamvr/refresh". Lists are passed over.
class JsonValues {
  public:
    using Values = std::map<std::string, std::string, std::less<>>;

    // Nothing when the text is not whole and right.
    static std::optional<Values> read(std::string_view text) {
        JsonValues reader(text);
        const bool right = reader.value("", 0);
        reader.skipBlank();
        return right && reader.at_ == text.size() ? std::optional(std::move(reader.values_)) : std::nullopt;
    }

  private:
    static constexpr int kDeepest = 16;  // SteamVR's file has two levels

    explicit JsonValues(std::string_view text) : text_(text) {}

    void skipBlank() {
        while (at_ < text_.size() &&
               (text_[at_] == ' ' || text_[at_] == '\t' || text_[at_] == '\r' || text_[at_] == '\n')) {
            at_++;
        }
    }

    // Passes this letter, after any blanks. Whether it was there.
    bool take(char letter) {
        skipBlank();
        if (at_ >= text_.size() || text_[at_] != letter) {
            return false;
        }
        at_++;
        return true;
    }

    // The words between two quotes; an escaped letter stands for itself, which is right for the names looked for.
    std::optional<std::string> quoted() {
        std::string words;
        if (!take('"')) {
            return std::nullopt;
        }
        for (; at_ < text_.size(); at_++) {
            if (text_[at_] == '"') {
                at_++;
                return words;
            }
            if (text_[at_] == '\\') {
                at_++;  // the letter after it, as it is
            }
            if (at_ >= text_.size()) {
                break;
            }
            words += text_[at_];
        }
        return std::nullopt;
    }

    // NOLINTNEXTLINE(misc-no-recursion): as deep as kDeepest
    bool value(const std::string &path, int depth) {
        skipBlank();
        if (at_ >= text_.size() || depth > kDeepest) {
            return false;
        }
        if (text_[at_] == '{' || text_[at_] == '[') {
            return block(path, depth);
        }
        if (text_[at_] == '"') {
            std::optional<std::string> words = quoted();
            if (words) {
                values_.insert_or_assign(path, std::move(*words));
            }
            return words.has_value();
        }
        const std::size_t end = std::min(text_.find_first_of(",]} \t\r\n", at_), text_.size());
        const std::string_view word = text_.substr(at_, end - at_);
        at_ = end;
        values_.insert_or_assign(path, std::string(word));
        return !word.empty();
    }

    // NOLINTNEXTLINE(misc-no-recursion): as deep as kDeepest
    bool block(const std::string &path, int depth) {
        const bool isList = text_[at_] == '[';
        const char close = isList ? ']' : '}';
        at_++;
        if (take(close)) {
            return true;
        }
        do {
            std::string name;
            if (!isList) {
                std::optional<std::string> key = quoted();
                if (!key || !take(':')) {
                    return false;
                }
                name = path.empty() ? std::move(*key) : path + "/" + *key;
            }
            if (!value(isList ? path + "/[]" : name, depth + 1)) {
                return false;
            }
        } while (take(','));
        return take(close);
    }

    std::string_view text_;
    std::size_t at_ = 0;
    Values values_;
};

// A number in these bounds; nothing when it is missing or something else.
inline std::optional<double> number(const JsonValues::Values &values, std::string_view path, double least,
                                    double most) {
    const auto found = values.find(path);
    if (found == values.end()) {
        return std::nullopt;
    }
    const std::string &text = found->second;
    double value = 0.0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    const bool right = error == std::errc() && end == text.data() + text.size() && value >= least && value <= most;
    return right ? std::optional(value) : std::nullopt;
}

}  // namespace steamvr

// What is missing, damaged or out of its bounds is not known.
inline SteamVrSettings parseSteamVrSettings(std::string_view text) {
    constexpr double kLeastScale = 0.1;  // SteamVR's slider goes from 20 to 500 %
    constexpr double kMostScale = 10.0;
    constexpr double kLeastHz = 30.0;
    constexpr double kMostHz = 1000.0;
    constexpr double kPercent = 100.0;
    const auto values = steamvr::JsonValues::read(text);
    if (!values) {
        return {};
    }
    SteamVrSettings settings;
    const auto holds = [&values](std::string_view path, std::string_view wanted) {
        const auto found = values->find(path);
        return found != values->end() && found->second == wanted;
    };
    // SteamVR's scale is of the pixels, not of a side: 1.5 is 150 % in its settings.
    const auto all = steamvr::number(*values, "steamvr/supersampleScale", kLeastScale, kMostScale);
    const auto own = steamvr::number(*values, std::string("steam.app.") + kDirtTownAppId + "/resolutionScale",
                                     kLeastScale * kPercent, kMostScale * kPercent);
    if (all && holds("steamvr/supersampleManualOverride", "true")) {
        settings.renderScale = static_cast<int>(std::lround(*all * own.value_or(kPercent)));
    }
    if (const auto rate = steamvr::number(*values, "steamvr/preferredRefreshRate", kLeastHz, kMostHz)) {
        settings.refreshHz = static_cast<int>(std::lround(*rate));
    }
    settings.valveIndex = holds("LastKnown/HMDManufacturer", "Valve") && holds("LastKnown/HMDModel", "Index");
    return settings;
}

}  // namespace dtvr
