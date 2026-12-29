// graphics_loss.h - says in the log that the graphics card was lost (it hung, was reset or taken away), why, and how
// the game was played then. A game ends moments after such a loss, often within the frame, so the lines have to be
// written at once. Direct3D 12 sets every fence of a lost device to its highest value. A thread of its own sleeps until
// a fence of the mod's own has it, which costs the game's frames nothing and does not depend on which of the game's,
// the mod's or the VR software's calls fails first. A thread ready to run and ahead of the game's, rather than Windows'
// pool of threads (Microsoft's example), which may first have to make one while the game runs into its end. Threads:
// start(), stop() and playedWith() on the game's render thread, look() on any. The lock they share with the thread is
// held for a copy of a text or for writing the lines, never during a call that the graphics card can hold up.
#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>

namespace dtvr {

class GraphicsLoss {
  public:
    GraphicsLoss() = default;

    ~GraphicsLoss() {
        stop();
    }

    GraphicsLoss(const GraphicsLoss &) = delete;
    GraphicsLoss &operator=(const GraphicsLoss &) = delete;
    GraphicsLoss(GraphicsLoss &&) = delete;
    GraphicsLoss &operator=(GraphicsLoss &&) = delete;

    // Watches this queue's device until stop(). When Windows refuses what it takes, the log says so and only look()
    // tells of a loss.
    void start(ID3D12CommandQueue *queue);

    // Before the device goes: waits for the thread to end, and lets go of the device. Writes nothing. Not under
    // Windows' loader lock, which a thread needs to end.
    void stop();

    // How the game is played from now on, for the line about a loss: the mode, the pictures' size and the settings.
    void playedWith(std::string how);

    // For when a call of the game's just failed: if the device is lost, the log says so before this returns, whichever
    // thread writes it. Once for each device.
    void look();

  private:
    struct HandleCloser {
        void operator()(HANDLE handle) const {
            CloseHandle(handle);
        }
    };

    using Event = std::unique_ptr<std::remove_pointer_t<HANDLE>, HandleCloser>;

    HRESULT watch();
    void run();
    void tell(HRESULT reason);

    // Made before the thread and gone after it.
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;  // nothing ever signals it but the device's loss
    Event lost_;
    Event stopping_;
    std::thread thread_;

    std::mutex lock_;  // of the rest
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    std::string how_ = "for a moment only";
    bool told_ = false;
};

}  // namespace dtvr
