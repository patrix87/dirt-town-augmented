// release_check.h - whether a newer version of the mod is out: GitHub's answer about the latest release, read, and the
// versions compared. Pure code; the request itself is in windows_web.h.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dtvr::launcher {

// The repository's latest release, as GitHub's API gives it. Until 1.0.0 the repository was patrix87/dirt-town-vr:
// GitHub answers the old address with a redirect (301) to the repository's new one, which windows_web.h follows on
// GitHub's own hosts, so launchers released before a rename still find updates.
constexpr std::string_view kLatestReleaseUrl =
    "https://api.github.com/repos/patrix87/dirt-town-augmented/releases/latest";

// What a download must be, to be run: as many bytes, with that SHA-256 (64 hexadecimal digits, in lower case).
struct ExpectedFile {
    std::uint64_t size = 0;
    std::string sha256;
};

struct Release {
    std::string version;  // "0.3.0", without the tag's "v": three numbers and nothing else
    std::string notes;    // in GitHub's Markdown, as written there
    // Its Windows installer; nothing when the release has none by the usual name, or GitHub gives no SHA-256 for it.
    std::optional<ExpectedFile> installer;
};

// The release in GitHub's answer (JSON). Nothing when it has none with a version for a tag.
std::optional<Release> parseLatestRelease(std::string_view json);

// A release's page, its installer's name, as .github/workflows/release.yml gives it, and where that is downloaded.
// Made here from the version alone: no address, name or path is ever taken from the answer.
std::string releasePage(std::string_view version);
std::string installerName(std::string_view version);
std::string installerUrl(std::string_view version);

// A version's three numbers; nothing when it is not X.Y.Z.
std::optional<std::array<int, 3>> versionNumbers(std::string_view version);

// Whether that release is newer than this one. Never for a local build (0.0.0), which would always be behind.
bool isNewer(std::string_view release, std::string_view running);

}  // namespace dtvr::launcher
