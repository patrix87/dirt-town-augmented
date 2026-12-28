// stereo_test.cpp - the maths of the stereo view: an eye's camera and matrices, and replacing the game's matrices.
#include "test.h"
#include <algorithm>
#include <array>
#include <iterator>
#include <numbers>
#include <span>
#include <vector>
#include "stereo/eye_camera.h"
#include "common/shadow_fit.h"
#include "stereo/game_camera.h"
#include "stereo/hidden_mesh.h"
#include "stereo/mirror_crop.h"
#include "stereo/outline_tags.h"
#include "stereo/outline_choices.h"
#include "stereo/outline_shaders.h"
#include "stereo/steady_camera.h"

using dtvr::EyeView;
using dtvr::Matrix4;
using dtvr::Vector3;
using dtvr::stereo::GameCamera;

namespace {

constexpr double kTolerance = 1e-4;
constexpr double kQuarterTurn = std::numbers::pi * 0.5;
constexpr float kFiller = 7.0f;  // what is in a block of constants besides the view
constexpr std::size_t kInverseAt = 16;
constexpr std::size_t kViewAt = 48;

constexpr GameCamera kCamera{.position = {100.0, 20.0, -300.0, 0.0},
                             .yaw = 0.0f,
                             .pitch = -0.4f,
                             .fovDegrees = 55.0f,
                             .roll = 0.0f,
                             .nearM = 0.5f,
                             .farM = 1000.0f,
                             .padding = {}};
constexpr EyeView kEye{.position = {}, .orientation = {}, .left = -1.2, .right = 0.9, .up = 1.1, .down = -1.0};

GameCamera gameCamera(float yaw) {
    GameCamera camera = kCamera;
    camera.yaw = yaw;
    return camera;
}

EyeView eyeAt(Vector3 position, const dtvr::Rotation &orientation) {
    EyeView eye = kEye;
    eye.position = position;
    eye.orientation = orientation;
    return eye;
}

// What the game makes of its camera.
constexpr dtvr::stereo::DepthRange kDepth{.scale = 0.5 / 999.5, .offset = 500.0 / 999.5};

dtvr::stereo::ViewMatrices matricesOf(const dtvr::stereo::EyeCamera &eye) {
    return dtvr::stereo::eyeMatrices(eye, kDepth);
}

// A point relative to the camera, through a matrix and the division by w.
std::array<double, 4> project(const Matrix4 &matrix, const std::array<double, 4> &point) {
    std::array<double, 4> result{};
    for (std::size_t row = 0; row < 4; row++) {
        for (std::size_t column = 0; column < 4; column++) {
            result.at(row) += static_cast<double>(matrix.at(column * 4 + row)) * point.at(column);
        }
    }
    const double w = result[3];
    for (double &value : result) {
        value /= w;
    }
    return result;
}

}  // namespace

TEST(eye_looks_with_the_game_and_stands_beside_it) {
    // The game looks along +x (a quarter turn to the right); the head is level and 3 cm to the right of the origin.
    const auto eye =
        dtvr::stereo::eyeCamera(gameCamera(static_cast<float>(kQuarterTurn)), {}, eyeAt({0.03, 0.0, 0.0}, {}), 1.5);
    CHECK_NEAR(eye.camera.yaw, kQuarterTurn, kTolerance);
    CHECK_NEAR(eye.camera.pitch, kCamera.pitch, kTolerance);  // the room tilts with the game's camera
    CHECK_NEAR(eye.camera.position[0], 100.0, kTolerance);
    CHECK_NEAR(eye.camera.position[2], -299.97, kTolerance);  // right of +x is +z
}

TEST(recenter_makes_the_head_the_game_camera) {
    const auto turned = dtvr::aboutUp(0.7) * dtvr::aboutRight(0.2);
    const EyeView left = eyeAt({1.0, 1.5, 2.0}, turned);
    const auto origin = dtvr::stereo::originAt(left, left);
    const auto eye = dtvr::stereo::eyeCamera(gameCamera(0.3f), origin, left, 1.5);
    CHECK_NEAR(eye.camera.yaw, 0.3, kTolerance);
    CHECK_NEAR(eye.camera.pitch, kCamera.pitch + 0.2, kTolerance);
    CHECK_NEAR(eye.camera.position[1], 20.0, kTolerance);
}

TEST(eye_edges_and_depth_fall_on_the_edges_of_the_image) {
    const auto eye = dtvr::stereo::eyeCamera(gameCamera(0.0f), {}, eyeAt({}, {}), 1.5);
    const auto tilt = dtvr::aboutRight(kCamera.pitch);
    const Vector3 corner = dtvr::rotate(tilt, {-1.2 * 0.5, 1.1 * 0.5, -0.5});
    const auto nearCorner = project(matricesOf(eye).viewProjection, {corner.x, corner.y, corner.z, 1.0});
    CHECK_NEAR(nearCorner[0], -1.0, kTolerance);
    CHECK_NEAR(nearCorner[1], 1.0, kTolerance);
    CHECK_NEAR(nearCorner[2], 1.0, kTolerance);  // reversed depth: 1 at the near plane
    const Vector3 ahead = dtvr::rotate(tilt, {0.0, 0.0, -1000.0});
    const auto farPoint = project(matricesOf(eye).viewProjection, {ahead.x, ahead.y, ahead.z, 1.0});
    CHECK_NEAR(farPoint[2], 0.0, kTolerance);
}

TEST(eye_inverse_undoes_its_view) {
    const auto eye =
        dtvr::stereo::eyeCamera(gameCamera(1.0f), {}, eyeAt({}, dtvr::aboutUp(0.5) * dtvr::aboutRight(0.3)), 1.5);
    const auto ahead = dtvr::rotate(dtvr::aboutUp(-1.0) * dtvr::aboutUp(0.5) * dtvr::aboutRight(0.3), {1.0, 2.0, -9.0});
    const auto image = project(matricesOf(eye).viewProjection, {ahead.x, ahead.y, ahead.z, 1.0});
    const auto back = project(matricesOf(eye).inverse, image);
    constexpr double kLoose = 1e-2;
    CHECK_NEAR(back[0], ahead.x, kLoose);
    CHECK_NEAR(back[1], ahead.y, kLoose);
    CHECK_NEAR(back[2], ahead.z, kLoose);
}

TEST(eye_culling_covers_the_whole_view_whatever_the_heading) {
    for (const float yaw : {-3.0f, -1.0f, 0.0f, 1.0f, 3.0f}) {
        const auto level = dtvr::stereo::eyeCamera(gameCamera(yaw), {}, eyeAt({}, {}), 1.5);
        constexpr double kEyeDegrees = 95.5;  // 1.1 up, and as much down
        constexpr double kMostMargin = 5.0;
        CHECK_NEAR(level.camera.fovDegrees, kEyeDegrees + kMostMargin * 0.5, kMostMargin * 0.5);
    }
}

TEST(eye_leans_with_the_game) {
    constexpr float kYaw = 0.8f;
    constexpr float kLean = 0.25f;
    GameCamera leaning = gameCamera(kYaw);
    leaning.roll = kLean;
    const auto eye = dtvr::stereo::eyeCamera(leaning, {}, eyeAt({}, {}), 1.5);
    CHECK_NEAR(eye.camera.roll, leaning.roll, kTolerance);
    CHECK_NEAR(eye.camera.yaw, leaning.yaw, kTolerance);  // looking ahead, a lean does not change the direction
    CHECK_NEAR(eye.camera.pitch, leaning.pitch, kTolerance);
    const auto tilted = dtvr::stereo::eyeCamera(leaning, {}, eyeAt({}, dtvr::aboutBack(0.1)), 1.5);
    CHECK_NEAR(tilted.camera.roll, leaning.roll + 0.1, kTolerance);
}

TEST(outlines_are_on_whole_pixels_and_fainter_below_one) {
    constexpr double kGameWidth = 2.91;  // pixels, the game's for a picture 2240 pixels high (the product owner's log)
    constexpr double kScale = 0.35;      // a Valve Index
    const auto width = [](double game, double scale, double share) {
        return dtvr::stereo::outlineWidth(game, scale, share);
    };
    // In a headset all of it is about a pixel: a pixel wide, and the player's share is the line's strength.
    CHECK_NEAR(width(kGameWidth, kScale, 0.25).pixels, 1.0, kTolerance);
    CHECK_NEAR(width(kGameWidth, kScale, 0.25).strength, 0.255, 0.001);  // 0.25 of 1.02 pixels
    CHECK_NEAR(width(kGameWidth, kScale, 0.5).strength, 0.509, 0.001);
    CHECK_NEAR(width(kGameWidth, kScale, 0.01).strength, 0.0102, 0.0001);  // faint, but there
    CHECK_NEAR(width(kGameWidth, kScale, 1.0).pixels, 1.0, kTolerance);    // 1.02: one pixel, all of it
    CHECK_NEAR(width(kGameWidth, kScale, 1.0).strength, 1.0, kTolerance);
    CHECK_NEAR(width(kGameWidth * 2.0, kScale, 1.0).pixels, 2.0, kTolerance);  // 2.04
    // On the desktop, the game's view: 2.91 is 3 pixels, nearly all of their strength; 1.46 one pixel, all of it.
    CHECK_NEAR(width(kGameWidth, 1.0, 1.0).pixels, 3.0, kTolerance);
    CHECK_NEAR(width(kGameWidth, 1.0, 1.0).strength, 0.97, kTolerance);
    CHECK_NEAR(width(kGameWidth, 1.0, 0.5).pixels, 1.0, kTolerance);
    CHECK_NEAR(width(kGameWidth, 1.0, 0.5).strength, 1.0, kTolerance);
    CHECK(width(kGameWidth, kScale, 0.0).pixels == 0.0);  // none, as the player asked
    CHECK(width(kGameWidth, kScale, 0.0).strength == 0.0);
}

TEST(each_type_of_outline_has_its_width_and_its_choices_in_two_numbers) {
    constexpr double kGameWidth = 5.82;  // pixels: a picture 4480 pixels high
    constexpr double kScale = 0.35;
    constexpr int kLittle = 40;  // percent: 0.81 pixels, so one, 0.81 strong
    dtvr::ModeSettings settings;
    settings.outlineInk = 0;
    settings.outlineMachines = 0;
    settings.outlineNature = 0;
    settings.outlineSticks = 0;
    settings.outlineWhite = kLittle;
    settings.outlineColour = dtvr::kMostOutline;  // 2.04 pixels: two, all of it
    const dtvr::stereo::OutlineWidths widths = dtvr::stereo::outlineWidths(kGameWidth, kScale, settings);
    CHECK(widths.ink.pixels == 0.0 && widths.white.pixels == 1.0 && widths.colour.pixels == 2.0);
    CHECK(widths.sticks.pixels == 0.0 && widths.machines.pixels == 0.0 && widths.nature.pixels == 0.0);

    // As outline.hlsl takes it apart: a mark, then 4 bits each for the widths of the white edge, the coloured
    // highlights, the ink around grade sticks, on machines and on the ground and nature, then the bit of things
    // tagged.
    constexpr float kMark = 8388608.0f;
    constexpr float kNext = 16.0f;
    constexpr float kTagged = 1048576.0f;
    constexpr float kMostWidth = 15.0f;  // pixels: a width has 4 bits
    CHECK(dtvr::stereo::outlineChoices(widths, false) == kMark + 1.0f + kNext * 2.0f);
    constexpr double kSticks = 3.0;  // pixels
    constexpr double kMachines = 4.0;
    constexpr double kNature = 5.0;
    constexpr dtvr::stereo::OutlineWidths kEach{.ink = {.pixels = 1.0, .strength = 1.0},
                                                .sticks = {.pixels = kSticks, .strength = 1.0},
                                                .machines = {.pixels = kMachines, .strength = 1.0},
                                                .nature = {.pixels = kNature, .strength = 1.0},
                                                .white = {.pixels = 2.0 * kMostWidth, .strength = 1.0},
                                                .colour = {}};
    CHECK(dtvr::stereo::outlineChoices(kEach, false) ==
          kMark + kMostWidth + kNext * kNext * static_cast<float>(kSticks + kNext * (kMachines + kNext * kNature)));
    // Machines tagged: the game made a pipeline that scales their normals, whatever the widths.
    CHECK(dtvr::stereo::outlineChoices(widths, true) == kMark + 1.0f + kNext * 2.0f + kTagged);
    // The largest number is whole in a float.
    constexpr dtvr::stereo::OutlineWidth kWidest{.pixels = kMostWidth, .strength = 1.0};
    constexpr dtvr::stereo::OutlineWidths kMost{
        .ink = kWidest, .sticks = kWidest, .machines = kWidest, .nature = kWidest, .white = kWidest, .colour = kWidest};
    const float most = dtvr::stereo::outlineChoices(kMost, true);
    constexpr float kWholeUpTo = 16777216.0f;  // 2^24: every whole number below it is a float
    CHECK(most < kWholeUpTo && most == std::floor(most));

    // The strengths: 4 bits each for the ink on everything else, the white edge, the coloured highlights, the ink
    // around grade sticks, on machines and on the ground and nature, 16 less sixteenths of the line; all of it is 0,
    // and so is a type of no width.
    CHECK(dtvr::stereo::outlineStrengths(kMost) == 0.0f);
    // The white edge 0.81 strong: 13 sixteenths, so 3; the coloured highlights all of it, 0.
    constexpr float kWhiteLess = 3.0f;
    CHECK(dtvr::stereo::outlineStrengths(widths) == kNext * kWhiteLess);
    constexpr dtvr::stereo::OutlineWidth kFaintest{.pixels = 1.0, .strength = 0.001};  // a sixteenth, the least
    constexpr dtvr::stereo::OutlineWidths kFaint{.ink = kFaintest,
                                                 .sticks = kFaintest,
                                                 .machines = kFaintest,
                                                 .nature = kFaintest,
                                                 .white = kFaintest,
                                                 .colour = kFaintest};
    constexpr float kAllFaint = 16777215.0f;  // 2^24 - 1: every type 15, whole in a float
    CHECK(dtvr::stereo::outlineStrengths(kFaint) == kAllFaint);
    // No shader of the game reads the floats they are in, and the game's view block has them.
    CHECK(dtvr::stereo::kOutlineChoicesAt < dtvr::stereo::kViewBlockFloats);
    CHECK(dtvr::stereo::kOutlineStrengthsAt < dtvr::stereo::kViewBlockFloats);
}

TEST(the_outline_shader_is_swapped_only_for_the_games_known_one) {
    constexpr std::size_t kGameSize = 12220;  // bytes, of the game's shaders/outline_fs.dxil
    constexpr std::array<std::uint8_t, 20> kStart{0x44, 0x58, 0x42, 0x43, 0x96, 0xA7, 0xC0, 0x2A, 0x3D, 0xAD,
                                                  0xC0, 0x7E, 0x1B, 0xDA, 0x2D, 0xEB, 0x6A, 0x5B, 0xFB, 0x18};
    std::vector<std::uint8_t> game(kGameSize, 0);
    std::ranges::copy(kStart, game.begin());
    CHECK(dtvr::stereo::isGameOutlineShader(game));
    game.back() = 1;  // Direct3D refuses it then; the checksum is what the mod goes by
    game.at(kStart.size() - 1) ^= 1U;
    CHECK(!dtvr::stereo::isGameOutlineShader(game));  // another build's
    CHECK(!dtvr::stereo::isGameOutlineShader(std::span(game).first(kStart.size())));
    CHECK(!dtvr::stereo::isGameOutlineShader({}));

    // The mod's own is a container of DXIL code, and not the game's.
    const std::span<const std::uint8_t> code = dtvr::stereo::outlineShader();
    CHECK(code.size() > kStart.size() && std::ranges::equal(code.first(4), std::span(kStart).first(4)));
    CHECK(!dtvr::stereo::isGameOutlineShader(code));
}

TEST(the_picture_is_smaller_in_a_wider_view) {
    // The game's view is 55 degrees high, 1.04 in tangents; the eye's is 2.1.
    constexpr double kExpected = 1.0411 / 2.1;
    CHECK_NEAR(dtvr::stereo::pictureScale(kCamera, kEye), kExpected, kTolerance);
    constexpr double kNarrow = 0.2;
    EyeView narrow = kEye;
    narrow.up = kNarrow;
    narrow.down = -kNarrow;
    CHECK_NEAR(dtvr::stereo::pictureScale(kCamera, narrow), 1.0, kTolerance);  // never wider than the game's
}

TEST(view_block_is_recognised_and_replaced) {
    const auto eye = dtvr::stereo::eyeCamera(gameCamera(0.4f), {}, eyeAt({}, {}), 1.5);
    const auto otherEye = dtvr::stereo::eyeCamera(gameCamera(2.0f), {}, eyeAt({}, {}), 1.5);
    const auto mine = matricesOf(eye);
    const auto other = matricesOf(otherEye);
    std::vector<float> block(dtvr::stereo::kViewBlockFloats, kFiller);
    std::ranges::copy(mine.viewProjection, block.begin());
    std::ranges::copy(mine.inverse, block.begin() + kInverseAt);
    std::ranges::copy(mine.view, block.begin() + kViewAt);

    const auto read = dtvr::stereo::readViewBlock(block);
    CHECK(read && dtvr::stereo::isViewOf(*read, eye.camera));
    CHECK(read && !dtvr::stereo::isViewOf(*read, otherEye.camera));
    const auto rolled = dtvr::stereo::eyeCamera(gameCamera(0.4f), {}, eyeAt({}, {0.0, 0.0, 0.1, 0.995}), 1.5);
    CHECK(dtvr::stereo::isViewOf(matricesOf(rolled), eye.camera));
    CHECK_NEAR(dtvr::stereo::depthRange(mine).scale, kDepth.scale, kTolerance);
    CHECK_NEAR(dtvr::stereo::depthRange(mine).offset, kDepth.offset, kTolerance);

    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(block) == 2);
    const auto replaced = dtvr::stereo::readViewBlock(block);
    CHECK(replaced && replaced->inverse == other.inverse && replaced->view == other.view);
    CHECK(block[kInverseAt * 2] == kFiller && block.back() == kFiller);  // the rest of the block is untouched
}

TEST(the_games_fxaa_is_left_out_of_a_view_block) {
    constexpr float kOn = 1.0f;
    constexpr float kStale = -3.0f;
    std::vector<float> block(dtvr::stereo::kViewBlockFloats, kFiller);
    block[dtvr::stereo::kFxaaSwitchAt] = kOn;
    std::vector<float> out(block.size(), kStale);
    CHECK(dtvr::stereo::withoutFxaa(block, out, false));
    CHECK(out[dtvr::stereo::kFxaaSwitchAt] == 0.0f && block[dtvr::stereo::kFxaaSwitchAt] == kOn);
    out[dtvr::stereo::kFxaaSwitchAt] = kOn;
    CHECK(out == block);  // the rest is the game's
    // A block that has the eye's view in it already keeps it.
    std::vector<float> replaced(block.size(), kStale);
    CHECK(dtvr::stereo::withoutFxaa(block, replaced, true));
    CHECK(replaced[dtvr::stereo::kFxaaSwitchAt] == 0.0f && replaced.front() == kStale && replaced.back() == kStale);
    // Off already, as on the game's Low settings: nothing to do, and nothing copied.
    block[dtvr::stereo::kFxaaSwitchAt] = 0.0f;
    std::vector<float> untouched(block.size(), kStale);
    CHECK(!dtvr::stereo::withoutFxaa(block, untouched, false) && untouched.front() == kStale);
    // Not a view block, or no room for it.
    const std::vector<float> other(dtvr::stereo::kViewBlockFloats - 4, kOn);
    CHECK(!dtvr::stereo::withoutFxaa(other, untouched, false));
    block[dtvr::stereo::kFxaaSwitchAt] = kOn;
    CHECK(!dtvr::stereo::withoutFxaa(block, std::span(untouched).first(4), false));
}

TEST(a_view_block_counts_the_texels_of_shadow_maps_of_twice_the_size) {
    using dtvr::stereo::kCloudTexelsAt;
    using dtvr::stereo::kShadowTexelAt;
    constexpr float kClouds = 512.0f;
    std::vector<float> block(dtvr::stereo::kViewBlockFloats, kFiller);
    std::vector<float> out(block.size());
    CHECK(!dtvr::stereo::forTwiceTheTexels(block, out));  // an update made the maps of another size
    block[kShadowTexelAt] = dtvr::stereo::kShadowTexel;
    block[kCloudTexelsAt] = kClouds;
    CHECK(dtvr::stereo::countsShadowTexels(block));
    CHECK(dtvr::stereo::forTwiceTheTexels(block, out));
    CHECK(out[kShadowTexelAt] == dtvr::stereo::kShadowTexel / 2.0f && out[kCloudTexelsAt] == kClouds * 2.0f);
    CHECK(std::ranges::count(out, kFiller) == std::ssize(out) - 2);  // the rest is the game's
    CHECK(dtvr::stereo::forTwiceTheTexels(block, block) && block == out);
    CHECK(!dtvr::stereo::forTwiceTheTexels(block, block));  // not twice
    CHECK(!dtvr::stereo::countsShadowTexels(std::span(block).first(block.size() - 4)));
}

// The game puts the middle of its sharp shadow map 60 m ahead of where its camera looks, half the map's width: with a
// level look the player stood on its edge (product owner, 2026-12-27).
TEST(the_sharp_shadows_are_all_around_the_player) {
    constexpr float kExtent = 120.0f;
    constexpr float kBack = 2.0f * kExtent;
    constexpr std::array<double, 3> kStands{1000.0, 12.0, -300.0};
    const dtvr::ShadowFit games{.centre = {1000.0, 12.0, -360.0}, .extentM = kExtent, .texels = dtvr::kSunMapTexels};
    CHECK(dtvr::isSunMap(kExtent, kBack, dtvr::kSunMapTexels));
    constexpr float kMachineExtent = 8.0f;
    constexpr float kMachineBack = 30.0f;
    constexpr float kCoarseExtent = 600.0f;
    CHECK(!dtvr::isSunMap(kMachineExtent, kMachineBack, dtvr::kSunMapTexels));
    CHECK(!dtvr::isSunMap(kCoarseExtent, 2.0f * kCoarseExtent, 1024));
    const dtvr::ShadowFit same = dtvr::wantedFit(games, kStands, {});
    CHECK(same.centre == games.centre && same.extentM == kExtent && same.texels == games.texels);
    const dtvr::ShadowFit around = dtvr::wantedFit(games, kStands, {.aroundPlayer = true, .twice = false});
    CHECK(around.centre == kStands && around.extentM == kExtent && around.texels == games.texels);
    // Twice the size: more of the ground, with texels as large as the game's.
    const dtvr::ShadowFit both = dtvr::wantedFit(games, kStands, {.aroundPlayer = true, .twice = true});
    CHECK(both.centre == kStands);
    CHECK(both.extentM / static_cast<float>(both.texels) == kExtent / static_cast<float>(games.texels));
    CHECK(both.extentM == 2.0f * kExtent);
}

TEST(blocks_without_the_view_are_not_copied) {
    const auto mine = matricesOf(dtvr::stereo::eyeCamera(gameCamera(0.4f), {}, eyeAt({}, {}), 1.5));
    const auto other = matricesOf(dtvr::stereo::eyeCamera(gameCamera(2.0f), {}, eyeAt({}, {}), 1.5));
    constexpr float kUntouched = -7.0f;
    const std::vector<float> block(dtvr::stereo::kViewBlockFloats, kFiller);
    std::vector<float> out(block.size(), kUntouched);
    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(block, out) == 0);
    CHECK(std::ranges::all_of(out, [](float value) { return value == kUntouched; }));
    std::vector<float> withView = block;
    std::ranges::copy(mine.viewProjection, withView.begin());
    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(withView, out) == 1);
    CHECK(out.back() == kFiller &&
          std::ranges::equal(std::span(out).first(other.viewProjection.size()), other.viewProjection));
    CHECK(std::ranges::equal(std::span(withView).first(mine.viewProjection.size()), mine.viewProjection));
}

TEST(pixels_find_their_lights_in_the_view_of_the_game) {
    const auto mine = matricesOf(dtvr::stereo::eyeCamera(gameCamera(0.4f), {}, eyeAt({}, {}), 1.5));
    const auto other = matricesOf(dtvr::stereo::eyeCamera(gameCamera(2.0f), {}, eyeAt({}, {}), 1.5));
    std::vector<float> block(dtvr::stereo::kViewBlockFloats, kFiller);
    std::ranges::copy(mine.viewProjection, block.begin());
    std::ranges::copy(mine.inverse, block.begin() + kInverseAt);
    std::ranges::copy(mine.view, block.begin() + kViewAt);
    CHECK(dtvr::stereo::ViewReplacement(mine, other).applyForPixels(block) == 2);
    const auto holds = [&block](std::size_t place, const Matrix4 &matrix) {
        return std::ranges::equal(std::span(block).subspan(place, matrix.size()), matrix);
    };
    CHECK(holds(0, mine.viewProjection));
    CHECK(holds(kInverseAt, other.inverse));
    CHECK(holds(kViewAt, other.view));
}

TEST(object_matrices_move_to_the_other_view) {
    const auto mine = matricesOf(dtvr::stereo::eyeCamera(gameCamera(0.4f), {}, eyeAt({}, {}), 1.5));
    const auto other = matricesOf(dtvr::stereo::eyeCamera(
        gameCamera(0.6f), {}, eyeAt({}, dtvr::aboutRight(0.2) * dtvr::Rotation{0.0, 0.0, 0.1, 0.995}), 1.5));
    Matrix4 object = dtvr::rotationMatrix(dtvr::aboutUp(1.0) * dtvr::aboutRight(0.5));
    constexpr std::array<float, 3> kPlace{12.0f, -3.0f, -40.0f};
    std::ranges::copy(kPlace, object.end() - 4);
    const Matrix4 wanted = dtvr::multiply(other.viewProjection, object);

    // As the game gives it: the product, then the object's own matrix.
    std::vector<float> block;
    std::ranges::copy(dtvr::multiply(mine.viewProjection, object), std::back_inserter(block));
    std::ranges::copy(object, std::back_inserter(block));
    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(block) == 1);
    for (std::size_t i = 0; i < wanted.size(); i++) {
        constexpr double kLoose = 1e-3;
        CHECK_NEAR(block[i], wanted.at(i), kLoose);
        CHECK(block[i + wanted.size()] == object.at(i));
    }
}

TEST(the_games_draws_are_told_by_their_pixel_shader) {
    using dtvr::stereo::OutlineTag;
    CHECK(dtvr::stereo::outlineTagOf("part_fs") == OutlineTag::machine);
    CHECK(dtvr::stereo::outlineTagOf("mesh_glass_paint_over_fs") == OutlineTag::machine);
    CHECK(dtvr::stereo::outlineTagOf("terrain_fs") == OutlineTag::nature);
    CHECK(dtvr::stereo::outlineTagOf("tree_fade_fs") == OutlineTag::nature);
    CHECK(dtvr::stereo::outlineTagOf("water_patch_culvert_fs") == OutlineTag::nature);
    CHECK(dtvr::stereo::outlineTagOf("mesh_fs") == OutlineTag::none);  // buildings, poles, wheels: not known yet
    CHECK(dtvr::stereo::outlineTagOf("outline_fs") == OutlineTag::none);
    CHECK(dtvr::stereo::outlineTagOf("part_vs") == OutlineTag::none);
    CHECK(dtvr::stereo::outlineTagOf("") == OutlineTag::none);

    // outline.hlsl makes a machine's normal whole again: kMachineScale there; exact in a float.
    constexpr float kMachineWhole = 64.0f;
    CHECK(dtvr::stereo::kMachineScale * kMachineWhole == 1.0f);
}

TEST(objects_in_a_mirrors_picture_stay_in_its_view) {
    const auto mine = matricesOf(dtvr::stereo::eyeCamera(gameCamera(0.4f), {}, eyeAt({}, {}), 1.5));
    const auto other = matricesOf(dtvr::stereo::eyeCamera(gameCamera(0.6f), {}, eyeAt({}, {}), 1.5));
    // A mirror 1.2 m to the left, facing right: its camera has the game's projection, and looks from the eye's place
    // reflected in the glass, through a reflection of the world (x to -x about the glass).
    Matrix4 reflection = dtvr::rotationMatrix({});
    constexpr float kGlassX = -1.2f;
    constexpr std::size_t kAcrossX = 0;  // column 0, row 0
    constexpr std::size_t kMoveX = 12;   // column 3, row 0
    reflection.at(kAcrossX) = -1.0f;
    reflection.at(kMoveX) = 2.0f * kGlassX;
    const Matrix4 mirror = dtvr::multiply(mine.viewProjection, reflection);
    Matrix4 object = dtvr::rotationMatrix(dtvr::aboutUp(1.0));
    constexpr std::array<float, 3> kPlace{3.0f, -1.0f, 8.0f};
    std::ranges::copy(kPlace, object.end() - 4);
    const Matrix4 drawn = dtvr::multiply(mirror, object);

    std::vector<float> block(drawn.begin(), drawn.end());
    std::ranges::copy(object, std::back_inserter(block));
    const std::vector<float> asDrawn = block;
    // It looks like the view times an object's place: in the camera's picture it would move to the eye's view.
    std::vector<float> changed = block;
    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(changed) == 1);
    // In the mirror's own picture it stays, and so does the rest.
    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(block, dtvr::stereo::Picture::otherCamera) == 0);
    CHECK(block == asDrawn);
    // The camera's own view is still the eye's there.
    std::vector<float> view(dtvr::stereo::kViewBlockFloats, kFiller);
    std::ranges::copy(mine.viewProjection, view.begin());
    CHECK(dtvr::stereo::ViewReplacement(mine, other).apply(view, dtvr::stereo::Picture::otherCamera) == 1);
}

TEST(camera_is_told_from_other_memory) {
    CHECK(dtvr::stereo::plausible(gameCamera(0.0f)));
    CHECK(!dtvr::stereo::plausible(GameCamera{}));
    GameCamera odd = gameCamera(0.0f);
    odd.pitch = 2.0f;
    CHECK(!dtvr::stereo::plausible(odd));
}

TEST(level_horizon_takes_out_the_lean) {
    GameCamera leaning = kCamera;
    leaning.yaw = 1.0f;
    leaning.roll = 0.5f;
    const GameCamera outside = dtvr::stereo::withLevelHorizon(leaning, false);
    CHECK(outside.roll == 0.0f && outside.pitch == leaning.pitch && outside.yaw == leaning.yaw);
    const GameCamera cab = dtvr::stereo::withLevelHorizon(leaning, true);
    CHECK(cab.roll == 0.0f && cab.pitch == 0.0f && cab.yaw == leaning.yaw);

    // The player's own head still tilts the view.
    const auto eye = dtvr::stereo::eyeCamera(cab, {}, eyeAt({}, dtvr::aboutBack(0.1)), 1.5);
    CHECK_NEAR(eye.camera.roll, 0.1, kTolerance);
}

TEST(cab_view_ignores_a_short_change) {
    constexpr int kShort = 20;  // frames at 100 per second
    constexpr int kLong = 50;
    constexpr float kCabNear = 0.05f;  // metres
    constexpr float kOutsideNear = 0.3f;
    GameCamera inside = kCamera;
    inside.nearM = kCabNear;
    GameCamera outside = kCamera;
    outside.nearM = kOutsideNear;
    dtvr::stereo::CabView view;
    int frame = 0;
    const auto after = [&](int frames, const GameCamera &camera) {
        bool inCab = false;
        for (int i = 0; i < frames; i++) {
            constexpr double kFrameTime = 0.01;  // seconds
            frame++;
            inCab = view.update(camera, frame * kFrameTime);
        }
        return inCab;
    };
    CHECK(!after(1, outside));
    CHECK(after(1, inside));  // at once
    CHECK(after(kShort, outside));
    CHECK(after(kShort, inside));
    CHECK(after(kShort, outside));  // the first change does not count any more
    CHECK(!after(kLong, outside));
}

// The lenses' hidden area lands in the eye's picture where the eye's own projection puts the same points.
TEST(hidden_area_is_where_the_eye_projects_it) {
    constexpr float kNear = 1.0f;
    const std::array<dtvr::ViewPoint, 3> points{{{-1.2f, 1.1f}, {0.9f, -1.0f}, {0.3f, 0.2f}}};
    const std::vector<dtvr::stereo::MaskVertex> vertices = dtvr::stereo::maskVertices(points, kEye, kNear);
    CHECK(vertices.size() == points.size());
    CHECK_NEAR(vertices[0].x, -1.0, kTolerance);  // the left and the top edge
    CHECK_NEAR(vertices[0].y, 1.0, kTolerance);
    CHECK_NEAR(vertices[1].x, 1.0, kTolerance);  // the right and the bottom edge
    CHECK_NEAR(vertices[1].y, -1.0, kTolerance);
    const dtvr::stereo::EyeCamera eye{.camera = kCamera, .view = kEye, .worldFromEye = {}, .drawnFrom = {}};
    const std::array<double, 4> projected =
        project(matricesOf(eye).viewProjection, {points[2].x, points[2].y, -1.0, 1.0});
    CHECK_NEAR(vertices[2].x, projected[0], kTolerance);
    CHECK_NEAR(vertices[2].y, projected[1], kTolerance);
    CHECK(vertices[2].depth == kNear);
    // An eye without a view has no picture to hide anything of.
    CHECK(dtvr::stereo::maskVertices(points, EyeView{}, kNear).empty());
}

// The near end of the depth range is told by what the game clears depth to and how its pipelines test it.
TEST(nearest_depth_follows_the_game) {
    using dtvr::stereo::nearestDepth;
    constexpr dtvr::stereo::DepthTests kReversed{.greater = 12, .less = 1};
    constexpr dtvr::stereo::DepthTests kForward{.greater = 0, .less = 7};
    constexpr float kInside = 0.5f;
    CHECK(nearestDepth(0.0f, kReversed) == 1.0f);
    CHECK(nearestDepth(1.0f, kForward) == 0.0f);
    CHECK(!nearestDepth(0.0f, kForward));  // the pipelines say otherwise
    CHECK(!nearestDepth(1.0f, kReversed));
    CHECK(!nearestDepth(0.0f, {}));  // no pipeline tests depth yet
    CHECK(!nearestDepth(kInside, kReversed));
}

// A Valve Index eye, 2848 x 3168 pixels with uneven edges (its runtime's tangents), in a 16:9 window.
TEST(mirror_shows_the_eye_in_the_windows_shape) {
    constexpr std::uint32_t kEyeWidth = 2848;
    constexpr std::uint32_t kEyeHeight = 3168;
    constexpr std::uint32_t kWindowWidth = 3840;
    constexpr std::uint32_t kWindowHeight = 2160;
    const dtvr::EyeView eye{.position = {}, .orientation = {}, .left = -1.39, .right = 0.98, .up = 1.11, .down = -1.11};
    const dtvr::stereo::PictureRect crop =
        dtvr::stereo::mirrorCrop(kEyeWidth, kEyeHeight, kWindowWidth, kWindowHeight, eye);
    CHECK(crop.width == kEyeWidth && crop.x == 0);
    constexpr std::uint32_t kHeight = 1602;  // 2848 * 9 / 16
    CHECK(crop.height == kHeight);
    CHECK(crop.y == (kEyeHeight - kHeight) / 2);  // the eye's up and down are even: in the middle
    const dtvr::EyeView wide{.position = {}, .orientation = {}, .left = -1.0, .right = 1.0, .up = 0.5, .down = -0.5};
    constexpr std::uint32_t kSquare = 1000;
    const dtvr::stereo::PictureRect sides = dtvr::stereo::mirrorCrop(kSquare * 2, kSquare, kSquare, kSquare, wide);
    CHECK(sides.width == kSquare && sides.height == kSquare && sides.x == kSquare / 2 && sides.y == 0);
    const dtvr::EyeView looksDown{
        .position = {}, .orientation = {}, .left = -1.0, .right = 1.0, .up = 0.1, .down = -1.9};
    const dtvr::stereo::PictureRect low = dtvr::stereo::mirrorCrop(kSquare, kSquare * 2, kSquare, kSquare, looksDown);
    CHECK(low.y == 0);  // straight ahead near the top: the part stays inside
    const dtvr::stereo::PictureRect same =
        dtvr::stereo::mirrorCrop(kWindowWidth, kWindowHeight, kWindowWidth, kWindowHeight, eye);
    CHECK(same.x == 0 && same.y == 0 && same.width == kWindowWidth && same.height == kWindowHeight);
}

// The flat game's picture as an eye: the game's camera seen straight ahead, at its field of view; its line of sight is
// where the camera looks.
TEST(the_flat_picture_is_the_games_camera_seen_straight_ahead) {
    constexpr float kFov = 60.0f;  // degrees upright
    constexpr double kAspect = 16.0 / 9.0;
    constexpr double kHalfTurn = std::numbers::pi;
    GameCamera camera{};
    camera.fovDegrees = kFov;
    camera.yaw = static_cast<float>(kQuarterTurn);  // looking along +x
    const dtvr::stereo::EyeCamera eye = dtvr::stereo::flatEye(camera, kAspect);
    const double upward = std::tan(static_cast<double>(kFov) * kHalfTurn / 360.0);
    CHECK_NEAR(eye.view.up, upward, kTolerance);
    CHECK_NEAR(eye.view.down, -upward, kTolerance);
    CHECK_NEAR(eye.view.right, upward * kAspect, kTolerance);
    CHECK_NEAR(dtvr::stereo::pictureScale(camera, eye.view), 1.0, kTolerance);
    const dtvr::AimRay sight = dtvr::stereo::cameraRay(camera);
    CHECK_NEAR(sight.direction.x, 1.0, kTolerance);
    CHECK_NEAR(sight.direction.z, 0.0, kTolerance);
    const Vector3 ahead = dtvr::rotate(eye.worldFromEye, dtvr::kForward);
    CHECK_NEAR(ahead.x, 1.0, kTolerance);
}

// All of an eye on the monitor, for a recording: in its own shape, in the middle, as large as fits.
TEST(all_of_the_eye_fits_in_the_window_in_its_own_shape) {
    constexpr dtvr::stereo::PictureRect kWindow{.x = 10, .y = 20, .width = 1920, .height = 1080};
    const dtvr::stereo::PictureRect tall = dtvr::stereo::wholeInside(2848, 3168, kWindow);
    CHECK(tall.height == kWindow.height && tall.y == kWindow.y);
    constexpr std::uint32_t kShown = 971;  // 1080 * 2848 / 3168
    CHECK(tall.width == kShown && tall.x == kWindow.x + (kWindow.width - kShown) / 2);
    const dtvr::stereo::PictureRect wide = dtvr::stereo::wholeInside(3000, 1000, kWindow);
    constexpr std::uint32_t kLow = 640;
    CHECK(wide.width == kWindow.width && wide.x == kWindow.x && wide.height == kLow);
    CHECK(wide.y == kWindow.y + (kWindow.height - kLow) / 2);
    const dtvr::stereo::PictureRect same = dtvr::stereo::wholeInside(3840, 2160, kWindow);
    CHECK(same.x == kWindow.x && same.y == kWindow.y && same.width == kWindow.width && same.height == kWindow.height);
    const dtvr::stereo::PictureRect none = dtvr::stereo::wholeInside(0, 0, kWindow);
    CHECK(none.width == kWindow.width && none.height == kWindow.height);
}

// The Streamer View: from the middle of the head, as it is turned, with the game's own field of view in the window's
// shape, all of it inside what the game's camera sees.
TEST(the_streamer_view_is_the_heads_in_the_windows_shape) {
    constexpr double kFov = 60.0;
    constexpr dtvr::stereo::PictureShapes kShapes{.shape = 16.0 / 9.0, .aspect = 0.9};
    constexpr double kRadians = std::numbers::pi / 360.0;  // of half an angle, per degree
    constexpr double kOutward = 0.1;                       // radians: each eye's picture is turned away from the other
    constexpr double kLean = 0.3;
    constexpr double kHalfEyeDistance = 0.032;
    constexpr double kEyeOutside = 1.2;  // tangents of what an eye sees, to the outside, and up and down
    constexpr double kEyeUp = 1.1;
    constexpr dtvr::Vector3 kHead{1.0, 1.6, -0.5};
    const dtvr::Rotation head = dtvr::aboutUp(0.5) * dtvr::aboutRight(-0.2) * dtvr::aboutBack(kLean);
    const auto eyeAt = [&](double side) {
        return EyeView{.position = kHead + dtvr::rotate(head, {kHalfEyeDistance * side, 0.0, 0.0}),
                       .orientation = head * dtvr::aboutUp(-kOutward * side),
                       .left = -kEyeOutside,
                       .right = 1.0,
                       .up = kEyeUp,
                       .down = -kEyeUp};
    };
    const EyeView seen = dtvr::stereo::headView(eyeAt(-1.0), eyeAt(1.0), kFov, kShapes);
    CHECK_NEAR(seen.position.x, kHead.x, kTolerance);
    CHECK_NEAR(seen.position.y, kHead.y, kTolerance);
    CHECK_NEAR(seen.position.z, kHead.z, kTolerance);
    for (const dtvr::Vector3 axis : {dtvr::Vector3{1.0, 0.0, 0.0}, dtvr::Vector3{0.0, 1.0, 0.0}}) {
        const dtvr::Vector3 apart = dtvr::rotate(seen.orientation, axis) - dtvr::rotate(head, axis);
        CHECK_NEAR(dtvr::dot(apart, apart), 0.0, kTolerance);
    }
    CHECK_NEAR(seen.up, std::tan(kFov * kRadians), kTolerance);
    CHECK_NEAR(seen.right, seen.up * kShapes.shape, kTolerance);
    CHECK(seen.left == -seen.right && seen.down == -seen.up);
    // A window far wider than high: its shape, and no more than the game can draw.
    constexpr dtvr::stereo::PictureShapes kVeryWide{.shape = 30.0, .aspect = 0.9};
    const EyeView wide = dtvr::stereo::headView(eyeAt(-1.0), eyeAt(1.0), kFov, kVeryWide);
    CHECK_NEAR(wide.right, wide.up * kVeryWide.shape, kTolerance);
    const dtvr::stereo::EyeCamera drawn =
        dtvr::stereo::eyeCamera(GameCamera{}, dtvr::TrackingOrigin{}, wide, kVeryWide.aspect);
    constexpr double kWidest = 170.0;
    CHECK_NEAR(static_cast<double>(drawn.camera.fovDegrees), kWidest, 1e-3);
}

// Both eyes on the monitor: each in half of the window, side by side, covering all of it.
TEST(both_eyes_share_the_window_side_by_side) {
    constexpr std::uint32_t kLeft = 10;
    constexpr std::uint32_t kTop = 20;
    constexpr std::uint32_t kWidth = 1921;  // odd
    constexpr std::uint32_t kHeight = 1080;
    const std::array<dtvr::stereo::PictureRect, 2> halves = dtvr::stereo::windowHalves(kLeft, kTop, kWidth, kHeight);
    CHECK(halves[0].x == kLeft && halves[0].y == kTop && halves[0].height == kHeight);
    CHECK(halves[1].x == halves[0].x + halves[0].width && halves[1].y == kTop && halves[1].height == kHeight);
    CHECK(halves[0].width + halves[1].width == kWidth && halves[1].width - halves[0].width == 1);
}
