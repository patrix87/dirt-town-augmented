// release_check.cpp - reading GitHub's answer about the latest release, and comparing versions.
#include "launcher/release_check.h"
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include "launcher/json.h"

namespace dtvr::launcher {
namespace {

constexpr std::string_view kReleases = "https://github.com/patrix87/dirt-town-augmented/releases";
constexpr std::uint64_t kLargestInstaller = std::uint64_t{512} << 20U;  // bytes; 1.0.0's has 32 MB

// The digits of "sha256:<64 hexadecimal digits>", in lower case; nothing for anything else.
std::optional<std::string> sha256Digits(std::string_view digest) {
    constexpr std::string_view kKind = "sha256:";
    constexpr std::size_t kDigits = 64;
    if (!digest.starts_with(kKind) || digest.size() != kKind.size() + kDigits) {
        return std::nullopt;
    }
    std::string digits(digest.substr(kKind.size()));
    for (char &digit : digits) {
        if (digit >= 'A' && digit <= 'F') {
            digit = static_cast<char>(digit - 'A' + 'a');
        }
    }
    return digits.find_first_not_of("0123456789abcdef") == std::string::npos ? std::optional(std::move(digits))
                                                                             : std::nullopt;
}

// What the release's list of files says of its installer.
std::optional<ExpectedFile> installerOf(const Json &release, std::string_view version) {
    const Json *const files = release.member("assets");
    if (files == nullptr || files->kind != Json::Kind::array) {
        return std::nullopt;
    }
    const std::string wanted = installerName(version);
    for (const Json &file : files->items) {
        const std::string *const name = file.stringMember("name");
        if (name == nullptr || *name != wanted) {
            continue;
        }
        const std::optional<std::uint64_t> size = file.wholeMember("size");
        const std::string *const digest = file.stringMember("digest");  // none for files from before mid-2025
        std::optional<std::string> sha256 = digest != nullptr ? sha256Digits(*digest) : std::nullopt;
        if (!size || *size == 0 || *size > kLargestInstaller || !sha256) {
            return std::nullopt;
        }
        return ExpectedFile{.size = *size, .sha256 = std::move(*sha256)};
    }
    return std::nullopt;
}

}  // namespace

std::optional<Release> parseLatestRelease(std::string_view json) {
    const std::optional<Json> answer = parseJson(json);
    if (!answer) {
        return std::nullopt;
    }
    const std::string *const tag = answer->stringMember("tag_name");
    if (tag == nullptr || !tag->starts_with('v')) {
        return std::nullopt;
    }
    const std::optional<std::array<int, 3>> numbers = versionNumbers(std::string_view(*tag).substr(1));
    if (!numbers) {
        return std::nullopt;
    }
    // Written from the numbers again, as addresses and a file's name are made from it: nothing else can be in it.
    const std::string version =
        std::to_string(numbers->at(0)) + "." + std::to_string(numbers->at(1)) + "." + std::to_string(numbers->at(2));
    const std::string *const notes = answer->stringMember("body");
    return Release{.version = version,
                   .notes = notes != nullptr ? *notes : std::string(),
                   .installer = installerOf(*answer, version)};
}

std::string releasePage(std::string_view version) {
    return std::string(kReleases) + "/tag/v" + std::string(version);
}

std::string installerName(std::string_view version) {
    return "dirt-town-augmented-setup-v" + std::string(version) + ".exe";
}

std::string installerUrl(std::string_view version) {
    return std::string(kReleases) + "/download/v" + std::string(version) + "/" + installerName(version);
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
