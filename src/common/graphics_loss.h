// graphics_loss.h - the log's words for a lost graphics card: why it was lost, and the settings that change what it is
// given. Pure code, for the mod (src/mod/graphics_loss.h) and the tests.
#pragma once
#include <array>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "common/live_settings.h"
#include "common/play_mode.h"
#include "common/settings.h"

namespace dtvr {

// A result of ID3D12Device::GetDeviceRemovedReason: Windows' name for it (winerror.h, whose numbers they are), and what
// it means to who reads the log.
struct LossReason {
    std::uint32_t code = 0;
    std::string_view name;
    std::string_view words;
};

constexpr std::array<LossReason, 5> kLossReasons{{
    {.code = 0x887A0006,
     .name = "DXGI_ERROR_DEVICE_HUNG",
     .words = "it did not finish the work it was given (it hung), and Windows reset it"},
    {.code = 0x887A0005,
     .name = "DXGI_ERROR_DEVICE_REMOVED",
     .words = "it was taken away: its driver was updated or stopped, or the card was disconnected"},
    {.code = 0x887A0007,
     .name = "DXGI_ERROR_DEVICE_RESET",
     .words = "it was reset, after a faulty command of this game or of another program"},
    {.code = 0x887A0020, .name = "DXGI_ERROR_DRIVER_INTERNAL_ERROR", .words = "its driver failed"},
    {.code = 0x887A0001,
     .name = "DXGI_ERROR_INVALID_CALL",
     .words = "it was given a call that is not valid, by the game, the mod or the VR software"},
}};

// "it did not ... (DXGI_ERROR_DEVICE_HUNG, 0x887A0006)"; a code of another meaning as its number only.
inline std::string lossReasonText(std::uint32_t code) {
    for (const LossReason &reason : kLossReasons) {
        if (reason.code == code) {
            return std::format("{} ({}, 0x{:08X})", reason.words, reason.name, code);
        }
    }
    return std::format("the reason has no words here (0x{:08X})", code);
}

// The settings that change what the graphics card is given: how many queues, passes and pixels, and what makes them.
// By their names in the settings file; of those kept for each mode, the names without the mode's ending.
constexpr std::array<std::string_view, 3> kModeGraphicsSettings{
    settings_text::kSmoothing, settings_text::kSharperShadows, settings_text::kMirrorView};
constexpr std::array<std::string_view, 12> kGraphicsSettings{
    settings_text::kResolution,      settings_text::kEyeDrawing,     settings_text::kOwnHeadsetQueue,
    settings_text::kImprovedMirrors, settings_text::kMonitorView,    settings_text::kStreamerSmoothing,
    settings_text::kLensMask,        settings_text::kAnisotropic,    settings_text::kPerformanceView,
    settings_text::kWaitAtFrameEnd,  settings_text::kFrameRateLimit, settings_text::kDebug};

// Those settings as the settings file has them, "smoothing_vr = taa, sharper_shadows_vr = on, ...": of those kept for
// each mode, the ones of the mode played.
inline std::string graphicsSettingsText(const Settings &settings, PlayMode mode) {
    std::vector<std::string> names;
    names.reserve(kModeGraphicsSettings.size() + kGraphicsSettings.size());
    for (const std::string_view name : kModeGraphicsSettings) {
        names.push_back(std::string(name) + std::string(settings_text::kModeEnds.at(static_cast<std::size_t>(mode))));
    }
    names.insert(names.end(), kGraphicsSettings.begin(), kGraphicsSettings.end());
    const std::map<std::string, std::string> lines = settingsLines(settings);
    std::string text;
    for (const std::string &name : names) {
        if (const auto line = lines.find(name); line != lines.end()) {
            text += (text.empty() ? "" : ", ") + line->second;
        }
    }
    return text;
}

}  // namespace dtvr
