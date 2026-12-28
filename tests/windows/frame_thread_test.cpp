// frame_thread_test.cpp - the thread that hands the headset its frames (src/xr/frame_thread.h), with a VR software of
// the test's own: the order of the calls, what comes of them, and one that does not answer.
#include "test.h"
#include <atomic>
#include <chrono>
#include <thread>
#include "xr/frame_thread.h"

namespace {

using dtvr::xr::FinishedFrame;
using dtvr::xr::FrameThread;

// What the VR software was asked, on the frames' thread, and what it answers.
struct Software {
    std::atomic<int> ends = 0;
    std::atomic<int> begins = 0;
    std::atomic<int> beginsBeforeEnd = 0;  // of the frame before
    std::atomic<unsigned> layers = 0;      // of the last frame
    std::atomic<DWORD> thread = 0;
    std::atomic<XrResult> endsWith = XR_SUCCESS;
    std::atomic<bool> hangs = false;
    std::atomic<bool> left = false;  // the call that hung is over
};

Software &software() {
    static Software instance;
    return instance;
}

XrResult XRAPI_CALL endFrame(XrSession /*session*/, const XrFrameEndInfo *info) {
    constexpr std::chrono::milliseconds kTakes{2};
    std::this_thread::sleep_for(kTakes);
    while (software().hangs.load()) {
        std::this_thread::sleep_for(kTakes);
        software().left = !software().hangs.load();
    }
    software().thread = GetCurrentThreadId();
    software().layers = info->layerCount;
    software().ends++;
    return software().endsWith.load();
}

XrResult XRAPI_CALL beginFrame(XrSession /*session*/, const XrFrameBeginInfo * /*info*/) {
    software().begins++;
    software().beginsBeforeEnd += software().ends.load() < software().begins.load() ? 1 : 0;
    return XR_SUCCESS;
}

// Any value that is not null does as a handle.
XrSession session() {
    static int place = 0;
    return reinterpret_cast<XrSession>(&place);
}

}  // namespace

TEST(each_frame_is_ended_on_the_frames_thread_before_the_next_one_begins) {
    constexpr int kFrames = 50;
    software().ends = 0;
    software().begins = 0;
    FrameThread thread(&endFrame, &beginFrame);
    CHECK(thread.start());
    const FinishedFrame frame{.session = session(), .hasEyes = true, .panelCount = 2};
    for (int i = 0; i < kFrames; i++) {
        thread.end(frame);
        thread.begin(session());
        CHECK(thread.busy());
        const auto calls = thread.finish();
        CHECK(calls && calls->ended == XR_SUCCESS && calls->begun == XR_SUCCESS && !calls->leadMs);
        CHECK(!thread.busy());
    }
    CHECK(software().ends == kFrames && software().begins == kFrames && software().beginsBeforeEnd == 0);
    CHECK(software().layers == 3);  // the eyes' picture and two panels
    CHECK(software().thread != GetCurrentThreadId());
    CHECK(thread.stop() && !thread.started());
}

TEST(a_frame_the_vr_software_refuses_is_told_and_nothing_is_told_twice) {
    FrameThread thread(&endFrame, &beginFrame);
    CHECK(thread.start());
    software().endsWith = XR_ERROR_SESSION_LOST;
    thread.end({.session = session()});
    const auto calls = thread.finish();
    software().endsWith = XR_SUCCESS;
    CHECK(calls && calls->ended == XR_ERROR_SESSION_LOST && !calls->begun);
    const auto nothing = thread.finish();
    CHECK(nothing && !nothing->ended && !nothing->begun);
}

TEST(a_vr_software_that_does_not_answer_is_left) {
    constexpr std::chrono::milliseconds kMostWait{30};
    FrameThread thread(&endFrame, &beginFrame, kMostWait);
    CHECK(thread.start());
    software().begins = 0;
    software().hangs = true;
    thread.end({.session = session()});
    thread.begin(session());
    CHECK(!thread.finish());
    CHECK(!thread.started() && !thread.busy());
    CHECK(thread.stop());  // nothing to wait for any more
    software().hangs = false;
    while (!software().left.load()) {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(kMostWait);
    CHECK(software().begins == 0);  // nor is anything begun once it does
}
