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
    if (!settle()) {
        return nullptr;
    }
    if (!std::exchange(waitedAhead_, false)) {
        handleEvents();
        if (!running_) {
            return nullptr;
        }
        if (!waitFrame(false)) {
            endAfterError();
            return nullptr;
        }
    }
    return inFrame_ && locateEyes() ? &views_ : nullptr;
}

// The same wait and begin as beginFrame()'s, a frame earlier; the eyes are located when the game draws. A frame the
// headset shows nothing of is ended at once, as there. The frame before may still be on its way to the headset: the
// wait does not depend on its end (OpenXR 1.0, xrWaitFrame), so a late frame, after which there is nothing to wait
// for, does not hold the game for xrEndFrame.
void Headset::waitAhead() {
    if (waitedAhead_) {
        return;
    }
    handleEvents();
    if (!running_) {
        return;
    }
    if (!waitFrame(true)) {
        endAfterError();
        return;
    }
    waitedAhead_ = session_ != nullptr;
}

// What the frames' thread was given since the last time is done, and went well: before every call but the wait for the
// next frame. False when it did not, and the session has ended. Nothing on its way: one branch.
bool Headset::settle() {
    if (!thread_.busy()) {
        return true;
    }
    const std::optional<FrameCalls> calls = thread_.finish();
    if (!calls) {
        letGo();
        end(Ending::instanceLost);
        return false;
    }
    if (!take(*calls)) {
        endAfterError();
        return false;
    }
    return true;
}

// What came of a frame's calls: whether none failed.
bool Headset::take(const FrameCalls &calls) {
    lead_ = calls.ended ? calls.leadMs : lead_;
    const bool ended = !calls.ended || check(*calls.ended, "xrEndFrame");
    ran_ = ran_ || (calls.ended && ended);
    return ended && (!calls.begun || check(*calls.begun, "xrBeginFrame"));
}

// ahead: at the end of the game's frame, whose handing over may go on beside the wait; the frame waited for is then
// begun after it, on the same thread.
bool Headset::waitFrame(bool ahead) {
    XrFrameState timing{XR_TYPE_FRAME_STATE};
    if (!check(xrWaitFrame(session_.get(), nullptr, &timing), "xrWaitFrame")) {
        return false;
    }
    if (ahead && thread_.started() && timing.shouldRender == XR_TRUE) {
        thread_.begin(session_.get());
    } else if (!settle() || !check(xrBeginFrame(session_.get(), nullptr), "xrBeginFrame")) {
        return false;
    }
    inFrame_ = true;
    displayTime_ = timing.predictedDisplayTime;
    constexpr double kMsPerNs = 1e-6;
    const double before = periodMs_;
    const bool corrected = period_.corrected();
    periodMs_ =
        period_.next(timing.predictedDisplayTime, static_cast<double>(timing.predictedDisplayPeriod) * kMsPerNs);
    if (before == 0.0) {
        log::info("headset: it wants a frame every {:.2f} ms", periodMs_);  // once for each connection
    }
    if (period_.corrected() != corrected) {
        log::info("headset: its frames are {:.2f} ms apart, and its software reports {:.2f} ms: {} is used", periodMs_,
                  period_.reportedMs(), corrected ? "what it reports" : "the time between them");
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
    endTimes_ = {.copies = 0.0, .submit = 0.0, .lead = std::exchange(lead_, std::nullopt)};
    if (!inFrame_) {
        marks_.endFrame();  // a frame the headset did not show: its marks, while measuring
        return;
    }
    if (!settle()) {
        return;  // nothing is on its way here: beginFrame() came before
    }
    inFrame_ = false;
    panels = panels.first(std::min(panels.size(), kMostPanels));
    const double before = timed_ ? clockMs() : 0.0;
    const bool copied = copyPictures(images, panels);
    const double between = timed_ ? clockMs() : 0.0;
    // The frame is ended in any case: the runtime waits for it.
    const FinishedFrame frame = copied ? finishedFrame(images != nullptr, panels) : finishedFrame(false, {});
    bool ended = true;
    double handedMs = 0.0;
    if (copied && images != nullptr && thread_.started()) {
        // Before it, as the marks are this thread's: what the runtime puts on the game's queue is in no frame's time.
        marks_.endFrame();
        const double start = timed_ ? clockMs() : 0.0;
        thread_.end(frame);
        handedMs = timed_ ? clockMs() - start : 0.0;
    } else {
        ended = take(endNow(frame, &xrEndFrame));
        handedMs = timed_ ? clockMs() - between : 0.0;
        // After it: what the runtime puts on the game's queue for the frame is in the frame's time.
        marks_.endFrame();
    }
    endTimes_.copies = between - before;
    endTimes_.submit = handedMs;
    if (!copied || !ended) {
        endAfterError();
    }
}

// The frame as the headset is to show it: the eyes' pictures, or none, and the panels that have one.
FinishedFrame Headset::finishedFrame(bool eyes, std::span<const PanelImage> panels) const {
    FinishedFrame frame{.session = session_.get(), .displayTime = displayTime_, .room = room_.get(), .hasEyes = eyes};
    for (std::size_t i = 0; i < frame.eyes.size(); i++) {
        frame.eyes.at(i) = {.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW,
                            .next = nullptr,
                            .pose = located_.at(i).pose,
                            .fov = located_.at(i).fov,
                            .subImage = eyes_.at(i).shown()};
    }
    for (std::size_t i = 0; i < panels.size(); i++) {
        if (panels[i].image != nullptr) {
            frame.panels.at(frame.panelCount++) =
                panelLayer(panels[i].panel, panels[i].onHead ? head_.get() : room_.get(), panels_.at(i).shown());
        }
    }
    if (timed_ && toTime_ != nullptr) {
        frame.instance = runtime_.instance.get();
        frame.toTime = toTime_;
    }
    return frame;
}

bool Headset::copyPictures(const EyeImages *images, std::span<const PanelImage> panels) {
    std::array<Swapchain *, ImageCopier::kMostImages> swapchains{};
    std::array<ImageCopy, ImageCopier::kMostImages> copies{};
    std::size_t count = 0;
    // unchanged: the picture is the one the swapchain holds already, if it still fits: no copy.
    const auto acquire = [&](Swapchain &swapchain, ID3D12Resource *image, bool unchanged, std::size_t place) {
        ImageCopy &copy = copies.at(count);
        copy.from = image;
        copy.place = place;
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
        acquired = acquired && acquire(eyes_.at(i), images->at(i), false, i);
    }
    const std::size_t eyes = count;
    for (std::size_t i = 0; i < panels.size(); i++) {
        if (panels[i].image != nullptr) {
            acquired = acquired && acquire(panels_.at(i), panels[i].image, panels[i].unchanged, eyes_.size() + i);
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
