// enlarging_test.cpp - the size the game draws at for DLSS, the count of the picture's shifts, and the textures' mip
// bias.
#include "test.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include "stereo/enlarging.h"
#include "stereo/eye_motion.h"

using dtvr::stereo::PictureSize;
using dtvr::stereo::PixelShift;

namespace {

constexpr double kTolerance = 1e-3;
// A Valve Index eye, and the sizes DLSS 310.9.16 names as its best for it: Quality, Balanced and Performance.
constexpr PictureSize kEye{.width = 2848, .height = 3168};
constexpr PictureSize kQuality{.width = 1899, .height = 2112};
constexpr PictureSize kBalanced{.width = 1652, .height = 1837};
constexpr PictureSize kPerformance{.width = 1424, .height = 1584};

}  // namespace

TEST(the_game_draws_at_dlss_s_best_size_with_even_sides) {
    constexpr PictureSize kEvenQuality{.width = 1900, .height = 2112};
    constexpr PictureSize kEvenBalanced{.width = 1652, .height = 1838};
    CHECK(dtvr::stereo::drawnSize(kQuality, kEye) == std::optional(kEvenQuality));
    CHECK(dtvr::stereo::drawnSize(kBalanced, kEye) == std::optional(kEvenBalanced));
    CHECK(dtvr::stereo::drawnSize(kPerformance, kEye) == std::optional(kPerformance));
    // No size, or one that is not smaller than the picture shown: nothing to enlarge.
    CHECK(!dtvr::stereo::drawnSize({}, kEye));
    CHECK(!dtvr::stereo::drawnSize(kEye, kEye));
    constexpr PictureSize kOdd{.width = 2847, .height = 3167};  // even, it is the picture shown
    CHECK(!dtvr::stereo::drawnSize(kOdd, kEye));
}

// NVIDIA's guide to DLSS: 8 for each pixel drawn times the pixels shown, 18 for Quality and 32 for Performance.
TEST(an_enlarged_picture_has_more_shifts) {
    constexpr std::size_t kForQuality = 18;
    constexpr std::size_t kForBalanced = 24;
    constexpr std::size_t kForPerformance = 32;
    CHECK(dtvr::stereo::shiftCount({.width = 1900, .height = 2112}, kEye) == kForQuality);
    CHECK(dtvr::stereo::shiftCount({.width = 1652, .height = 1838}, kEye) == kForBalanced);
    CHECK(dtvr::stereo::shiftCount(kPerformance, kEye) == kForPerformance);
    // Not enlarged, and what cannot be: as many as DLAA has.
    CHECK(dtvr::stereo::shiftCount(kEye, kEye) == dtvr::stereo::kShifts);
    CHECK(dtvr::stereo::shiftCount({}, kEye) == dtvr::stereo::kShifts);
    CHECK(dtvr::stereo::shiftCount(kEye, kPerformance) == dtvr::stereo::kShifts);
}

TEST(the_shifts_repeat_after_their_count) {
    constexpr std::size_t kCount = 32;
    constexpr double kHalf = 0.5;
    constexpr double kEven = 0.05;
    PixelShift sum;
    for (std::uint64_t frame = 0; frame < kCount; frame++) {
        const PixelShift shift = dtvr::stereo::shiftOf(frame, kCount);
        CHECK(shift.x > -kHalf && shift.x < kHalf && shift.y > -kHalf && shift.y < kHalf);
        const PixelShift again = dtvr::stereo::shiftOf(frame + kCount, kCount);
        CHECK(again.x == shift.x && again.y == shift.y);
        // Not earlier: each of the count is another.
        for (std::uint64_t other = 0; other < frame; other++) {
            const PixelShift earlier = dtvr::stereo::shiftOf(other, kCount);
            CHECK(earlier.x != shift.x || earlier.y != shift.y);
        }
        sum.x += shift.x;
        sum.y += shift.y;
    }
    CHECK_NEAR(sum.x / kCount, 0.0, kEven);
    CHECK_NEAR(sum.y / kCount, 0.0, kEven);
    // The first 16 are those of a picture that is not enlarged.
    CHECK(dtvr::stereo::shiftOf(3, kCount).x == dtvr::stereo::shiftOf(3).x);
    // No count: one shift, and no division by 0.
    CHECK(dtvr::stereo::shiftOf(5, 0).x == dtvr::stereo::shiftOf(0, 1).x);
}

// NVIDIA's guide to DLSS: the base 2 logarithm of the width drawn over the width shown.
TEST(textures_are_read_finer_for_an_enlarged_picture) {
    constexpr double kForQuality = -0.584;
    constexpr double kForBalanced = -0.786;
    constexpr double kForPerformance = -1.0;
    CHECK_NEAR(dtvr::stereo::textureBias({.width = 1900, .height = 2112}, kEye), kForQuality, kTolerance);
    CHECK_NEAR(dtvr::stereo::textureBias({.width = 1652, .height = 1838}, kEye), kForBalanced, kTolerance);
    CHECK_NEAR(dtvr::stereo::textureBias(kPerformance, kEye), kForPerformance, kTolerance);
    CHECK(dtvr::stereo::textureBias(kEye, kEye) == 0.0f);
    CHECK(dtvr::stereo::textureBias({}, kEye) == 0.0f);
    CHECK(dtvr::stereo::textureBias(kEye, kPerformance) == 0.0f);
}

// AMD's FSR names its sizes by ratios of each side, cut to whole pixels: then made even as DLSS's are.
TEST(fsr_draws_at_amds_ratios) {
    using dtvr::stereo::UpscaleMode;
    constexpr dtvr::stereo::PictureSize kFsrEye{.width = 2848, .height = 3168};
    constexpr dtvr::stereo::PictureSize kFsrQuality{.width = 1898, .height = 2112};      // 1.5
    constexpr dtvr::stereo::PictureSize kFsrBalanced{.width = 1675, .height = 1863};     // 1.7
    constexpr dtvr::stereo::PictureSize kFsrPerformance{.width = 1424, .height = 1584};  // 2
    CHECK(dtvr::stereo::fsrBestSize(UpscaleMode::quality, kFsrEye) == std::optional(kFsrQuality));
    CHECK(dtvr::stereo::fsrBestSize(UpscaleMode::balanced, kFsrEye) == std::optional(kFsrBalanced));
    CHECK(dtvr::stereo::fsrBestSize(UpscaleMode::performance, kFsrEye) == std::optional(kFsrPerformance));
    CHECK(!dtvr::stereo::fsrBestSize(UpscaleMode::native, kFsrEye));
    CHECK(!dtvr::stereo::fsrBestSize(UpscaleMode::ultra, kFsrEye));
    constexpr dtvr::stereo::PictureSize kFsrEvenBalanced{.width = 1676, .height = 1864};
    CHECK(dtvr::stereo::drawnSize(kFsrBalanced, kFsrEye) == std::optional(kFsrEvenBalanced));
}
