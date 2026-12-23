// upscalers.h - NVIDIA's DLSS and AMD's FSR on a PC: the files of theirs beside the mod, and whether the PC's graphics
// cards can run them, for the launcher's list of choices. Pure code: the cards are read elsewhere
// (src/launcher/windows_system.h), the mod loads the files (src/stereo/dlss.cpp, src/stereo/fsr.cpp).
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include "common/settings.h"
#include "common/texts.h"

namespace dtvr {

// Beside the mod: NVIDIA's DLSS, which its NGX library runs, and AMD's FSR, its loader and its upscaler.
constexpr std::string_view kDlssFile = "nvngx_dlss.dll";
constexpr std::string_view kFsrLoaderFile = "amd_fidelityfx_loader_dx12.dll";
constexpr std::string_view kFsrUpscalerFile = "amd_fidelityfx_upscaler_dx12.dll";

// PCI vendor IDs, as DXGI tells them.
constexpr std::uint32_t kNvidiaVendor = 0x10DE;
constexpr std::uint32_t kMicrosoftVendor = 0x1414;  // Windows' software graphics card (WARP, the Basic Render Driver)

// A graphics card as Windows lists it.
struct GraphicsAdapter {
    std::uint32_t vendor = 0;
    std::string name;       // such as "NVIDIA GeForce RTX 4090"
    bool software = false;  // drawn by the processor
};

// Why DLAA and DLSS, and why AMD FSR, cannot run on this PC: the launcher's words for it, or nothing when they can.
struct UpscalerSupport {
    std::optional<Text> dlss;
    std::optional<Text> fsr;
};

// From the PC's graphics cards, and whether the mod's files for each are there. DLSS needs an NVIDIA card with tensor
// cores, which NVIDIA names RTX (GeForce RTX, Quadro RTX, TITAN RTX, NVIDIA RTX A...; a GTX has none); whether its
// driver is recent enough only NVIDIA's library tells, in the game, and the mod's log says so. AMD's library runs
// FSR 4 or FSR 3.1 on any card that draws games, not on Windows' software one.
inline UpscalerSupport upscalerSupport(std::span<const GraphicsAdapter> adapters, bool dlssFiles, bool fsrFiles) {
    bool hardware = false;
    bool rtx = false;
    for (const GraphicsAdapter &adapter : adapters) {
        const bool drawsGames = !adapter.software && adapter.vendor != kMicrosoftVendor;
        hardware = hardware || drawsGames;
        rtx = rtx || (drawsGames && adapter.vendor == kNvidiaVendor && adapter.name.find("RTX") != std::string::npos);
    }
    const auto why = [](bool card, Text noCard, bool files) -> std::optional<Text> {
        if (!card) {
            return noCard;
        }
        return files ? std::nullopt : std::optional(Text::smoothFilesMissing);
    };
    return {.dlss = why(rtx, Text::smoothNeedsRtx, dlssFiles), .fsr = why(hardware, Text::smoothNeedsCard, fsrFiles)};
}

// Why this choice cannot run here; nothing when it can, or while that is not known (support: nothing yet).
constexpr std::optional<Text> whyNotHere(Smoothing choice, const std::optional<UpscalerSupport> &support) {
    if (!support) {
        return std::nullopt;
    }
    if (choice == Smoothing::dlaa || isDlss(choice)) {
        return support->dlss;
    }
    return isFsr(choice) ? support->fsr : std::nullopt;
}

}  // namespace dtvr
