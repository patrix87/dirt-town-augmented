// web_address.h - the web addresses the launcher asks: HTTPS, on GitHub's own hosts, and nothing else. Pure code.
#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace dtvr::launcher {

struct WebAddress {
    std::string host;  // in lower case
    std::string path;  // with its query, from the first slash
};

// The address, when it is an https one on GitHub: github.com, api.github.com, or a host under githubusercontent.com,
// where a release's files are. Nothing otherwise, also with a user's name or a port in it: every address is checked by
// it, those a server redirects to as well.
std::optional<WebAddress> gitHubAddress(std::string_view url);

}  // namespace dtvr::launcher
