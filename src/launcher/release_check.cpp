// release_check.cpp - reading GitHub's answer about the latest release, and comparing versions.
#include "launcher/release_check.h"
#include <array>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace dtvr::launcher {
namespace {

// The text of a string field of the JSON, without escapes (a tag and a web address have none): "name": "text".
std::optional<std::string> stringField(std::string_view json, std::string_view name) {
    const std::string key = "\"" + std::string(name) + "\"";
    const std::size_t place = json.find(key);
    if (place == std::string_view::npos) {
        return std::nullopt;
    }
    const std::size_t colon = json.find(':', place + key.size());
    const std::size_t open = colon == std::string_view::npos ? colon : json.find('"', colon);
    const std::size_t close = open == std::string_view::npos ? open : json.find('"', open + 1);
    if (close == std::string_view::npos ||
        json.substr(colon + 1, open - colon - 1).find_first_not_of(" \t\r\n") != std::string_view::npos) {
        return std::nullopt;
    }
    return std::string(json.substr(open + 1, close - open - 1));
}

}  // namespace

std::optional<Release> parseLatestRelease(std::string_view json) {
    const std::optional<std::string> tag = stringField(json, "tag_name");
    const std::optional<std::string> page = stringField(json, "html_url");
    if (!tag || !page || !page->starts_with("https://github.com/")) {
        return std::nullopt;
    }
    const std::string version = tag->starts_with('v') ? tag->substr(1) : *tag;
    if (!versionNumbers(version)) {
        return std::nullopt;
    }
    return Release{.version = version, .page = *page};
}

std::optional<std::array<int, 3>> versionNumbers(std::string_view version) {
    std::array<int, 3> numbers{};
    const char *next = version.data();
    const char *const end = version.data() + version.size();
    for (std::size_t i = 0; i < numbers.size(); i++) {
        const auto [after, error] = std::from_chars(next, end, numbers.at(i));
        if (error != std::errc() || numbers.at(i) < 0) {
            return std::nullopt;
        }
        const bool last = i + 1 == numbers.size();
        if (last ? after != end : after == end || *after != '.') {
            return std::nullopt;
        }
        next = last ? after : after + 1;
    }
    return numbers;
}

bool isNewer(std::string_view release, std::string_view running) {
    const auto newer = versionNumbers(release);
    const auto current = versionNumbers(running);
    constexpr std::array<int, 3> kLocalBuild{0, 0, 0};
    return newer && current && *current != kLocalBuild && *newer > *current;
}

}  // namespace dtvr::launcher
