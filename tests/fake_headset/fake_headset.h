// fake_headset.h - what a test can ask the fake headset, by name: the OpenXR loader loads it, nothing links it.
#pragma once
#include <cstdint>

// How many frames had a picture for both eyes.
extern "C" __declspec(dllexport) int fakeHeadsetPictures();

// How many frames it wanted a picture and got none.
extern "C" __declspec(dllexport) int fakeHeadsetMissed();

// A panel that hangs in the room, as last shown: its middle and size in metres, and its top left pixel, as below.
struct FakePanel {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    std::uint32_t pixel = 0;
};

// How many panels the last frame had, the one furthest in front last.
extern "C" __declspec(dllexport) int fakeHeadsetPanels();
extern "C" __declspec(dllexport) void fakeHeadsetPanel(int index, FakePanel *panel);

// The top left pixel last shown to an eye (0 left, 1 right): red in the lowest byte, then green, blue and alpha.
extern "C" __declspec(dllexport) std::uint32_t fakeHeadsetPixel(int eye);

// The pixel in the middle of that picture. The fake headset's lenses hide a triangle in the top left corner of each
// eye's picture, a fifth of its width, and nothing of the middle.
extern "C" __declspec(dllexport) std::uint32_t fakeHeadsetMiddlePixel(int eye);

// All of that picture, row by row from the top, into room for so many pixels. How many it has: none were written
// when that is more than the room.
extern "C" __declspec(dllexport) int fakeHeadsetPicture(int eye, std::uint32_t *pixels, int room);
