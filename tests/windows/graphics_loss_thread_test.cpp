// graphics_loss_thread_test.cpp - the thread that says in the log that the graphics card was lost: on Windows'
// software one, which the test takes away.
#include "test.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <thread>
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include "common/text_file.h"
#include "mod/graphics_loss.h"
#include "mod/log.h"

namespace {

using Microsoft::WRL::ComPtr;

// The software graphics card and a queue of it; no queue where Windows has none that can be taken away.
struct Card {
    ComPtr<ID3D12Device5> device;
    ComPtr<ID3D12CommandQueue> queue;
};

Card softwareCard() {
    Card card;
    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter> adapter;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))) &&
        SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&card.device)))) {
        const D3D12_COMMAND_QUEUE_DESC direct{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
                                              .Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
                                              .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                              .NodeMask = 0};
        static_cast<void>(card.device->CreateCommandQueue(&direct, IID_PPV_ARGS(&card.queue)));
    }
    if (!card.queue) {
        std::puts("  no software graphics card here: not tested");
    }
    return card;
}

// A log of the test's own, gone at the end.
class TestLog {
  public:
    TestLog() {
        dtvr::log::open(file_);
    }

    ~TestLog() {
        dtvr::log::open({});  // closes it
        std::error_code ignored;
        std::filesystem::remove(file_, ignored);
    }

    TestLog(const TestLog &) = delete;
    TestLog &operator=(const TestLog &) = delete;
    TestLog(TestLog &&) = delete;
    TestLog &operator=(TestLog &&) = delete;

    int times(std::string_view text) const {
        const std::string log = dtvr::readText(file_).value_or(std::string());
        int count = 0;
        for (std::size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) {
            count++;
        }
        return count;
    }

  private:
    std::filesystem::path file_ = std::filesystem::temp_directory_path() /
                                  ("dtvr_graphics_loss_test_" + std::to_string(GetCurrentProcessId()) + ".log");
};

constexpr std::string_view kLost = "graphics card: lost: ";
constexpr std::string_view kPlayed = "graphics card: as it was lost, the game was played in a test";

}  // namespace

TEST(aLostGraphicsCardIsToldByItself) {
    const Card card = softwareCard();
    if (!card.queue) {
        return;
    }
    const TestLog log;
    dtvr::GraphicsLoss loss;
    loss.playedWith("in a test");
    loss.start(card.queue.Get());
    card.device->RemoveDevice();
    constexpr std::chrono::seconds kMostWait{5};
    const auto until = std::chrono::steady_clock::now() + kMostWait;
    while (log.times(kPlayed) == 0 && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    loss.stop();
    CHECK(log.times(kLost) == 1);
    CHECK(log.times(kPlayed) == 1);
}

// A call of the game's that fails: whichever thread writes the lines, they are there before the game goes on, once.
TEST(aFailedCallHasTheLossWrittenFirst) {
    const Card card = softwareCard();
    if (!card.queue) {
        return;
    }
    const TestLog log;
    dtvr::GraphicsLoss loss;
    loss.playedWith("in a test");
    loss.start(card.queue.Get());
    loss.look();
    CHECK(log.times(kLost) == 0);  // it failed for another reason
    card.device->RemoveDevice();
    loss.look();
    CHECK(log.times(kLost) == 1);
    CHECK(log.times(kPlayed) == 1);
    loss.look();
    loss.stop();
    loss.look();  // the device is let go of
    CHECK(log.times(kLost) == 1);
}

// The game ends, or makes another device: nothing is told of the one before.
TEST(aGraphicsCardLetGoOfIsNotLost) {
    const TestLog log;
    dtvr::GraphicsLoss loss;
    loss.playedWith("in a test");
    constexpr int kDevices = 3;
    for (int i = 0; i < kDevices; i++) {
        const Card card = softwareCard();
        if (!card.queue) {
            return;
        }
        loss.start(card.queue.Get());
        if (i == 1) {
            loss.stop();
            loss.stop();
        }
    }
    loss.stop();
    CHECK(log.times("graphics card: ") == 0);
    const Card last = softwareCard();
    if (!last.queue) {
        return;
    }
    loss.start(last.queue.Get());
    last.device->RemoveDevice();
    loss.look();
    CHECK(log.times(kLost) == 1);  // the one watched now
}
