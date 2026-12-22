// taa_maths.h - the sums of the mod's own smoothing over frames (TAA), one number at a time: the colour space it mixes
// in, the weights it reads the last picture with, how far it holds the last picture to this frame's colours, and how
// much of each picture the result gets. Read by the shader (taa.hlsl) and by C++, so the unit tests run the shader's
// own sums: only what both languages have is used here.
#pragma once

#ifdef __cplusplus
#include <algorithm>
#include <array>
#include <cmath>

namespace dtvr::stereo::taa {

using std::abs;
using std::exp;
using std::max;
using std::min;

// As the shader's: a share kept between 0 and 1.
inline float saturate(float share) {
    return std::clamp(share, 0.0f, 1.0f);
}

// As the shader's: what is behind the point of a number.
inline float frac(float number) {
    return number - std::floor(number);
}
#endif

// How much of the result is this frame's picture. Where nothing moves, a twentieth: the result is then the mean of
// some 40 frames, more than twice round the 16 shifts of the picture, and an edge stands still (in the fake game two
// pictures ten frames apart differ by 0.31 of 255 with a tenth and by 0.17 with a twentieth, as with NVIDIA's DLAA;
// the noise of the rounding, below, adds 0.04. Unreal has 0.04).
static const float kStillShare = 0.05f;
// Where a pixel moves by a pixel a frame or more, a tenth (Karis 2014): what was hidden and comes into view is then
// smooth within some ten frames, and a wrong colour gone as fast. A head held still moves the picture by a tenth of a
// pixel a frame or less.
static const float kSlowShare = 0.1f;
static const float kSlowPixels = 1.0f;
// And where it moves fast, up to three tenths: the last picture is then read between its pixels again and again,
// which softens it, and a wrong motion (what moves on its own has the camera's only) leaves a longer trail.
static const float kFastShare = 0.3f;
static const float kFastPixels =
    40.0f;  // a frame: a quick turn of the head at 90 Hz in a headset of 20 pixels a degree

// How wide the picture's own pixels are weighed around a pixel's middle, as the deviation of a bell curve, in pixels:
// a pixel shifted to its edge counts 0.46 of one in the middle, its neighbour 0.04. Karis has 0.47, which is softer.
// In the fake game a wall of stripes that stands has 291 pixels between light and dark with 0.4, and two pictures ten
// frames apart differ by 0.17 of 255; with 0.3 it has 265 and they differ by 0.20; DLAA has 299 and 0.17.
static const float kSampleSpread = 0.4f;

// The box the last picture's colour is held to: so many deviations of the nine colours around the pixel each way
// from their mean. 1: a wrong colour is gone in a few frames, at the price of some flicker where the picture is noisy
// (Salvi 2016 has 1; up to 1.25 is in use).
static const float kBoxSpread = 1.0f;

// The last picture is of no use where what it showed was nearer than this frame's point was then: something stood
// before it. From 0.9 of the point's distance it counts less, at 0.75 not at all: between them a slanted surface and
// the depth image's own steps.
static const float kNearerFrom = 0.9f;
static const float kNearerAll = 0.75f;

// The curve the last picture is read with between its pixels: cubicBefore() and the three after it say what it is.
static const float kCubic = -0.75f;

// Luma is a quarter of red, half of green and a quarter of blue: sums a shader does with shifts alone.
static const float kQuarter = 0.25f;

// Jimenez's numbers for his noise, and how far it is moved on in each frame.
static const float kNoiseScale = 52.9829189f;
static const float kNoiseAcross = 0.06711056f;
static const float kNoiseDown = 0.00583715f;
static const float kNoiseStep = 5.588238f;

static const float kTinyDepth = 1e-7f;   // keeps a division from 0 at the sky, whose depth is 0
static const float kTinyColour = 1e-4f;  // and at a box of one colour; a byte's step is 0.004

// The colour space: the bytes' own sRGB values, 0 to 1, as luma and two differences of colour (YCoCg). sRGB values
// are near what the eye takes as even steps, so a box of colours and a mix by weights mean about the same in the dark
// and in the light, and the 8 bits of the picture are spent evenly; a mix in linear light would be truer to the light
// of a thin bright line and banded in the dark.
inline float lumaOf(float red, float green, float blue) {
    return kQuarter * red + 0.5f * green + kQuarter * blue;
}

inline float orangeOf(float red, float blue) {
    return 0.5f * red - 0.5f * blue;
}

inline float limeOf(float red, float green, float blue) {
    return 0.5f * green - kQuarter * red - kQuarter * blue;
}

// And back.
inline float redOf(float luma, float orange, float lime) {
    return luma + orange - lime;
}

inline float greenOf(float luma, float lime) {
    return luma + lime;
}

inline float blueOf(float luma, float orange, float lime) {
    return luma - orange - lime;
}

// The weight of one of this frame's pixels in the colour of the pixel whose middle is `distance` pixels from its
// own, along one side of the picture: the weights along both sides are multiplied.
inline float sampleWeight(float distance) {
    return exp(-distance * distance / (2.0f * kSampleSpread * kSampleSpread));
}

// The weights of four pixels in a row for a place between the second and the third, `along` of the way from the
// second, 0 to 1: a cubic curve that goes through the pixels' own values, so a picture read at its pixels' middles
// comes out as it is, and one read between them stays sharper than with a mix of two. kCubic is the curve's slope
// where it reaches the next pixel: -0.5 is the Catmull-Rom curve, which Karis has; -0.75 is sharper, and still makes
// no detail stronger than it was, which matters as the last picture is read again in every frame (half way between
// two pixels, stripes four pixels wide keep 0.88 of their contrast with -0.5, 0.97 with -0.75, and get 1.06 with -1).
// In the fake game a wall of such stripes that moves by more than a pixel a frame has 211 pixels between light and
// dark with -0.5, 197 with -0.75 and 181 with -1; NVIDIA's DLAA has 164.
inline float cubicBefore(float along) {
    return kCubic * along * (1.0f - along) * (1.0f - along);
}

inline float cubicAt(float along) {
    return 1.0f + along * along * ((kCubic + 2.0f) * (along - 1.0f) - 1.0f);
}

inline float cubicAfter(float along) {
    return cubicAt(1.0f - along);
}

inline float cubicBeyond(float along) {
    return cubicBefore(1.0f - along);
}

// How far the last picture's colour may go from the middle of the box towards where it is: 1 when it is within the
// box, less when it is outside, so that it stops at the box's side. The three differences of the colour from the
// middle, and half the box's sides.
inline float clipShare(float luma, float orange, float lime, float halfLuma, float halfOrange, float halfLime) {
    const float most = max(max(abs(luma) / (halfLuma + kTinyColour), abs(orange) / (halfOrange + kTinyColour)),
                           abs(lime) / (halfLime + kTinyColour));
    return most > 1.0f ? 1.0f / most : 1.0f;
}

// How much the last picture is of no use for a point, 0 to 1, by depth: `expected` is the depth the point had in the
// last frame, `farthest` the farthest depth the last frame's depth image has around where the point was. scale: of
// the depth range, where a point so many metres ahead has the depth offset / metres - scale, the greater the nearer.
inline float hiddenShare(float expected, float farthest, float scale) {
    // The distance of what was seen there over the point's own.
    const float nearer = (expected + scale + kTinyDepth) / (farthest + scale + kTinyDepth);
    return saturate((kNearerFrom - nearer) / (kNearerFrom - kNearerAll));
}

// How much of the result is this frame's picture, before the brightness weighs in. speed: how far the pixel's point
// moved in the picture since the last frame, pixels. hidden: hiddenShare(). history: 1, or 0 in a frame with no
// picture before it.
inline float currentShare(float speed, float hidden, float history) {
    const float moving = kStillShare + (kSlowShare - kStillShare) * saturate(speed / kSlowPixels) +
                         (kFastShare - kSlowShare) * saturate(speed / kFastPixels);
    return 1.0f - (1.0f - moving) * (1.0f - hidden) * history;
}

// How much of the result is the last picture's colour, for currentShare() and the two colours' luma: each counts
// less the brighter it is, so that one bright pixel in a few frames, as of a thin line or a glint, does not flicker
// (Karis 2014).
inline float historyShare(float current, float lumaNow, float lumaThen) {
    const float now = current / (1.0f + lumaNow);
    const float then = (1.0f - current) / (1.0f + lumaThen);
    return then / (now + then);
}

// A number from 0 to 1 for a pixel of a frame, another for its neighbours and in the next frame, and over many of
// them every value as often: what is added, less a half, to a colour before it is rounded to a byte. A mix of a
// twentieth moves a colour by less than half a byte's step when the two are within ten steps, and rounding would then
// leave the last colour as it is for ever, as the faint shape of a shadow that has moved on; with this the colour gets
// there, a step at a time, as often as the rest it lost is large. Jimenez's interleaved gradient noise (2014), moved
// on in each frame. x, y: the pixel; turn: the frame's place among 64.
inline float roundingNoise(float x, float y, float turn) {
    const float moved = kNoiseStep * turn;
    return frac(kNoiseScale * frac(kNoiseAcross * (x + moved) + kNoiseDown * (y + moved)));
}

#ifdef __cplusplus
// The weights of the pixel before, the pixel itself and the one after, along one side of the picture, in the colour
// of a pixel of this frame: its picture is shifted by `shift` pixels along that side, so the pixel `i - 1` pixels on
// shows what is `i - 1 - shift` pixels from the pixel's middle. They add up to 1.
inline std::array<float, 3> sampleWeights(double shift) {
    const auto moved = static_cast<float>(shift);
    std::array<float, 3> weights{sampleWeight(-1.0f - moved), sampleWeight(-moved), sampleWeight(1.0f - moved)};
    const float sum = weights[0] + weights[1] + weights[2];
    for (float &weight : weights) {
        weight /= sum;
    }
    return weights;
}

}  // namespace dtvr::stereo::taa
#endif
