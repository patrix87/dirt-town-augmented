// headset_frame.cpp - the headset's frames: waiting for each, where the eyes will be, and showing the pictures.
#include <algorithm>
#include <cmath>
#include <utility>
#include <windows.h>
#include "common/eye_angles.h"
#include "mod/log.h"
#include "xr/headset.h"

namespace dtvr::xr {
namespace {

constexpr double kMmPerM = 1000.0;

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

// The processor's clock, milliseconds.
double clockMs() {
    constexpr double kMsPerSecond = 1000.0;
    LARGE_INTEGER ticks{};
    LARGE_INTEGER ticksPerSecond{};
    QueryPerformanceCounter(&ticks);
    QueryPerformanceFrequency(&ticksPerSecond);
    return static_cast<double>(ticks.QuadPart) * kMsPerSecond / static_cast<double>(ticksPerSecond.QuadPart);
}

XrCompositionLayerQuad panelLayer(const Panel &panel, XrSpace space, const XrSwapchainSubImage &image) {
    const auto narrow = [](double value) {
        return static_cast<float>(value);
    };
    const Vector3 &center = panel.center;
    const Rotation &turn = panel.orientation;
    return {.type = XR_TYPE_COMPOSITION_LAYER_QUAD,
            .next = nullptr,
            .layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT,
            .space = space,
            .eyeVisibility = XR_EYE_VISIBILITY_BOTH,
            .subImage = image,
            .pose = {.orientation = {narrow(turn.x), narrow(turn.y), narrow(turn.z), narrow(turn.w)},
                     .position = {narrow(center.x), narrow(center.y), narrow(center.z)}},
            .size = {.width = narrow(panel.width), .height = narrow(panel.height)}};
}

}  // namespace

const EyeViews *Headset::beginFrame() {
    if (!std::exchange(waitedAhead_, false)) {
        handleEvents();
        if (!running_) {
            return nullptr;
        }
        if (!waitFrame()) {
            endAfterError();
            return nullptr;
        }
    }
    return inFrame_ && locateEyes() ? &views_ : nullptr;
}

// The same wait and begin as beginFrame()'s, a frame earlier; the eyes are located when the game draws. A frame the
// headset shows nothing of is ended at once, as there.
void Headset::waitAhead() {
    if (waitedAhead_) {
        return;
    }
    handleEvents();
    if (!running_) {
        return;
    }
    if (!waitFrame()) {
        endAfterError();
        return;
    }
    waitedAhead_ = true;
}

bool Headset::waitFrame() {
    XrFrameState timing{XR_TYPE_FRAME_STATE};
    if (!check(xrWaitFrame(session_.get(), nullptr, &timing), "xrWaitFrame") ||
        !check(xrBeginFrame(session_.get(), nullptr), "xrBeginFrame")) {
        return false;
    }
    inFrame_ = true;
    displayTime_ = timing.predictedDisplayTime;
    constexpr double kMsPerNs = 1e-6;
    const double before = periodMs_;
    periodMs_ = static_cast<double>(timing.predictedDisplayPeriod) * kMsPerNs;
    if (before == 0.0) {
        log::info("headset: it wants a frame every {:.2f} ms", periodMs_);  // once for each connection
    }
    if (timing.shouldRender == XR_FALSE) {
        endFrame(nullptr, {});  // the headset is not worn or shows something else
    } else {
        marks_.beginFrame();
    }
    return true;
}

// Where tracking is lost, the eyes stay where they were last: a world that stands still for a moment is better than
// none. The turn of the head is often still known then.
bool Headset::locateEyes() {
    const XrViewLocateInfo info{.type = XR_TYPE_VIEW_LOCATE_INFO,
                                .next = nullptr,
                                .viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                                .displayTime = displayTime_,
                                .space = room_.get()};
    XrViewState state{XR_TYPE_VIEW_STATE};
    std::uint32_t count = 0;
    std::array<XrView, 2> now{};
    now.fill({XR_TYPE_VIEW});
    if (!check(xrLocateViews(session_.get(), &info, &state, static_cast<std::uint32_t>(now.size()), &count, now.data()),
               "xrLocateViews") ||
        count != now.size()) {
        return false;
    }
    const bool turnKnown = (state.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) != 0;
    const bool placeKnown = (state.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT) != 0;
    if (turnKnown && (placeKnown || everLocated_)) {
        for (std::size_t i = 0; i < now.size(); i++) {
            if (!placeKnown) {
                now.at(i).pose.position = located_.at(i).pose.position;
            }
        }
        located_ = now;
    }
    views_ = {eyeView(located_[0]), eyeView(located_[1])};
    if (turnKnown && placeKnown && !std::exchange(everLocated_, true)) {
        describeEyes();
    }
    return everLocated_;
}

void Headset::endFrame(const EyeImages *images, std::span<const PanelImage> panels) {
    if (!inFrame_) {
        marks_.endFrame();  // a frame the headset did not show: its marks, while measuring
        return;
    }
    inFrame_ = false;
    panels = panels.first(std::min(panels.size(), kMostPanels));
    const double before = timed_ ? clockMs() : 0.0;
    const bool copied = copyPictures(images, panels);
    const double between = timed_ ? clockMs() : 0.0;
    // The frame is ended in any case: the runtime waits for it.
    const bool ended = copied ? endWithLayers(images != nullptr, panels) : endWithLayers(false, {});
    if (timed_) {
        endTimes_ = {.copies = between - before, .submit = clockMs() - between};
    }
    // After it: what the runtime puts on the game's queue for the frame is in the frame's time.
    marks_.endFrame();
    if (!copied || !ended) {
        endAfterError();
        return;
    }
    ran_ = true;
}

bool Headset::endWithLayers(bool eyes, std::span<const PanelImage> panels) {
    std::array<XrCompositionLayerProjectionView, 2> views{};
    for (std::size_t i = 0; i < views.size(); i++) {
        views.at(i) = {.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW,
                       .next = nullptr,
                       .pose = located_.at(i).pose,
                       .fov = located_.at(i).fov,
                       .subImage = eyes_.at(i).shown()};
    }
    const XrCompositionLayerProjection scene{.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION,
                                             .next = nullptr,
                                             .layerFlags = 0,
                                             .space = room_.get(),
                                             .viewCount = static_cast<std::uint32_t>(views.size()),
                                             .views = views.data()};
    std::array<XrCompositionLayerQuad, kMostPanels> quads{};
    std::array<const XrCompositionLayerBaseHeader *, kMostPanels + 1> layers{};
    std::uint32_t count = 0;
    if (eyes) {
        layers.at(count++) = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&scene);
    }
    for (std::size_t i = 0; i < panels.size(); i++) {
        if (panels[i].image == nullptr) {
            continue;
        }
        quads.at(i) = panelLayer(panels[i].panel, panels[i].onHead ? head_.get() : room_.get(), panels_.at(i).shown());
        layers.at(count++) = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&quads.at(i));
    }
    const XrFrameEndInfo end{.type = XR_TYPE_FRAME_END_INFO,
                             .next = nullptr,
                             .displayTime = displayTime_,
                             .environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
                             .layerCount = count,
                             .layers = layers.data()};
    return check(xrEndFrame(session_.get(), &end), "xrEndFrame");
}

bool Headset::copyPictures(const EyeImages *images, std::span<const PanelImage> panels) {
    std::array<Swapchain *, ImageCopier::kMostImages> swapchains{};
    std::array<ImageCopy, ImageCopier::kMostImages> copies{};
    std::size_t count = 0;
    // unchanged: the picture is the one the swapchain holds already, if it still fits: no copy.
    const auto acquire = [&](Swapchain &swapchain, ID3D12Resource *image, bool unchanged) {
        ImageCopy &copy = copies.at(count);
        copy.from = image;
        if (const D3D12_RESOURCE_DESC wanted = image->GetDesc(); !swapchain.fits(wanted)) {
            copier_.wait();  // the images it had may still be copied into
            if (!check(swapchain.create(session_.get(), wanted, formats_), "creating images for the headset")) {
                return false;
            }
        }
        if (unchanged && swapchain.holdsPicture()) {
            return true;
        }
        if (!check(swapchain.acquire(copy.into), "acquiring an image of the headset")) {
            return false;
        }
        swapchains.at(count++) = &swapchain;
        return true;
    };
    bool acquired = true;
    for (std::size_t i = 0; images != nullptr && i < images->size(); i++) {
        acquired = acquired && acquire(eyes_.at(i), images->at(i), false);
    }
    const std::size_t eyes = count;
    for (std::size_t i = 0; i < panels.size(); i++) {
        if (panels[i].image != nullptr) {
            acquired = acquired && acquire(panels_.at(i), panels[i].image, panels[i].unchanged);
        }
    }
    if (!acquired || count == 0) {
        return acquired;
    }
    if (eyes != 0) {
        copies.at(eyes - 1).then = GraphicsMark::eyesCopied;
    }
    if (count > eyes) {
        copies.at(count - 1).then = GraphicsMark::panelsCopied;
    }
    const HRESULT copied = copier_.copy(std::span(copies).first(count), marks_);
    if (FAILED(copied)) {
        log::info("headset: copying the pictures failed (0x{:08x})", static_cast<unsigned int>(copied));
        lastError_ = XR_ERROR_RUNTIME_FAILURE;  // no OpenXR call failed: as another error
    }
    bool released = true;
    for (Swapchain *swapchain : std::span(swapchains).first(count)) {
        released = check(swapchain->release(), "releasing an image of the headset") && released;
    }
    return SUCCEEDED(copied) && released;
}

// Once for each connection, for a player's report: how the displays are turned and how far each eye sees. Angled ones
// (Pimax, Valve Index) are where a fault of the picture shows first.
void Headset::describeEyes() const {
    const Rotation head = middleOf(views_[0].orientation, views_[1].orientation);
    log::info(
        "headset: the eyes face {:.1f} degrees apart, {:.1f} mm between them", angleBetweenEyes(views_[0], views_[1]),
        std::sqrt(dot(views_[1].position - views_[0].position, views_[1].position - views_[0].position)) * kMmPerM);
    for (std::size_t i = 0; i < views_.size(); i++) {
        const EyeAngles angles = eyeAngles(views_.at(i), head);
        log::info(
            "headset: the {} eye is turned {:+.1f} degrees across and {:+.1f} upright, and sees from {:.1f} to {:.1f} "
            "across and from {:.1f} to {:.1f} upright (positive: right, up)",
            i == 0 ? "left" : "right", angles.turnRight, angles.turnUp, angles.left, angles.right, angles.down,
            angles.up);
    }
}

}  // namespace dtvr::xr
