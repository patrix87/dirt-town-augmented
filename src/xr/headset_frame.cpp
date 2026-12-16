// headset_frame.cpp - the headset's frames: in its rhythm, empty until the game is drawn for it, with the head's pose.
#include <windows.h>
#include "common/head_angles.h"
#include "mod/log.h"
#include "xr/headset.h"

namespace dtvr::xr {
namespace {

constexpr std::uint64_t kHeadLogEveryMs = 5000;

}  // namespace

void Headset::frame() {
    handleEvents();
    if (running_ && !showFrame()) {
        log::write("headset: stopped after an error; the game goes on, flat");
        stop();
    }
}

bool Headset::showFrame() {
    XrFrameState timing{XR_TYPE_FRAME_STATE};
    if (!check(xrWaitFrame(session_.get(), nullptr, &timing), "xrWaitFrame") ||
        !check(xrBeginFrame(session_.get(), nullptr), "xrBeginFrame")) {
        return false;
    }
    logHead(timing.predictedDisplayTime);
    const XrFrameEndInfo end{.type = XR_TYPE_FRAME_END_INFO,
                             .next = nullptr,
                             .displayTime = timing.predictedDisplayTime,
                             .environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
                             .layerCount = 0,
                             .layers = nullptr};
    return check(xrEndFrame(session_.get(), &end), "xrEndFrame");
}

void Headset::logHead(XrTime time) {
    const std::uint64_t now = GetTickCount64();
    if (now - headLoggedMs_ < kHeadLogEveryMs) {
        return;
    }
    headLoggedMs_ = now;
    XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};
    constexpr XrSpaceLocationFlags kTracked =
        XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
    if (!check(xrLocateSpace(head_.get(), room_.get(), time, &location), "xrLocateSpace")) {
        return;
    }
    if ((location.locationFlags & kTracked) != kTracked) {
        log::write("headset: the head is not tracked");
        return;
    }
    const XrQuaternionf &turn = location.pose.orientation;
    const XrVector3f &place = location.pose.position;
    const HeadAngles angles = headAngles(turn.x, turn.y, turn.z, turn.w);
    log::info("headset: head at {:.2f} {:.2f} {:.2f} m, yaw {:.0f}, pitch {:.0f}, roll {:.0f}", place.x, place.y,
              place.z, angles.yaw, angles.pitch, angles.roll);
}

}  // namespace dtvr::xr
