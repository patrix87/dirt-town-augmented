// graphics_loss.cpp - the thread that sleeps until the graphics card is lost, and the lines it writes.
#include "mod/graphics_loss.h"
#include <array>
#include <cstdint>
#include <system_error>
#include <utility>
#include "common/graphics_loss.h"
#include "mod/log.h"

namespace dtvr {

void GraphicsLoss::start(ID3D12CommandQueue *queue) {
    stop();
    {
        const std::scoped_lock guard(lock_);
        told_ = false;
        if (FAILED(queue->GetDevice(IID_PPV_ARGS(&device_)))) {
            device_.Reset();
        }
    }
    if (const HRESULT result = watch(); FAILED(result)) {
        log::info("graphics card: it cannot be watched (0x{:08X}); a loss of it is told only when a call of the "
                  "game's fails",
                  static_cast<std::uint32_t>(result));
    }
}

HRESULT GraphicsLoss::watch() {
    if (!device_) {
        return E_NOINTERFACE;
    }
    lost_.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    stopping_.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!lost_ || !stopping_) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HRESULT result = device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_));
    if (SUCCEEDED(result)) {
        result = fence_->SetEventOnCompletion(UINT64_MAX, lost_.get());
    }
    if (FAILED(result)) {
        return result;
    }
    try {
        thread_ = std::thread([this] { run(); });
    } catch (const std::system_error &) {  // the one way the library tells that Windows gives no thread
        return E_OUTOFMEMORY;
    }
    // It sleeps for the whole game, and then has to write before the game's threads go on into their end.
    static_cast<void>(SetThreadPriority(thread_.native_handle(), THREAD_PRIORITY_HIGHEST));
    return S_OK;
}

void GraphicsLoss::stop() {
    if (thread_.joinable()) {
        SetEvent(stopping_.get());
        thread_.join();
    }
    fence_.Reset();  // before the event it would set
    lost_.reset();
    stopping_.reset();
    const std::scoped_lock guard(lock_);
    device_.Reset();
}

void GraphicsLoss::playedWith(std::string how) {
    const std::scoped_lock guard(lock_);
    how_ = std::move(how);
}

void GraphicsLoss::look() {
    const std::scoped_lock guard(lock_);
    if (!device_) {
        return;
    }
    if (const HRESULT reason = device_->GetDeviceRemovedReason(); FAILED(reason)) {
        tell(reason);
    }
}

// The thread. The loss first: with both, a loss as the game closes is told too.
void GraphicsLoss::run() {
    const std::array<HANDLE, 2> events{lost_.get(), stopping_.get()};
    const DWORD woken = WaitForMultipleObjects(static_cast<DWORD>(events.size()), events.data(), FALSE, INFINITE);
    if (woken != WAIT_OBJECT_0) {
        return;
    }
    const std::scoped_lock guard(lock_);
    tell(device_->GetDeviceRemovedReason());
}

// Under the lock, so that who comes second goes on only once the lines are written. The reason first, on a line of its
// own: the game may end between the two.
void GraphicsLoss::tell(HRESULT reason) {
    if (std::exchange(told_, true)) {
        return;
    }
    log::info("graphics card: lost: {}", lossReasonText(static_cast<std::uint32_t>(reason)));
    log::info("graphics card: as it was lost, the game was played {}", how_);
}

}  // namespace dtvr
