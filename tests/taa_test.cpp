// taa_test.cpp - the sums of the mod's own smoothing over frames, which its shader reads from the same file: the
// colour space, the weights of the last picture's pixels and of this frame's, the box, the mix and the rounding.
#include "test.h"
#include <array>
#include <cmath>
#include "stereo/taa_maths.h"

namespace taa = dtvr::stereo::taa;

namespace {

constexpr double kTolerance = 1e-5;
constexpr double kRough = 1e-2;

// The game's depth range, with its near plane at 0.3 m: a point so many metres ahead has this depth.
constexpr float kDepthScale = 0.00015f;
constexpr float kDepthOffset = 0.3f;

float depthAt(float metres) {
    return kDepthOffset / metres - kDepthScale;
}

// All the weights of the last picture's four pixels, for a place between the second and the third.
float cubicSum(float along) {
    return taa::cubicBefore(along) + taa::cubicAt(along) + taa::cubicAfter(along) + taa::cubicBeyond(along);
}

}  // namespace

TEST(a_colour_comes_back_from_luma_and_its_two_differences) {
    constexpr std::array<std::array<float, 3>, 4> kColours{
        {{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.6f, 0.0f}, {0.1f, 0.2f, 0.9f}}};
    for (const auto &[red, green, blue] : kColours) {
        const float luma = taa::lumaOf(red, green, blue);
        const float orange = taa::orangeOf(red, blue);
        const float lime = taa::limeOf(red, green, blue);
        CHECK_NEAR(taa::redOf(luma, orange, lime), red, kTolerance);
        CHECK_NEAR(taa::greenOf(luma, lime), green, kTolerance);
        CHECK_NEAR(taa::blueOf(luma, orange, lime), blue, kTolerance);
    }
    // Grey has no colour, and white the most luma.
    CHECK_NEAR(taa::lumaOf(1.0f, 1.0f, 1.0f), 1.0, kTolerance);
    CHECK_NEAR(taa::orangeOf(0.5f, 0.5f), 0.0, kTolerance);
    CHECK_NEAR(taa::limeOf(0.5f, 0.5f, 0.5f), 0.0, kTolerance);
}

TEST(the_last_picture_read_at_a_pixel_s_middle_is_that_pixel) {
    CHECK_NEAR(taa::cubicBefore(0.0f), 0.0, kTolerance);
    CHECK_NEAR(taa::cubicAt(0.0f), 1.0, kTolerance);
    CHECK_NEAR(taa::cubicAfter(0.0f), 0.0, kTolerance);
    CHECK_NEAR(taa::cubicBeyond(0.0f), 0.0, kTolerance);
    // And at the next one's, that one.
    CHECK_NEAR(taa::cubicAt(1.0f), 0.0, kTolerance);
    CHECK_NEAR(taa::cubicAfter(1.0f), 1.0, kTolerance);
}

TEST(the_last_picture_s_weights_add_up_to_one_and_sharpen_between_pixels) {
    constexpr std::array<float, 6> kPlaces{0.0f, 0.1f, 0.25f, 0.5f, 0.8f, 1.0f};
    for (const float along : kPlaces) {
        CHECK_NEAR(cubicSum(along), 1.0, kTolerance);
    }
    // Half way: the two pixels around count the same, and the two further out against them, by an eighth of the
    // curve's slope each: the mix is sharper than a mix of two.
    constexpr double kEighth = 0.125;
    CHECK_NEAR(taa::cubicBefore(0.5f), taa::kCubic * kEighth, kTolerance);
    CHECK_NEAR(taa::cubicAt(0.5f), 0.5 - taa::kCubic * kEighth, kTolerance);
    CHECK_NEAR(taa::cubicAfter(0.5f), 0.5 - taa::kCubic * kEighth, kTolerance);
    CHECK_NEAR(taa::cubicBeyond(0.5f), taa::kCubic * kEighth, kTolerance);
    CHECK(taa::cubicBefore(0.5f) < 0.0f);
    // No sharper than a detail was: stripes four pixels wide, read half way between two pixels, keep less than all
    // of their contrast, which is the root of a half for each of the two pixels around.
    constexpr float kAllOfIt = 0.7072f;
    CHECK(taa::cubicAt(0.5f) - taa::cubicBefore(0.5f) <= kAllOfIt);
    // The same from either side.
    constexpr float kNear = 0.3f;
    constexpr float kFar = 0.7f;
    CHECK_NEAR(taa::cubicBefore(kNear), taa::cubicBeyond(kFar), kTolerance);
    CHECK_NEAR(taa::cubicAt(kNear), taa::cubicAfter(kFar), kTolerance);
}

TEST(this_frame_s_pixels_are_weighed_by_how_far_the_shift_puts_them) {
    // Not shifted: the pixel itself counts most, its neighbours the same and little.
    constexpr float kMost = 0.9f;
    constexpr float kLittle = 0.05f;
    const std::array<float, 3> still = taa::sampleWeights(0.0);
    CHECK_NEAR(still[0] + still[1] + still[2], 1.0, kTolerance);
    CHECK_NEAR(still[0], still[2], kTolerance);
    CHECK(still[1] > kMost && still[0] > 0.0f && still[0] < kLittle);
    // The picture shifted by half a pixel to the right, or down: what the pixel's middle should show is half way to
    // the pixel after it, so the two count the same and the one before for next to nothing.
    constexpr float kNextToNothing = 0.001f;
    const std::array<float, 3> shifted = taa::sampleWeights(0.5);
    CHECK_NEAR(shifted[0] + shifted[1] + shifted[2], 1.0, kTolerance);
    CHECK_NEAR(shifted[1], shifted[2], kTolerance);
    CHECK(shifted[0] < kNextToNothing);
    // And the other way.
    constexpr double kQuarter = 0.25;
    const std::array<float, 3> back = taa::sampleWeights(-kQuarter);
    CHECK(back[0] > back[2] && back[1] > back[0]);
    CHECK_NEAR(back[0], taa::sampleWeights(kQuarter)[2], kTolerance);
}

TEST(the_last_colour_is_held_to_the_box_of_this_frame_s_colours) {
    // Half the box's sides, in luma and the two differences of colour, and colours so far from its middle.
    constexpr float kHalfLuma = 0.1f;
    constexpr float kHalfColour = 0.02f;
    constexpr float kInside = 0.05f;
    constexpr float kTwiceOut = 0.2f;
    constexpr float kFourTimesOut = 0.08f;
    // Inside the box it stays.
    CHECK_NEAR(taa::clipShare(kInside, -kHalfColour * 0.5f, 0.0f, kHalfLuma, kHalfColour, kHalfColour), 1.0,
               kTolerance);
    // Twice as far out as the box goes, in luma: half of the way, which is the box's side.
    CHECK_NEAR(taa::clipShare(kTwiceOut, 0.0f, 0.0f, kHalfLuma, kHalfColour, kHalfColour), 0.5, kRough);
    // The side it is furthest beyond decides.
    constexpr double kQuarter = 0.25;
    CHECK_NEAR(taa::clipShare(kTwiceOut, kFourTimesOut, 0.0f, kHalfLuma, kHalfColour, kHalfColour), kQuarter, kRough);
    // Around a pixel of one colour, any other colour is gone: no trail on a plain surface.
    CHECK(taa::clipShare(kHalfColour, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f) < kRough);
    CHECK_NEAR(taa::clipShare(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f), 1.0, kTolerance);
}

TEST(the_last_picture_is_dropped_where_something_nearer_stood_before_the_point) {
    constexpr float kGround = 20.0f;  // metres
    constexpr float kMachine = 6.0f;
    // The same surface, and one further away, as a thin post the last frame's pixels missed: of use.
    constexpr float kLittleFurther = 21.0f;
    constexpr float kFarBehind = 300.0f;
    CHECK_NEAR(taa::hiddenShare(depthAt(kGround), depthAt(kGround), kDepthScale), 0.0, kTolerance);
    CHECK_NEAR(taa::hiddenShare(depthAt(kGround), depthAt(kLittleFurther), kDepthScale), 0.0, kTolerance);
    CHECK_NEAR(taa::hiddenShare(depthAt(kMachine), depthAt(kFarBehind), kDepthScale), 0.0, kTolerance);
    // A machine 6 m away stood before the ground 20 m away: of no use.
    CHECK_NEAR(taa::hiddenShare(depthAt(kGround), depthAt(kMachine), kDepthScale), 1.0, kTolerance);
    // A little nearer, as along a slanted surface: still of use; between 0.9 and 0.75 of the distance, less and less.
    constexpr float kLittleNearer = 19.0f;
    constexpr float kHalfWay = 16.5f;
    constexpr float kTooNear = 15.0f;
    constexpr float kTenth = 0.1f;
    CHECK_NEAR(taa::hiddenShare(depthAt(kGround), depthAt(kLittleNearer), kDepthScale), 0.0, kTolerance);
    CHECK_NEAR(taa::hiddenShare(depthAt(kGround), depthAt(kHalfWay), kDepthScale), 0.5, kTenth);
    CHECK_NEAR(taa::hiddenShare(depthAt(kGround), depthAt(kTooNear), kDepthScale), 1.0, kRough);
    // The sky, whose depth is 0, behind the sky.
    CHECK_NEAR(taa::hiddenShare(0.0f, 0.0f, 0.0f), 0.0, kTolerance);
    CHECK_NEAR(taa::hiddenShare(0.0f, 0.0f, kDepthScale), 0.0, kTolerance);
    // The sky where a machine stood.
    CHECK_NEAR(taa::hiddenShare(0.0f, depthAt(kMachine), kDepthScale), 1.0, kTolerance);
}

TEST(little_of_the_result_is_this_frame_s_picture_and_more_where_it_moves) {
    CHECK_NEAR(taa::currentShare(0.0f, 0.0f, 1.0f), taa::kStillShare, kTolerance);
    // A head held still: a tenth of a pixel a frame.
    constexpr float kHeldStill = 0.1f;
    constexpr float kHardlyMore = 0.06f;
    CHECK(taa::currentShare(kHeldStill, 0.0f, 1.0f) < kHardlyMore);
    // A pixel a frame: a tenth, and what the 40th part of the way to fast adds.
    constexpr double kAtAPixel = 0.105;
    CHECK_NEAR(taa::currentShare(taa::kSlowPixels, 0.0f, 1.0f), kAtAPixel, kTolerance);
    CHECK_NEAR(taa::currentShare(taa::kFastPixels, 0.0f, 1.0f), taa::kFastShare, kTolerance);
    CHECK_NEAR(taa::currentShare(taa::kFastPixels * taa::kFastPixels, 0.0f, 1.0f), taa::kFastShare, kTolerance);
    // All of it where the last picture is of no use: hidden then, or there is none; half hidden, half of the rest.
    constexpr double kHalfHidden = 0.525;
    CHECK_NEAR(taa::currentShare(0.0f, 1.0f, 1.0f), 1.0, kTolerance);
    CHECK_NEAR(taa::currentShare(0.0f, 0.0f, 0.0f), 1.0, kTolerance);
    CHECK_NEAR(taa::currentShare(0.0f, 0.5f, 1.0f), kHalfHidden, kTolerance);
}

TEST(the_brighter_colour_counts_less_in_the_mix) {
    constexpr float kTenth = 0.1f;
    constexpr double kTheRest = 0.9;
    constexpr float kDim = 0.2f;
    constexpr float kBright = 0.9f;
    // The same brightness: the shares as they are.
    CHECK_NEAR(taa::historyShare(kTenth, 0.5f, 0.5f), kTheRest, kTolerance);
    CHECK_NEAR(taa::historyShare(1.0f, kDim, kBright), 0.0, kTolerance);
    CHECK_NEAR(taa::historyShare(0.0f, kDim, kBright), 1.0, kTolerance);
    // One white pixel over a black history counts for half its tenth, a black one over a white history for twice.
    constexpr double kHalfATenth = 0.05;
    constexpr double kHalfTheRest = 0.45;
    CHECK_NEAR(taa::historyShare(kTenth, 1.0f, 0.0f), kTheRest / (kTheRest + kHalfATenth), kTolerance);
    CHECK_NEAR(taa::historyShare(kTenth, 0.0f, 1.0f), kHalfTheRest / (kHalfTheRest + kTenth), kTolerance);
}

TEST(colours_are_rounded_up_as_often_as_down) {
    // Over a patch of pixels and the frames before the noise repeats: every value from 0 to 1 about as often, so a
    // colour that is rounded with it is on average what it was.
    constexpr int kSide = 32;
    constexpr int kTurns = 64;
    constexpr float kQuarter = 0.25f;
    double sum = 0.0;
    int low = 0;
    for (int turn = 0; turn < kTurns; turn++) {
        for (int row = 0; row < kSide; row++) {
            for (int column = 0; column < kSide; column++) {
                const float noise =
                    taa::roundingNoise(static_cast<float>(column), static_cast<float>(row), static_cast<float>(turn));
                CHECK(noise >= 0.0f && noise < 1.0f);
                sum += noise;
                low += noise < kQuarter ? 1 : 0;
            }
        }
    }
    constexpr double kCount = static_cast<double>(kSide) * kSide * kTurns;
    CHECK_NEAR(sum / kCount, 0.5, kRough);
    CHECK_NEAR(low / kCount, kQuarter, kRough);
    // Another for the pixel beside it, and for the same pixel in the next frame.
    constexpr float kColumn = 10.0f;
    constexpr float kRow = 20.0f;
    CHECK(taa::roundingNoise(kColumn, kRow, 1.0f) != taa::roundingNoise(kColumn + 1.0f, kRow, 1.0f));
    CHECK(taa::roundingNoise(kColumn, kRow, 1.0f) != taa::roundingNoise(kColumn, kRow, 2.0f));
}

// The picture has 8 bits a colour, and so has the last result: a colour five steps of a byte from this frame's would
// stay where it is when the mix is rounded to the nearest byte. Rounded with the noise it gets there.
TEST(a_small_share_of_this_frame_still_moves_a_colour_of_8_bits) {
    constexpr float kThen = 100.0f;  // of 255
    constexpr float kNow = 105.0f;
    constexpr int kFrames = 200;
    constexpr int kTurns = 64;
    constexpr float kColumn = 7.0f;
    constexpr float kRow = 9.0f;
    float plain = kThen;
    float noisy = kThen;
    for (int frame = 0; frame < kFrames; frame++) {
        const float noise = taa::roundingNoise(kColumn, kRow, static_cast<float>(frame % kTurns));
        plain = std::round(plain + (kNow - plain) * taa::kStillShare);
        noisy = std::round(noisy + (kNow - noisy) * taa::kStillShare + noise - 0.5f);
    }
    CHECK_NEAR(plain, kThen, 0.0);
    CHECK_NEAR(noisy, kNow, 1.0);
}
