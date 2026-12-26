// report.cpp - writing the report's text.
#include "launcher/report.h"
#include <algorithm>
#include <format>
#include "common/utf8.h"
#include "launcher/language_files.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::launcher {
namespace {

void replaceAll(std::string &text, std::string_view from, std::string_view into) {
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + into.size())) {
        text.replace(at, from.size(), into);
    }
}

std::string listed(const std::vector<std::string> &items) {
    std::string text = items.empty() ? "none" : items.front();
    for (std::size_t i = 1; i < items.size(); i++) {
        text += ", " + items[i];
    }
    return text;
}

std::string named(const VrRuntime &runtime) {
    return std::format("{} ({})", runtime.name, utf8(runtime.manifest));
}

// The VR software that will show the game, all there is to choose from, and what Windows says is the active one.
std::string vrLines(const VrSoftware &software, const std::string &activeManifest) {
    const VrRuntime *used = runtimeToUse(software);
    std::vector<std::string> installed;
    installed.reserve(software.installed.size());
    for (const VrRuntime &runtime : software.installed) {
        installed.push_back(named(runtime));
    }
    const std::string_view why =
        manifestForGame(software).empty() ? "Windows' default" : "in the place of Windows' default";
    std::string text = used == nullptr ? std::string("VR software: none found\n")
                                       : std::format("VR software: {}, {}\n", named(*used), why);
    text += std::format("VR software installed: {}\n", listed(installed));
    text += std::format("Active OpenXR runtime: {}{}\n", activeManifest.empty() ? "none" : activeManifest,
                        !activeManifest.empty() && !software.byDefault ? " (its file is missing)" : "");
    return text;
}

std::string orNone(const std::string &text) {
    return text.empty() ? "none" : text;
}

}  // namespace

std::string withoutFolder(std::string text, const std::filesystem::path &folder) {
    if (folder.empty()) {
        return text;
    }
    std::string backward = utf8(folder);
    std::ranges::replace(backward, '/', '\\');
    std::string forward = backward;
    std::ranges::replace(forward, '\\', '/');
    replaceAll(text, backward, "~");
    replaceAll(text, forward, "~");
    return text;
}

std::string reportText(const ReportFacts &facts) {
    const std::optional<SteamGame> &game = facts.status.game;
    std::string text = DTVR_PRODUCT_NAME " report\n\n";
    text += std::format("Mod: {}\n", facts.version);
    text += std::format("Game: {}\n", game ? std::format("build {} in {}", orNone(game->build), utf8(game->folder))
                                           : std::string("not found"));
    text += std::format("Windows: {}\n", orNone(facts.windows));
    text += std::format("Graphics cards: {}\n", listed(facts.graphicsCards));
    text += vrLines(facts.status.vr, facts.activeManifest);
    text += std::format("OpenXR layers: {}\n\n", listed(facts.vrLayers));
    for (const StatusLine &line : statusLines(facts.status, englishTexts())) {  // in English, for whoever helps
        text += std::format("[{}] {}\n", line.ready ? "ok" : "!!", line.text);
    }
    text += "\nLog of the last game:\n" + facts.log.value_or("none: the game was not started with the mod yet\n");
    return withoutFolder(std::move(text), facts.personalFolder);
}

}  // namespace dtvr::launcher
