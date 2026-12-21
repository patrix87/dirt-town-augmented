// headset_message.cpp - the message's picture on the graphics card, and its panel.
#include "ui/headset_message.h"
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "ui/message_image.h"
#include "ui/panel_layout.h"
#include "ui/panel_picture.h"

namespace dtvr::ui {
namespace {

constexpr double kShownFor = 2.0;  // seconds: read at a glance, gone before it is in the way

}  // namespace

void HeadsetMessage::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void HeadsetMessage::stop() {
    if (device_ != nullptr && picture_ != nullptr) {
        sdl_.SDL_ReleaseGPUTexture(device_, picture_);
    }
    picture_ = nullptr;
    device_ = nullptr;
    until_ = 0.0;
}

void HeadsetMessage::show(std::string_view text, double now) {
    if (device_ == nullptr || failed_) {
        return;
    }
    if (!upload(text)) {
        failed_ = true;
        log::info("headset: no messages in the headset ({})", sdl_.SDL_GetError());
        return;
    }
    until_ = now + kShownFor;
    fresh_ = true;
}

bool HeadsetMessage::upload(std::string_view text) {
    const std::optional<std::vector<std::uint8_t>> pixels = messageImage(text);
    return pixels && sendPicture(sdl_, device_, picture_, *pixels, kMessageWidth, kMessageHeight);
}

xr::PanelImage HeadsetMessage::panel(double now) {
    if (picture_ == nullptr || now >= until_) {
        return {};
    }
    return {.image = textureResource(picture_),
            .panel = messagePanel(static_cast<double>(kMessageWidth) / kMessageHeight),
            .unchanged = !std::exchange(fresh_, false),
            .onHead = true,
            .eyes = xr::PanelEyes::both};
}

}  // namespace dtvr::ui
