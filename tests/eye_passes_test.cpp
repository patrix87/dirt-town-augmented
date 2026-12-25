// eye_passes_test.cpp - the unit tests of telling the eye's passes from the shared ones by their images' sizes.
#include <array>
#include <optional>
#include "stereo/eye_passes.h"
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
