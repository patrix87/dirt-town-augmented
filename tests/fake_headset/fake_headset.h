// fake_headset.h - what a test can ask the fake headset, by name: the OpenXR loader loads it, nothing links it.
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <windows.h>

// The size of the fake headset's eyes, in pixels: 100 x 110, which the tests' checks are made for. By hand, for a
// look at the mod's pictures and its cost at a real headset's size: what DTVR_FAKE_EYE says in the environment, as
// "2848x3168".
struct FakeEyeSize {
    std::uint32_t width = 100;
    std::uint32_t height = 110;
};

// A size in pixels that a variable of the environment gives by hand, as "2848x3168"; `usual` without it.
inline FakeEyeSize sizeByHand(const char *variable, FakeEyeSize usual) {
    constexpr std::uint32_t kMostSide = 8192;
    std::array<char, 32> wanted{};
    const DWORD length = GetEnvironmentVariableA(variable, wanted.data(), static_cast<DWORD>(wanted.size()));
    const char *const end = wanted.data() + (length < wanted.size() ? length : 0);
    const char *const times = std::find(static_cast<const char *>(wanted.data()), end, 'x');
    FakeEyeSize size;
    if (times == end || std::from_chars(wanted.data(), times, size.width).ec != std::errc() ||
        std::from_chars(times + 1, end, size.height).ec != std::errc() || size.width == 0 || size.height == 0 ||
        size.width > kMostSide || size.height > kMostSide) {
        return usual;
    }
    return size;
}

inline FakeEyeSize fakeEyeSize() {
    return sizeByHand("DTVR_FAKE_EYE", {});
}

// What else the environment makes of it: DTVR_FAKE_AWAY=1, it is not there until fakeHeadsetPlug(true);
// DTVR_FAKE_PUT_ON=5, it is put on after so many frames in the place of 200; DTVR_FAKE_CANT=10, each eye is turned
// outwards by so many degrees, as an angled display's; DTVR_FAKE_PLAIN=1, a runtime of another name that does not tell
// the lenses' hidden area and takes pictures with red first only, as sRGB; DTVR_FAKE_END_US=1000, xrEndFrame takes so
// many microseconds, as SteamVR's does; by hand, DTVR_FAKE_HANGS=250, it never returns from that frame on, and
// DTVR_FAKE_HOLD_US=3000, each xrEndFrame puts a wait on the session's queue that the graphics card ends so many
// microseconds later.

// The headset is there from now on, or not: a runtime without one says so, and its sessions are not ended by that.
extern "C" __declspec(dllexport) void fakeHeadsetPlug(bool there);

// What ends a session.
enum class FakeEnd : std::uint8_t {
    lost,           // the headset drops out (XR_SESSION_STATE_LOSS_PENDING)
    failingCall,    // the next xrEndFrame fails
    runtimeCloses,  // XrEventDataInstanceLossPending
};
extern "C" __declspec(dllexport) void fakeHeadsetEnd(FakeEnd how);

// Whether it ends a session as the game asks for it (xrRequestExitSession), as it does at first; or never answers.
extern "C" __declspec(dllexport) void fakeHeadsetAnswersExit(bool answers);

// What was asked of the runtime since the game began.
struct FakeCalls {
    int instances = 0;    // created
    int sessions = 0;     // created
    int found = 0;        // times it told that the headset is there
    int together = 0;     // calls that ran beside another, on two threads, where OpenXR or the mod's rules forbid it
    int handedOver = 0;   // xrEndFrame on another thread than the last xrWaitFrame
    int waitsBeside = 0;  // xrWaitFrame and xrEndFrame that ran beside each other
    bool open = false;    // a session is open now
};

extern "C" __declspec(dllexport) void fakeHeadsetCalls(FakeCalls *calls);

// What was shown, and the order of the calls, below: once the calls of the game's last frame have come, as the mod
// makes some of them on a thread of its own.

// How many frames had a picture for both eyes.
extern "C" __declspec(dllexport) int fakeHeadsetPictures();

// How many frames it wanted a picture and got none.
extern "C" __declspec(dllexport) int fakeHeadsetMissed();

// A panel that hangs in the room, as last shown: its middle and size in metres, and its top left pixel and the one in
// its middle, as below.
struct FakePanel {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    std::uint32_t pixel = 0;
    std::uint32_t middle = 0;
};

// The display periods it skipped so far, as if frames were dropped: with DTVR_FAKE_DROPS in the environment, two
// every 40 frames once it is put on.
extern "C" __declspec(dllexport) int fakeHeadsetDropped();

// How many of a frame's calls came out of their order (xrWaitFrame, xrBeginFrame, xrEndFrame), which a runtime refuses
// or holds.
extern "C" __declspec(dllexport) int fakeHeadsetOutOfOrder();

// Where the headset's frame is now: 0 none waited for or begun, 1 waited for, 2 begun and not yet ended.
extern "C" __declspec(dllexport) int fakeHeadsetFrameState();

// How many panels the last frame had, the one furthest in front last.
extern "C" __declspec(dllexport) int fakeHeadsetPanels();
extern "C" __declspec(dllexport) void fakeHeadsetPanel(int index, FakePanel *panel);

// All of a panel's picture, as fakeHeadsetPicture gives an eye's, and its width in pixels.
extern "C" __declspec(dllexport) int fakeHeadsetPanelPicture(int index, std::uint32_t *pixels, int room, int *width);

// The top left pixel last shown to an eye (0 left, 1 right): red in the lowest byte, then green, blue and alpha.
extern "C" __declspec(dllexport) std::uint32_t fakeHeadsetPixel(int eye);

// The pixel in the middle of that picture. The fake headset's lenses hide a triangle in the top left corner of each
// eye's picture, a fifth of its width, and nothing of the middle.
extern "C" __declspec(dllexport) std::uint32_t fakeHeadsetMiddlePixel(int eye);

// All of that picture, row by row from the top, into room for so many pixels. How many it has: none were written
// when that is more than the room.
extern "C" __declspec(dllexport) int fakeHeadsetPicture(int eye, std::uint32_t *pixels, int room);
