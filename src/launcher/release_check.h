// release_check.h - whether a newer version of the mod is out: GitHub's answer about the latest release, read, and the
// versions compared. Pure code; the request itself is in windows_web.h.
#pragma once
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace dtvr::launcher {

// The repository's latest release, as GitHub's API gives it. Until 1.0.0 the repository was patrix87/dirt-town-vr:
// GitHub answers the old address with a redirect (301) to the repository's new one, which WinHTTP follows by itself
// (its default policy follows every redirect but from HTTPS to HTTP), so launchers released before still find updates.
constexpr std::string_view kLatestReleaseHost = "api.github.com";
constexpr std::string_view kLatestReleasePath = "/repos/patrix87/dirt-town-augmented/releases/latest";

struct Release {
    std::string version;  // "0.3.0", without the tag's "v"
    std::string page;     // its page on GitHub, for the player to open
};

// The release in GitHub's answer (JSON): its tag and its page. Nothing when the answer does not have them.
std::optional<Release> parseLatestRelease(std::string_view json);

// A version's three numbers; nothing when it is not X.Y.Z.
std::optional<std::array<int, 3>> versionNumbers(std::string_view version);

// Whether that release is newer than this one. Never for a local build (0.0.0), which would always be behind.
bool isNewer(std::string_view release, std::string_view running);

}  // namespace dtvr::launcher
