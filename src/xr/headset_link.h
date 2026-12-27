// headset_link.h - connects the headset once the player asks for VR, and connects it again while the game runs: puts
// what the connection's rules say (src/xr/connection_state.h) to work, with the finder on its own thread
// (src/xr/headset_finder.h) and the session (src/xr/headset.h). Everything here runs on the game's render thread. Until
// the player asks, nothing is done: no thread, no call of OpenXR.
#pragma once
#include <optional>
#include <string>
#include <utility>
#include <d3d12.h>
#include <wrl/client.h>
#include "xr/connection_state.h"
#include "xr/headset.h"
#include "xr/headset_finder.h"

namespace dtvr::xr {

class HeadsetLink {
  public:
    explicit HeadsetLink(Headset &headset) : headset_(headset) {}

    // The player asks for VR as the game starts: the attempt is over when this returns, as the game is still loading,
    // and starting the VR software can take several seconds. queue: the game's, which the session will draw with. now:
    // seconds, here and below.
    void askNow(ID3D12CommandQueue *queue, double now);

    // The player asks for VR while the game runs: whether an attempt began, on the finder's thread. Nothing while one
    // runs, or a headset is connected.
    bool ask(ID3D12CommandQueue *queue, double now);

    // The player leaves VR for the desktop: the session ends in the frames that follow, and none is opened until they
    // ask again. Nothing without a session, or while it is ending.
    void leave(double now);

    // Whether follow() has something to do. Once a frame while no headset is connected: a branch and an atomic load.
    bool hasNews() const {
        return headset_.hasEnded() || finder_.hasNews();
    }

    // At the start of a frame: what the finder answered, or why the session ended, and what follows from it. Opens the
    // session when a headset was found, a moment's wait.
    void follow(double now);

    // What the player is to be told, once.
    std::optional<Notice> takeNotice() {
        return std::exchange(notice_, std::nullopt);
    }

    // The VR software last asked, as it names itself; empty: none answered.
    std::string runtimeName() {
        return finder_.runtimeName();
    }

    // The game ends: the session closed, and the finder's thread joined.
    void stop();

  private:
    void carryOut(ConnectionState::Step step, double now);

    Headset &headset_;
    ConnectionState state_;
    HeadsetFinder finder_;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    std::optional<Notice> notice_;
};

}  // namespace dtvr::xr
