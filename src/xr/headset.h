// headset.h - the headset: an OpenXR session on the game's Direct3D 12 queue.
// Everything here runs on the game's render thread. Any failure is logged once and ends the session; the game goes on,
// flat.
#pragma once
#include <cstdint>
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

class Headset {
  public:
    // Connects to the headset. False when there is none: no OpenXR runtime, no headset, or one on another graphics
    // card. Starting SteamVR can take several seconds.
    bool start(ID3D12CommandQueue *queue);

    // One frame for the headset. Waits for the headset's rhythm while it shows the game; does nothing otherwise.
    void frame();

    void stop();

  private:
    bool createInstance();
    bool findSystem();
    bool checkGraphicsCard(ID3D12Device *device);
    void logResolution();
    bool createSession(ID3D12Device *device, ID3D12CommandQueue *queue);
    bool createSpace(XrReferenceSpaceType type, SpaceHandle &space);
    void handleEvents();
    void handleState(XrSessionState sessionState);
    bool showFrame();
    void logHead(XrTime time);
    // Whether the call succeeded; logs it when it did not.
    bool check(XrResult result, const char *call) const;

    // In the order they are created; destroyed in reverse.
    InstanceHandle instance_;
    XrSystemId system_ = XR_NULL_SYSTEM_ID;
    SessionHandle session_;
    SpaceHandle room_;  // OpenXR's LOCAL space: origin at the head's starting place, metres, y up
    SpaceHandle head_;  // the VIEW space: between the eyes
    bool running_ = false;
    std::uint64_t headLoggedMs_ = 0;  // GetTickCount64
};

}  // namespace dtvr::xr
