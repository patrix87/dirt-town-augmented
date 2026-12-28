// graphics_loss_test.cpp - the log's words for a lost graphics card (src/common/graphics_loss.h).
#include "test.h"
#include <map>
#include <string>
#include <string_view>
#include "common/graphics_loss.h"

using dtvr::PlayMode;

namespace {

bool has(const std::string &text, std::string_view part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST(aLossIsToldInWordsAndByItsNumber) {
    constexpr std::uint32_t kHung = 0x887A0006;
    constexpr std::uint32_t kOutOfMemory = 0x8007000E;
    CHECK(dtvr::lossReasonText(kHung) == "it did not finish the work it was given (it hung), and Windows reset it "
                                         "(DXGI_ERROR_DEVICE_HUNG, 0x887A0006)");
    for (const dtvr::LossReason &reason : dtvr::kLossReasons) {
        CHECK(has(dtvr::lossReasonText(reason.code), reason.words));
        CHECK(has(dtvr::lossReasonText(reason.code), reason.name));
    }
    CHECK(dtvr::lossReasonText(kOutOfMemory) == "the reason has no words here (0x8007000E)");
}

// A setting renamed in the file would leave the line without a word: every name is one of the file's.
TEST(theLossSettingsAreAllInTheSettingsFile) {
    const std::map<std::string, std::string> lines = dtvr::settingsLines(dtvr::Settings{});
    for (const std::string_view name : dtvr::kGraphicsSettings) {
        CHECK(lines.contains(std::string(name)));
    }
    for (const std::string_view name : dtvr::kModeGraphicsSettings) {
        for (const std::string_view end : dtvr::settings_text::kModeEnds) {
            CHECK(lines.contains(std::string(name) + std::string(end)));
        }
    }
}

TEST(theLossSettingsAreThoseOfTheModePlayed) {
    dtvr::Settings settings;
    settings.modes[PlayMode::vr].smoothing = dtvr::Smoothing::dlssQuality;
    settings.modes[PlayMode::desktop].smoothing = dtvr::Smoothing::smaa;
    settings.eyeDrawing = dtvr::EyeDrawing::sameCamera;
    settings.ownHeadsetQueue = false;
    settings.vrSoftware = "C:/Users/someone/runtime.json";
    const std::string inVr = dtvr::graphicsSettingsText(settings, PlayMode::vr);
    const std::string flat = dtvr::graphicsSettingsText(settings, PlayMode::desktop);
    CHECK(inVr.starts_with("smoothing_vr = dlss_quality, sharper_shadows_vr = off, "));
    CHECK(has(inVr, ", eye_drawing = same_camera, own_headset_queue = off, "));
    CHECK(flat.starts_with("smoothing_desktop = smaa, "));
    CHECK(!has(inVr, "_desktop") && !has(flat, "_vr"));
    CHECK(!has(inVr, "someone") && !has(flat, "someone"));  // no path of the player's
}
