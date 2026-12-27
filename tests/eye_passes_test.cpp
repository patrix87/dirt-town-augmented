// eye_passes_test.cpp - the unit tests of telling the eye's passes from the shared ones by their images' sizes.
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include "stereo/eye_passes.h"
#include "stereo/game_camera.h"
#include "test.h"

namespace {

using dtvr::stereo::ImageSize;
using dtvr::stereo::PassKind;

constexpr ImageSize kScene{.width = 2848, .height = 3168};  // a Valve Index's eye at 100 %

}  // namespace

TEST(the_scene_and_its_halves_are_of_the_eye_within_a_pixel) {
    CHECK(dtvr::stereo::isEyeSized(kScene, kScene));
    CHECK(dtvr::stereo::isEyeSized({.width = 1424, .height = 1584}, kScene));
    CHECK(dtvr::stereo::isEyeSized({.width = 1425, .height = 1583}, kScene));   // rounded up or down
    CHECK(dtvr::stereo::isEyeSized({.width = 44, .height = 49}, kScene));       // a 64th
    CHECK(!dtvr::stereo::isEyeSized({.width = 22, .height = 24}, kScene));      // a 128th: past the halvings
    CHECK(!dtvr::stereo::isEyeSized({.width = 1424, .height = 3168}, kScene));  // halved one way only
    CHECK(!dtvr::stereo::isEyeSized({.width = 4096, .height = 4096}, kScene));  // a shadow map
    CHECK(!dtvr::stereo::isEyeSized({.width = 256, .height = 256}, kScene));    // a probe
    CHECK(!dtvr::stereo::isEyeSized(kScene, {}));
}

TEST(halvings_under_eight_pixels_are_not_told_apart) {
    constexpr ImageSize kSmall{.width = 100, .height = 110};               // the fake headset's eye
    CHECK(dtvr::stereo::isEyeSized({.width = 12, .height = 13}, kSmall));  // an eighth
    CHECK(!dtvr::stereo::isEyeSized({.width = 6, .height = 6}, kSmall));
    CHECK(!dtvr::stereo::isEyeSized({.width = 1, .height = 1}, kSmall));  // a 1 x 1 picture of the brightness
}

TEST(a_pass_is_the_eyes_by_a_colour_image_or_a_depth_of_the_scenes_size) {
    const std::array<ImageSize, 2> scene{kScene, kScene};
    CHECK(dtvr::stereo::passKind(scene, kScene, kScene) == PassKind::eye);
    CHECK(dtvr::stereo::passKind(scene, std::nullopt, kScene) == PassKind::eye);  // a pass over the whole picture
    const std::array<ImageSize, 1> bloom{ImageSize{.width = 356, .height = 396}};
    CHECK(dtvr::stereo::passKind(bloom, std::nullopt, kScene) == PassKind::eye);
    CHECK(dtvr::stereo::passKind({}, kScene, kScene) == PassKind::eye);  // the depth alone, of the scene's size
}

TEST(shadows_probes_and_mirrors_are_not_the_eyes) {
    CHECK(dtvr::stereo::passKind({}, ImageSize{.width = 4096, .height = 4096}, kScene) == PassKind::shared);
    // A depth alone of a half of the scene's size is shared: the halvings are for pictures.
    CHECK(dtvr::stereo::passKind({}, ImageSize{.width = 1424, .height = 1584}, kScene) == PassKind::shared);
    const std::array<ImageSize, 1> probe{ImageSize{.width = 256, .height = 256}};
    CHECK(dtvr::stereo::passKind(probe, std::nullopt, kScene) == PassKind::shared);
    const std::array<ImageSize, 1> mirror{ImageSize{.width = 1024, .height = 1024}};
    CHECK(dtvr::stereo::passKind(mirror, ImageSize{.width = 1024, .height = 1024}, kScene) == PassKind::mirror);
}

TEST(an_image_of_the_eye_is_halved_as_often_at_another_size) {
    constexpr ImageSize kEye{.width = 2468, .height = 2740};
    constexpr ImageSize kWindow{.width = 3840, .height = 2160};
    CHECK(dtvr::stereo::resized(kEye, kEye, kWindow) == kWindow);
    constexpr ImageSize kEighth{.width = 308, .height = 342};
    constexpr ImageSize kWindowsEighth{.width = 480, .height = 270};
    CHECK(dtvr::stereo::resized(kEighth, kEye, kWindow) == kWindowsEighth);
    CHECK(!dtvr::stereo::resized({.width = 256, .height = 256}, kEye, kWindow));  // a mirror's
    constexpr ImageSize kTiny{.width = 40, .height = 4};                          // never less than a pixel
    constexpr ImageSize kTinysEighth{.width = 5, .height = 1};
    CHECK(dtvr::stereo::resized(kEighth, kEye, kTiny) == kTinysEighth);
}

TEST(the_games_passes_get_the_sizes_of_the_pictures_they_read) {
    constexpr ImageSize kEye{.width = 2468, .height = 2740};
    constexpr ImageSize kWindow{.width = 3840, .height = 2160};
    constexpr std::size_t kFirst = dtvr::stereo::kPictureSizesAt;
    constexpr float kWidth = 2468.0f;
    std::array<float, dtvr::stereo::kViewBlockFloats> block{};
    block.fill(kWidth);  // everything around them is left
    constexpr std::array<float, 10> kGiven{2468.0f, 2740.0f, 1234.0f, 1370.0f, 256.0f,
                                           256.0f,  0.0f,    0.0f,    154.0f,  171.0f};
    constexpr std::array<float, 10> kWanted{3840.0f, 2160.0f, 1920.0f, 1080.0f, 256.0f,
                                            256.0f,  0.0f,    0.0f,    240.0f,  135.0f};
    std::ranges::copy(kGiven, block.begin() + kFirst);
    dtvr::stereo::resizePictures(block, kEye, kWindow);
    CHECK(std::ranges::equal(kWanted, std::span(block).subspan(kFirst, kWanted.size())));
    CHECK(block[kFirst - 1] == kWidth && block[kFirst + kWanted.size()] == kWidth);
    std::array<float, 4> small{kWidth, kWidth, kWidth, kWidth};  // not a view block
    dtvr::stereo::resizePictures(small, kEye, kWindow);
    CHECK(small[0] == kWidth);
}
