// vr_runtime.cpp - reading the name in an OpenXR runtime's manifest.
#include "launcher/vr_runtime.h"
#include <regex>
#include "common/text_file.h"
#include "common/utf8.h"

namespace dtvr::launcher {

std::optional<std::string> runtimeName(const std::filesystem::path &manifest) {
    const std::optional<std::string> text = readText(manifest);
    if (!text) {
        return std::nullopt;
    }
    // A manifest is JSON with one object, "runtime". Its name is optional; the file's name tells enough without it.
    static const std::regex name(R"re("name"\s*:\s*"([^"\\]+)")re");
    std::smatch found;
    return std::regex_search(*text, found, name) ? found[1].str() : utf8(manifest.stem());
}

bool isSteamVr(std::string_view runtime) {
    return runtime == "SteamVR" || runtime == "steamxr_win64";  // its manifest's name, or the file's without one
}

}  // namespace dtvr::launcher
