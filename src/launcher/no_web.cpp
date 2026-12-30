// no_web.cpp - no HTTPS at all, in place of windows_web.cpp, for the build that must not go online (Nexus Mods).
#include "launcher/windows_web.h"

namespace dtvr::launcher {

// Every request fails as it does without a network, so the launcher finds no newer release and offers no download.
bool httpsGet(std::string_view /*url*/, int /*patienceMs*/,
              const std::function<bool(std::span<const char>)> & /*take*/) {
    return false;
}

std::optional<std::string> httpsText(std::string_view /*url*/) {
    return std::nullopt;
}

}  // namespace dtvr::launcher
