// web_address.cpp - taking a web address apart, and refusing those that are not GitHub's.
#include "launcher/web_address.h"
#include <algorithm>
#include <cstddef>

namespace dtvr::launcher {
namespace {

// GitHub's hosts for files have changed before (objects., then release-assets.githubusercontent.com): the whole domain
// is GitHub's, and what is downloaded is checked by its SHA-256 besides.
bool isGitHub(std::string_view host) {
    return host == "github.com" || host == "api.github.com" || host.ends_with(".githubusercontent.com");
}

}  // namespace

std::optional<WebAddress> gitHubAddress(std::string_view url) {
    constexpr std::string_view kScheme = "https://";
    if (!url.starts_with(kScheme)) {
        return std::nullopt;
    }
    url.remove_prefix(kScheme.size());
    const std::size_t slash = url.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }
    std::string host(url.substr(0, slash));
    std::ranges::transform(host, host.begin(), [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    });
    // Letters, digits, dots and dashes only: so no "github.com@elsewhere", no port, no query before the slash.
    if (host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != std::string::npos || !isGitHub(host)) {
        return std::nullopt;
    }
    const std::string_view path = url.substr(slash);
    const bool plain = std::ranges::all_of(path, [](char letter) { return letter > ' ' && letter <= '~'; });
    return plain ? std::optional(WebAddress{.host = host, .path = std::string(path)}) : std::nullopt;
}

}  // namespace dtvr::launcher
