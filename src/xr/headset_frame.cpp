// headset_frame.cpp - the headset's frames: waiting for each, where the eyes will be, and showing their pictures.
#include <cmath>
#include <windows.h>
#include "mod/log.h"
#include "xr/headset.h"

namespace dtvr::xr {
namespace {

constexpr std::uint64_t kCountEveryMs = 10000;

EyeView eyeView(const XrView &view) {
    const XrVector3f &position = view.pose.position;
    const XrQuaternionf &turn = view.pose.orientation;
    return {.position = {position.x, position.y, position.z},
            .orientation = {turn.x, turn.y, turn.z, turn.w},
            .left = std::tan(view.fov.angleLeft),
            .right = std::tan(view.fov.angleRight),
            .up = std::tan(view.fov.angleUp),
            .down = std::tan(view.fov.angleDown)};
}

}  // namespace

const EyeViews *Headset::beginFrame() {
    handleEvents();
    if (!running_) {
        return nullptr;
    }
    if (!waitFrame()) {
        stopAfterError();
        return nullptr;
    }
    return inFrame_ && locateEyes() ? &views_ : nullptr;
}

bool Headset::waitFrame() {
    XrFrameState timing{XR_TYPE_FRAME_STATE};
    if (!check(xrWaitFrame(session_.get(), nullptr, &timing), "xrWaitFrame") ||
        !check(xrBeginFrame(session_.get(), nullptr), "xrBeginFrame")) {
        return false;
    }
    inFrame_ = true;
    displayTime_ = timing.predictedDisplayTime;
    if (timing.shouldRender == XR_FALSE) {
        endFrame(nullptr);  // the headset is not worn or shows something else
    }
    return true;
}

bool Headset::locateEyes() {
    constexpr XrViewStateFlags kTracked = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
    const XrViewLocateInfo info{.type = XR_TYPE_VIEW_LOCATE_INFO,
                                .next = nullptr,
                                .viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                                .displayTime = displayTime_,
                                .space = room_.get()};
    XrViewState state{XR_TYPE_VIEW_STATE};
    std::uint32_t count = 0;
    located_.fill({XR_TYPE_VIEW});
    if (!check(xrLocateViews(session_.get(), &info, &state, static_cast<std::uint32_t>(located_.size()), &count,
                             located_.data()),
               "xrLocateViews") ||
        count != located_.size() || (state.viewStateFlags & kTracked) != kTracked) {
        return false;
    }
    views_ = {eyeView(located_[0]), eyeView(located_[1])};
    return true;
}

void Headset::endFrame(const EyeImages *images) {
    if (!inFrame_) {
        return;
    }
    inFrame_ = false;
    const bool picture = images != nullptr && showImages(*images);
    std::array<XrCompositionLayerProjectionView, 2> eyes{};
    for (std::size_t i = 0; i < eyes.size(); i++) {
        eyes.at(i) = {.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW,
                      .next = nullptr,
                      .pose = located_.at(i).pose,
                      .fov = located_.at(i).fov,
                      .subImage = eyes_.at(i).shown()};
    }
    const XrCompositionLayerProjection layer{.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION,
                                             .next = nullptr,
                                             .layerFlags = 0,
                                             .space = room_.get(),
                                             .viewCount = static_cast<std::uint32_t>(eyes.size()),
                                             .views = eyes.data()};
    const auto *const layers = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&layer);
    const XrFrameEndInfo end{.type = XR_TYPE_FRAME_END_INFO,
                             .next = nullptr,
                             .displayTime = displayTime_,
                             .environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
                             .layerCount = picture ? 1U : 0U,
                             .layers = picture ? &layers : nullptr};
    if (!check(xrEndFrame(session_.get(), &end), "xrEndFrame")) {
        stopAfterError();
        return;
    }
    countFrame(picture);
}

bool Headset::showImages(const EyeImages &images) {
    std::array<ImageCopy, 2> copies{};
    for (std::size_t i = 0; i < images.size(); i++) {
        copies.at(i).from = images.at(i);
        if (!check(eyes_.at(i).fit(session_.get(), images.at(i)->GetDesc()), "creating the eye's images") ||
            !check(eyes_.at(i).acquire(copies.at(i).into), "acquiring the eye's image")) {
            return false;
        }
    }
    const HRESULT copied = copier_.copy(copies);
    if (FAILED(copied)) {
        log::info("headset: copying the eyes' pictures failed (0x{:08x})", static_cast<unsigned int>(copied));
    }
    bool released = true;
    for (EyeSwapchain &eye : eyes_) {
        released = check(eye.release(), "releasing the eye's image") && released;
    }
    return SUCCEEDED(copied) && released;
}

void Headset::countFrame(bool picture) {
    const std::uint64_t now = GetTickCount64();
    frames_++;
    pictures_ += picture ? 1U : 0U;
    if (now - countedSinceMs_ < kCountEveryMs) {
        return;
    }
    if (countedSinceMs_ != 0) {
        constexpr double kMsPerSecond = 1000.0;
        log::info("headset: {:.0f} frames per second, {} of {} with the game's picture",
                  frames_ * kMsPerSecond / static_cast<double>(now - countedSinceMs_), pictures_, frames_);
    }
    countedSinceMs_ = now;
    frames_ = 0;
    pictures_ = 0;
}

void Headset::stopAfterError() {
    log::write("headset: stopped after an error; the game goes on, flat");
    stop();
}

}  // namespace dtvr::xr
