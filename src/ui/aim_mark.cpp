// aim_mark.cpp - the aim mark's picture on the graphics card, and its panel.
#include "ui/aim_mark.h"
#include <utility>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "ui/aim_mark_image.h"
#include "ui/panel_layout.h"
#include "ui/panel_picture.h"

namespace dtvr::ui {

void AimMark::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void AimMark::stop() {
    if (device_ != nullptr && picture_ != nullptr) {
        sdl_.SDL_ReleaseGPUTexture(device_, picture_);
    }
    picture_ = nullptr;
    device_ = nullptr;
}

// Once: the picture never changes.
bool AimMark::upload() {
    const AimMarkImage image = aimMarkImage();
    if (!sendPicture(sdl_, device_, picture_, image, kAimMarkPixels, kAimMarkPixels)) {
        failed_ = true;
        log::info("headset: no aim mark ({})", sdl_.SDL_GetError());
        return false;
    }
    fresh_ = true;
    return true;
}

xr::PanelImage AimMark::panel(bool shown, double eyeAside, bool rightEye) {
    if (!shown || device_ == nullptr || failed_ || (picture_ == nullptr && !upload())) {
        return {};
    }
    return {.image = textureResource(picture_),
            .panel = aimMarkPanel(eyeAside),
            .unchanged = !std::exchange(fresh_, false),
            .onHead = true,
            .eyes = rightEye ? xr::PanelEyes::right : xr::PanelEyes::left};
}

}  // namespace dtvr::ui
