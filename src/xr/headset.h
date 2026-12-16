// headset.h - the headset: an OpenXR session on the game's Direct3D 12 queue.
// Everything here runs on the game's render thread. Any failure is logged once and ends the session; the game goes on,
// flat.
#pragma once
#include <array>
#include <cstdint>
#include "common/eye_view.h"
#include "xr/eye_swapchain.h"
#include "xr/image_copier.h"
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

struct ImageSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

using EyeViews = std::array<EyeView, 2>;  // left, right

// The picture of each eye, all the same size, in the ALL_SHADER_RESOURCE state; drawn by work already on the queue.
using EyeImages = std::array<ID3D12Resource *, 2>;

class Headset {
  public:
    // Connects to the headset. False when there is none: no OpenXR runtime, no headset, or one on another graphics
    // card. Starting SteamVR can take several seconds.
    bool start(ID3D12CommandQueue *queue);

    // The size each eye should be drawn at: the runtime's, with its own resolution setting in it.
    ImageSize eyeSize() const {
        return eyeSize_;
    }

    // Whether the headset shows the game now.
    bool running() const {
        return running_;
    }

    // Begins a frame, in the headset's rhythm: waits until it is time to draw. Where the eyes will be when it is shown;
    // nullptr when no picture is wanted now. Valid until the next frame.
    const EyeViews *beginFrame();

    // Whether a frame was begun and not ended.
    bool inFrame() const {
        return inFrame_;
    }

    // Ends it, with the eyes' pictures, or with none (nullptr).
    void endFrame(const EyeImages *images);

    // Waits until the graphics card no longer reads pictures given to endFrame.
    void finishCopies() const {
        copier_.wait();
    }

    void stop();

  private:
    bool createInstance();
    bool findSystem();
    bool checkGraphicsCard(ID3D12Device *device);
    bool findEyeSize();
    bool createSession(ID3D12Device *device, ID3D12CommandQueue *queue);
    bool startCopier(ID3D12Device *device, ID3D12CommandQueue *queue);
    bool createSpace(XrReferenceSpaceType type, SpaceHandle &space);
    void handleEvents();
    void handleState(XrSessionState sessionState);
    bool waitFrame();
    bool locateEyes();
    bool showImages(const EyeImages &images);
    void countFrame(bool picture);
    void stopAfterError();
    // Whether the call succeeded; logs it when it did not.
    bool check(XrResult result, const char *call) const;

    // In the order they are created; destroyed in reverse.
    InstanceHandle instance_;
    XrSystemId system_ = XR_NULL_SYSTEM_ID;
    SessionHandle session_;
    SpaceHandle room_;  // OpenXR's LOCAL space: origin at the head's starting place, metres, y up
    ImageSize eyeSize_;
    ImageCopier copier_;
    std::array<EyeSwapchain, 2> eyes_;
    bool running_ = false;

    bool inFrame_ = false;
    XrTime displayTime_ = 0;
    std::array<XrView, 2> located_{};  // as OpenXR gave them
    EyeViews views_{};

    // For the frame rate in the log.
    std::uint64_t countedSinceMs_ = 0;  // GetTickCount64
    std::uint32_t frames_ = 0;
    std::uint32_t pictures_ = 0;
};

}  // namespace dtvr::xr
