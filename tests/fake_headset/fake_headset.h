// fake_headset.h - what a test can ask the fake headset, by name: the OpenXR loader loads it, nothing links it.
#pragma once
#include <cstdint>

// How many frames had a picture for both eyes.
extern "C" __declspec(dllexport) int fakeHeadsetPictures();

// The top left pixel last shown to an eye (0 left, 1 right): red in the lowest byte, then green, blue and alpha.
extern "C" __declspec(dllexport) std::uint32_t fakeHeadsetPixel(int eye);
