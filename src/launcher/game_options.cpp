// game_options.cpp - switching the game's bucket cameras off in its settings file.
#include "launcher/game_options.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <optional>
#include <string>
#include "common/text_file.h"

namespace dtvr::launcher {
namespace {

constexpr std::array<std::string_view, 3> kFollowing{"follow_bucket", "excavator_follow_bucket", "chase_follow_bucket"};
constexpr std::string_view kSettingsFile = "settings.machine.toml";

std::string_view trimmed(std::string_view text) {
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t\r") + 1 - first);
}

// The line, or that key with false when it follows the bucket.
std::string optionLine(std::string_view line) {
    const std::size_t equals = line.find('=');
    if (equals == std::string_view::npos || trimmed(line.substr(equals + 1)) != "true" ||
        std::ranges::find(kFollowing, trimmed(line.substr(0, equals))) == kFollowing.end()) {
        return std::string(line);
    }
    std::string changed = std::string(line.substr(0, equals)) + "= false";
    if (line.ends_with('\r')) {
        changed += '\r';
    }
    return changed;
}

}  // namespace

std::string withoutBucketFollowing(std::string_view text) {
    std::string result;
    result.reserve(text.size() + kFollowing.size());
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        result += optionLine(text.substr(0, end));
        if (end == std::string_view::npos) {
            break;
        }
        result += '\n';
        text.remove_prefix(end + 1);
    }
    return result;
}

bool stopBucketFollowing(const std::filesystem::path &gameData) {
    std::error_code error;
    bool written = true;
    for (const auto &account : std::filesystem::directory_iterator(gameData, error)) {
        const std::filesystem::path file = account.path() / kSettingsFile;
        const std::optional<std::string> text = readText(file);
        if (!text) {
            continue;  // not an account's folder, or no options saved yet
        }
        const std::string changed = withoutBucketFollowing(*text);
        if (changed != *text) {
            std::ofstream stream(file, std::ios::binary);  // replaces what was there
            stream << changed;
            stream.close();
            written = written && !stream.fail();
        }
    }
    return written;
}

}  // namespace dtvr::launcher
