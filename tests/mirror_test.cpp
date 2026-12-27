// mirror_test.cpp - the machines' mirrors turned and curved: their glass block, which mirror a picture is of, the
// change of its view-projection and that change in the game's blocks. The scene is built as the game's: an eye at the
// origin, a mirror to its left and ahead, which shows what is behind and to the left, drawn from c - k (c - E').
#include "test.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "common/geometry.h"
#include "common/mod_input.h"
#include "common/settings.h"
#include "stereo/game_camera.h"
#include "stereo/mirror_pass.h"
#include "stereo/mirror_seat.h"
#include "stereo/mirror_turn.h"

using dtvr::Matrix4;
using dtvr::Vector3;
using dtvr::stereo::MirrorGlass;
using dtvr::stereo::MirrorTurn;

namespace {

constexpr double kPixel = 1e-4;  // of the picture's coordinates, -1 to 1
constexpr std::size_t kSize = 4;
constexpr double kThird = 1.0 / 3.0;  // the game's k outside a cab: three times as wide as flat
// The mod has the game draw a mirror five times as wide as it shows it: k a fifth of the k shown.
constexpr double kDrawnThird = kThird / dtvr::kMirrorDrawnWider;
constexpr double kTurn = 10.0;  // degrees of the glass
constexpr double kDegree = std::numbers::pi / 180.0;
constexpr Vector3 kMachineRight{1.0, 0.0, 0.0};  // the machine looks along -z, as the eye

Vector3 unit(const Vector3 &vector) {
    return vector * (1.0 / std::sqrt(dot(vector, vector)));
}

// A left mirror: ahead and to the left of the eye, turned so that it shows what is behind and a little to the left.
MirrorGlass leftGlass() {
    constexpr Vector3 kCentre{-0.9, 0.1, -0.4};
    constexpr Vector3 kNormal{0.45, 0.0, 0.89};
    return {.centre = kCentre, .normal = unit(kNormal)};
}

float &at(Matrix4 &matrix, std::size_t row, std::size_t column) {
    return matrix.at(column * kSize + row);
}

// The game's picture of the glass for an eye at the origin: from c - k (c - E'), looking out of the glass along its
// normal, with the glass as its window (DirtTownVR's notes): a point is where the line from the camera to it goes
// through the glass, in halves of the glass's width and height, and w is its distance ahead.
Matrix4 mirrorViewProjection(const MirrorGlass &glass, double k) {
    constexpr double kHalfWidth = 0.12;  // metres
    constexpr double kHalfHeight = 0.2;
    constexpr double kNear = 0.05;
    const Vector3 &n = glass.normal;
    const Vector3 reflection = n * (2.0 * dot(glass.centre, n));
    const Vector3 camera = glass.centre - (glass.centre - reflection) * k;
    const double distance = dot(n, glass.centre - camera);  // to the glass's plane
    const Vector3 above = unit(Vector3{0.0, 1.0, 0.0} - n * n.y);
    const Vector3 right = cross(n, above);
    const std::array<std::pair<Vector3, double>, 2> axes{{{right, kHalfWidth}, {above, kHalfHeight}}};
    Matrix4 matrix{};
    for (std::size_t row = 0; row < 2; row++) {
        const auto &[axis, half] = axes.at(row);
        const double aside = dot(axis, camera - glass.centre);
        const Vector3 linear = (axis * distance + n * aside) * (1.0 / half);
        at(matrix, row, 0) = static_cast<float>(linear.x);
        at(matrix, row, 1) = static_cast<float>(linear.y);
        at(matrix, row, 2) = static_cast<float>(linear.z);
        at(matrix, row, 3) = static_cast<float>(-dot(linear, camera));
    }
    at(matrix, 2, 3) = static_cast<float>(kNear);  // reversed depth: near / distance
    at(matrix, 3, 0) = static_cast<float>(n.x);
    at(matrix, 3, 1) = static_cast<float>(n.y);
    at(matrix, 3, 2) = static_cast<float>(n.z);
    at(matrix, 3, 3) = static_cast<float>(-dot(n, camera));
    return matrix;
}

std::array<double, kSize> times(const Matrix4 &matrix, const std::array<double, kSize> &point) {
    std::array<double, kSize> result{};
    for (std::size_t row = 0; row < kSize; row++) {
        for (std::size_t k = 0; k < kSize; k++) {
            result.at(row) += static_cast<double>(matrix.at(k * kSize + row)) * point.at(k);
        }
    }
    return result;
}

std::array<double, kSize> homogeneous(const Vector3 &point) {
    return {point.x, point.y, point.z, 1.0};
}

Vector3 place(const std::array<double, kSize> &point) {
    return Vector3{point[0], point[1], point[2]} * (1.0 / point[3]);
}

// Where a point is in the picture.
std::array<double, 2> pixel(const Matrix4 &viewProjection, const Vector3 &point) {
    const std::array<double, kSize> clip = times(viewProjection, homogeneous(point));
    return {clip[0] / clip[3], clip[1] / clip[3]};
}

// The inverse of a matrix, by elimination: as the game gives one in its view block.
Matrix4 inverseOf(const Matrix4 &matrix) {
    std::array<std::array<double, 2 * kSize>, kSize> rows{};
    for (std::size_t row = 0; row < kSize; row++) {
        for (std::size_t column = 0; column < kSize; column++) {
            rows.at(row).at(column) = matrix.at(column * kSize + row);
        }
        rows.at(row).at(kSize + row) = 1.0;
    }
    for (std::size_t pivot = 0; pivot < kSize; pivot++) {
        std::size_t best = pivot;
        for (std::size_t row = pivot + 1; row < kSize; row++) {
            best = std::fabs(rows.at(row).at(pivot)) > std::fabs(rows.at(best).at(pivot)) ? row : best;
        }
        std::swap(rows.at(pivot), rows.at(best));
        const double scale = rows.at(pivot).at(pivot);
        for (double &value : rows.at(pivot)) {
            value /= scale;
        }
        for (std::size_t row = 0; row < kSize; row++) {
            const double factor = row == pivot ? 0.0 : rows.at(row).at(pivot);
            for (std::size_t column = 0; column < 2 * kSize; column++) {
                rows.at(row).at(column) -= factor * rows.at(pivot).at(column);
            }
        }
    }
    Matrix4 inverse{};
    for (std::size_t row = 0; row < kSize; row++) {
        for (std::size_t column = 0; column < kSize; column++) {
            inverse.at(column * kSize + row) = static_cast<float>(rows.at(row).at(kSize + column));
        }
    }
    return inverse;
}

// The glass block with the glass as the first of three mirrors, the others not drawn.
std::vector<float> glassBlock(const MirrorGlass &glass, const Matrix4 &viewProjection) {
    constexpr std::size_t kCentresAt = 48;
    constexpr std::size_t kNormalsAt = 60;
    std::vector<float> block(dtvr::stereo::kGlassBlockFloats, 0.0f);
    std::ranges::copy(viewProjection, block.begin());
    block.at(kCentresAt) = static_cast<float>(glass.centre.x);
    block.at(kCentresAt + 1) = static_cast<float>(glass.centre.y);
    block.at(kCentresAt + 2) = static_cast<float>(glass.centre.z);
    block.at(kCentresAt + 3) = 1.0f;  // drawn
    block.at(kNormalsAt) = static_cast<float>(glass.normal.x);
    block.at(kNormalsAt + 1) = static_cast<float>(glass.normal.y);
    block.at(kNormalsAt + 2) = static_cast<float>(glass.normal.z);
    return block;
}

// What the picture shows through the glass's centre: the direction from the glass to the point the change puts there,
// far away.
Vector3 seenThroughCentre(const MirrorGlass &glass, const dtvr::stereo::MirrorChange &change) {
    constexpr double kFar = 50.0;  // metres beyond the glass
    const Vector3 reflection = glass.normal * (2.0 * dot(glass.centre, glass.normal));
    const Vector3 along = unit(glass.centre - reflection);
    const Vector3 shown = place(times(change.inverse, homogeneous(glass.centre + along * kFar)));
    return unit(shown - glass.centre);
}

// The change of a picture that has one.
dtvr::stereo::MirrorChange changeOf(const Matrix4 &viewProjection, const MirrorGlass &glass, const MirrorTurn &turn) {
    const std::optional<dtvr::stereo::MirrorChange> change =
        dtvr::stereo::mirrorChange(viewProjection, glass, turn, {.right = kMachineRight});
    CHECK(change.has_value());
    return change.value_or(dtvr::stereo::MirrorChange{});
}

double degreesBetween(const Vector3 &lhs, const Vector3 &rhs) {
    return std::acos(std::clamp(dot(lhs, rhs), -1.0, 1.0)) / kDegree;
}

}  // namespace

TEST(the_glass_block_gives_the_mirrors_and_a_picture_is_known_by_its_glass) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 viewProjection = mirrorViewProjection(glass, kDrawnThird);
    const std::vector<float> block = glassBlock(glass, viewProjection);
    const std::optional<dtvr::stereo::MirrorGlasses> read = dtvr::stereo::readGlassBlock(block);
    CHECK(read.has_value());
    const dtvr::stereo::MirrorGlasses glasses = read.value_or(dtvr::stereo::MirrorGlasses{});
    CHECK(glasses.at(0).has_value() && !glasses.at(1) && !glasses.at(2));
    CHECK_NEAR(glasses.at(0).value_or(MirrorGlass{}).centre.x, glass.centre.x, kPixel);
    CHECK(dtvr::stereo::mirrorOf(viewProjection, glasses) == std::optional<std::size_t>(0));
    // The eye's own view looks elsewhere; a block of another size is not the glass's; nor one whose picture does not
    // look out of its glass.
    const Matrix4 ahead = mirrorViewProjection({.centre = glass.centre, .normal = {0.0, 0.0, 1.0}}, 1.0);
    CHECK(!dtvr::stereo::mirrorOf(ahead, glasses));
    CHECK(!dtvr::stereo::readGlassBlock(std::span(block).first(block.size() - 4)));
    std::vector<float> wrong = glassBlock(glass, ahead);
    CHECK(!dtvr::stereo::readGlassBlock(wrong));
}

TEST(a_flat_mirror_not_turned_is_left_alone) {
    const MirrorGlass glass = leftGlass();
    const auto changes = [&glass](double k, const MirrorTurn &turn) {
        return dtvr::stereo::mirrorChange(mirrorViewProjection(glass, k), glass, turn, {.right = kMachineRight})
            .has_value();
    };
    CHECK(!changes(1.0, {}));
    CHECK(changes(kDrawnThird, {}));
    CHECK(changes(1.0, {.right = kTurn}));
    // A picture that is not this glass's, from much farther.
    constexpr double kNotTheGlass = 3.0;
    CHECK(!changes(kNotTheGlass, {}));
}

// The glass looks its points up in the picture as the game drew it: they stay where they were.
TEST(the_curved_mirror_keeps_the_glass_where_the_game_drew_it) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 viewProjection = mirrorViewProjection(glass, kDrawnThird);
    const dtvr::stereo::MirrorChange change = changeOf(viewProjection, glass, {});
    const Matrix4 changed = dtvr::multiply(viewProjection, change.transform);
    const Vector3 across = unit(cross(glass.normal, {0.0, 1.0, 0.0}));
    constexpr double kHalfWidth = 0.12;  // metres
    constexpr double kHalfHeight = 0.2;
    for (const Vector3 &point : {glass.centre, glass.centre + across * kHalfWidth,
                                 glass.centre + Vector3{0.0, kHalfHeight, 0.0} - across * kHalfWidth}) {
        CHECK_NEAR(pixel(changed, point)[0], pixel(viewProjection, point)[0], kPixel);
        CHECK_NEAR(pixel(changed, point)[1], pixel(viewProjection, point)[1], kPixel);
    }
    // And the inverse undoes it.
    constexpr Vector3 kFar{-3.0, 0.5, 8.0};
    const Vector3 far = glass.centre + kFar;
    const Vector3 back = place(times(change.inverse, times(change.transform, homogeneous(far))));
    CHECK_NEAR(back.x, far.x, 1e-3);
    CHECK_NEAR(back.z, far.z, 1e-3);
}

// What the eye sees is a convex mirror's image, from the eye's own reflection as in a flat mirror: a point d in front
// of the glass is seen at f d / (d + f) behind it, f / (d + f) as large, the same from every eye. f: the game's k seen
// from 1 m, k / (1 - k) m.
TEST(the_curved_mirror_is_a_convex_mirror_seen_from_the_eye) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 game = mirrorViewProjection(glass, kDrawnThird);
    const Matrix4 flat = mirrorViewProjection(glass, 1.0);
    const dtvr::stereo::MirrorChange change = changeOf(game, glass, {});
    const Matrix4 changed = dtvr::multiply(game, change.transform);
    const double focal = kThird / (1.0 - kThird);
    constexpr std::array<Vector3, 3> kOffsets{{{1.0, 0.2, 6.0}, {-2.0, -0.5, 15.0}, {0.3, 0.0, 1.5}}};  // metres
    for (const Vector3 &offset : kOffsets) {
        const Vector3 point = glass.centre + offset;
        const double ahead = dot(offset, glass.normal);
        const Vector3 image = glass.centre + offset * (focal / (ahead + focal));
        CHECK_NEAR(pixel(changed, point)[0], pixel(flat, image)[0], kPixel);
        CHECK_NEAR(pixel(changed, point)[1], pixel(flat, image)[1], kPixel);
    }
}

// In One Run the game draws the mirror for one camera between the eyes, and the glass finds its points with that
// picture's matrix for both. Each eye's picture, drawn with that matrix changed for the eye beside the camera, shows it
// through each point of the glass what the picture the game draws for the eye itself shows, changed as in two runs:
// curved, and turned.
TEST(a_mirror_drawn_for_one_camera_is_each_eyes_own) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 between = mirrorViewProjection(glass, kDrawnThird);
    constexpr std::array<Vector3, 2> kEyes{{{-0.032, 0.004, -0.018}, {0.031, -0.004, -0.02}}};  // metres
    constexpr std::array<Vector3, 3> kOffsets{{{1.0, 0.2, 6.0}, {-1.0, -0.5, 15.0}, {0.3, 0.0, 1.5}}};
    std::array<double, 2> aside{};  // where the nearest point is, for each eye
    for (std::size_t i = 0; i < kEyes.size(); i++) {
        const Vector3 &eye = kEyes.at(i);
        for (const MirrorTurn &turn : {MirrorTurn{}, MirrorTurn{.right = kTurn, .up = -kTurn / 2.0}}) {
            const std::optional<dtvr::stereo::MirrorChange> change =
                dtvr::stereo::mirrorChange(between, glass, turn, {.right = kMachineRight, .eyeFromCamera = eye});
            CHECK(change.has_value());
            const Matrix4 picture = dtvr::multiply(between, change.value_or(dtvr::stereo::MirrorChange{}).transform);
            // As in two runs: the world, and so the glass, from the eye.
            const MirrorGlass own{.centre = glass.centre - eye, .normal = glass.normal};
            const Matrix4 ownGame = mirrorViewProjection(own, kDrawnThird);
            const Matrix4 ownPicture = dtvr::multiply(ownGame, changeOf(ownGame, own, turn).transform);
            for (const Vector3 &offset : kOffsets) {
                const std::array<double, 2> seen = pixel(picture, glass.centre + offset);
                const std::array<double, 2> wanted = pixel(ownPicture, own.centre + offset);
                CHECK_NEAR(seen[0], wanted[0], 10.0 * kPixel);
                CHECK_NEAR(seen[1], wanted[1], 10.0 * kPixel);
                aside.at(i) = seen[0];
            }
            // The glass's own points stay where the game's matrix, the glass's for both eyes, finds them: all of them
            // in a glass not turned, its centre in a turned one.
            const Vector3 across = turn.right != 0.0 ? Vector3{} : unit(cross(glass.normal, {0.0, 1.0, 0.0})) * 0.1;
            CHECK_NEAR(pixel(picture, glass.centre + across)[0], pixel(between, glass.centre + across)[0], kPixel);
        }
    }
    constexpr double kApart = 0.05;                  // some pixels of a mirror's 256
    CHECK(std::fabs(aside[0] - aside[1]) > kApart);  // the eyes do not see the same
}

// The Mirror Field of View changes at once in the menu: the game keeps drawing its mirror as wide as at the start, and
// the mod shows the player's share of the game's widening of the moment, widening times the one at the start. A convex
// mirror as wide, or a flat one at 0 %; never wider than the game drew it.
TEST(the_mirrors_width_follows_the_menu_at_once) {
    constexpr double kDrawn = 3.0 * dtvr::kMirrorDrawnWider;  // the game's outside mirror, at its own widening
    CHECK_NEAR(dtvr::stereo::shownWidth(kDrawn, 1.0), 3.0, 1e-12);
    CHECK_NEAR(dtvr::stereo::shownWidth(kDrawn, 2.0), 5.0, 1e-12);  // twice the game's widening: 1 + 2 x 2
    CHECK_NEAR(dtvr::stereo::shownWidth(kDrawn, 0.0), 1.0, 1e-12);  // flat
    CHECK_NEAR(dtvr::stereo::shownWidth(kDrawn, 100.0), kDrawn, 1e-12);
    CHECK_NEAR(dtvr::stereo::shownWidth(2.0, 1.0), 1.0, 1e-12);  // drawn narrower than five times flat
    CHECK_NEAR(dtvr::mirrorWidening(400, 200), 2.0, 1e-12);
    CHECK_NEAR(dtvr::mirrorWidening(0, 50), 0.0, 1e-12);  // drawn at the game's own at least
    CHECK(dtvr::mirrorDrawnPercent(0) == dtvr::kGameMirrorView && dtvr::mirrorDrawnPercent(250) == 250);
    const MirrorGlass glass = leftGlass();
    const Matrix4 game = mirrorViewProjection(glass, kDrawnThird);
    const Matrix4 flat = mirrorViewProjection(glass, 1.0);
    constexpr Vector3 kOffset{1.0, 0.2, 6.0};  // metres from the glass
    const Vector3 point = glass.centre + kOffset;
    const double ahead = dot(kOffset, glass.normal);
    for (const double widening : {0.0, 0.5, 2.0}) {
        const std::optional<dtvr::stereo::MirrorChange> change =
            dtvr::stereo::mirrorChange(game, glass, {}, {.right = kMachineRight, .widening = widening});
        CHECK(change.has_value());
        const Matrix4 changed = dtvr::multiply(game, change.value_or(dtvr::stereo::MirrorChange{}).transform);
        const double k = 1.0 / (1.0 + (1.0 / kThird - 1.0) * widening);
        const Vector3 image = k < 1.0 ? glass.centre + kOffset * ((k / (1.0 - k)) / (ahead + k / (1.0 - k))) : point;
        CHECK_NEAR(pixel(changed, point)[0], pixel(flat, image)[0], kPixel);
        CHECK_NEAR(pixel(changed, point)[1], pixel(flat, image)[1], kPixel);
    }
}

// A turned glass reflects the line of sight to its centre as a real one turned so far would: the turn of the world is
// twice the glass's, about the glass's axis, which turns that line less when it meets the glass at a slant.
TEST(turning_a_mirror_shows_what_a_turned_glass_reflects) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 flat = mirrorViewProjection(glass, 1.0);
    const Vector3 sight = unit(glass.centre);
    const auto reflect = [sight](const Vector3 &normal) {
        return sight - normal * (2.0 * dot(sight, normal));
    };
    const Vector3 before = reflect(glass.normal);
    const Vector3 upright = unit(Vector3{0.0, 1.0, 0.0} - glass.normal * glass.normal.y);
    const Vector3 across = unit(cross(glass.normal, upright));
    // The glass's normal turned either way about an axis of the glass.
    const auto turned = [&glass](const Vector3 &axis, double degrees) {
        const double angle = degrees * kDegree;
        return glass.normal * std::cos(angle) + cross(axis, glass.normal) * std::sin(angle);
    };
    const auto closer = [](const Vector3 &seen, const Vector3 &one, const Vector3 &other) {
        return dot(seen, one) > dot(seen, other) ? one : other;
    };
    const Vector3 rightward = seenThroughCentre(glass, changeOf(flat, glass, {.right = kTurn}));
    const Vector3 rightWanted = closer(rightward, reflect(turned(upright, kTurn)), reflect(turned(upright, -kTurn)));
    CHECK_NEAR(degreesBetween(rightward, rightWanted), 0.0, 0.01);
    CHECK(rightward.x > before.x);  // turned right, it shows more to the right
    const Vector3 upward = seenThroughCentre(glass, changeOf(flat, glass, {.up = kTurn}));
    const Vector3 upWanted = closer(upward, reflect(turned(across, kTurn)), reflect(turned(across, -kTurn)));
    CHECK_NEAR(degreesBetween(upward, upWanted), 0.0, 0.01);
    CHECK(upward.y > before.y);
    const Vector3 leftward = seenThroughCentre(glass, changeOf(flat, glass, {.right = -kTurn}));
    CHECK(leftward.x < before.x);  // and turned left, more to the left
    CHECK_NEAR(degreesBetween(leftward, before), degreesBetween(rightward, before), 0.5);
}

// Each mirror has four keys of its own, the arrows with Ctrl for the left one, Shift for the one in the middle and Alt
// for the right one, all of which the player can change (product owner, 2026-12-23).
TEST(each_mirror_has_four_keys_of_its_own) {
    using dtvr::KeyAction;
    namespace key = dtvr::key;
    namespace modifier = dtvr::modifier;
    const dtvr::ModKeys keys;
    CHECK(keys.of(KeyAction::leftMirrorLeft) == (dtvr::KeyCombo{.key = key::kLeft, .modifiers = modifier::kCtrl}));
    CHECK(keys.of(KeyAction::middleMirrorUp) == (dtvr::KeyCombo{.key = key::kUp, .modifiers = modifier::kShift}));
    CHECK(keys.of(KeyAction::rightMirrorDown) == (dtvr::KeyCombo{.key = key::kDown, .modifiers = modifier::kAlt}));
    CHECK(!keys.padOf(KeyAction::rightMirrorRight).isSet());
    // Ctrl and the left arrow: the left mirror's key, not the arrow alone, which the game looks around with.
    std::array<bool, 512> state{};  // SDL's keyboard state, by scancode
    state.at(key::kLeft) = true;
    state.at(key::kLeftCtrl) = true;
    const dtvr::ActionsDown down = dtvr::actionsDown(keys, {.keys = state.data()});
    CHECK(down.has(KeyAction::leftMirrorLeft) && !down.has(KeyAction::middleMirrorLeft));
    CHECK(dtvr::stereo::turnsAMirror(down));
    state.at(key::kLeftCtrl) = false;
    CHECK(!dtvr::stereo::turnsAMirror(dtvr::actionsDown(keys, {.keys = state.data()})));
    // Each name, in the settings file, is read back.
    dtvr::Settings changed;
    changed.keys.set(KeyAction::middleMirrorLeft, dtvr::KeyCombo{.key = key::kLetterA, .modifiers = modifier::kAlt});
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(read.keys == changed.keys);
    CHECK(dtvr::formatSettings(changed).find("key_middle_mirror_left = ") != std::string::npos);
}

TEST(the_keys_turn_a_mirror_slowly_and_not_too_far) {
    using dtvr::KeyAction;
    using dtvr::stereo::MirrorPlace;
    const auto bitOf = [](KeyAction action) {
        return 1U << static_cast<unsigned>(action);
    };
    constexpr double kFrame = 0.01;  // seconds
    MirrorTurn turn{};
    CHECK(!dtvr::stereo::turnMirror(turn, {}, kFrame, MirrorPlace::left));
    CHECK(dtvr::stereo::turnMirror(turn, {.bits = bitOf(KeyAction::leftMirrorRight)}, kFrame, MirrorPlace::left));
    constexpr double kOneFrame = 0.1;  // degrees: more than 5 a second for 0.01 s
    CHECK(turn.right > 0.0 && turn.right < kOneFrame && turn.up == 0.0);
    // Another mirror's keys leave this one alone.
    CHECK(!dtvr::stereo::turnMirror(turn, {.bits = bitOf(KeyAction::rightMirrorRight)}, kFrame, MirrorPlace::left));
    const dtvr::ActionsDown upAndLeft{.bits = bitOf(KeyAction::middleMirrorUp) | bitOf(KeyAction::middleMirrorLeft)};
    MirrorTurn middle{};
    CHECK(dtvr::stereo::turnMirror(middle, upAndLeft, kFrame, MirrorPlace::centre));
    CHECK(middle.right < 0.0 && middle.up > 0.0);
    constexpr int kFrames = 2000;
    for (int i = 0; i < kFrames; i++) {
        // a long frame counts as 0.1 s
        dtvr::stereo::turnMirror(turn, {.bits = bitOf(KeyAction::leftMirrorDown)}, 1.0, MirrorPlace::left);
    }
    CHECK_NEAR(turn.up, -dtvr::stereo::kMostMirrorTurn, 1e-9);
}

// The view block, the machine parts' block with the view-projection alone and a single object's with it times its
// place: all changed, but the pixels' view-projection, which finds the lights.
TEST(a_mirrors_pass_gets_the_change_in_every_block) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 game = mirrorViewProjection(glass, kDrawnThird);
    const dtvr::stereo::ViewMatrices view{.viewProjection = game, .inverse = inverseOf(game), .view = {}};
    const dtvr::stereo::MirrorChange change = changeOf(game, glass, {.right = kTurn});
    const dtvr::stereo::MirrorPass pass(view, change);
    const Matrix4 changed = dtvr::multiply(game, change.transform);
    constexpr float kFiller = 7.0f;
    constexpr std::size_t kInverseAt = 16;
    std::vector<float> viewBlock(dtvr::stereo::kViewBlockFloats, kFiller);
    std::ranges::copy(game, viewBlock.begin());
    std::ranges::copy(view.inverse, viewBlock.begin() + kInverseAt);
    std::vector<float> pixels = viewBlock;
    CHECK(pass.apply(viewBlock, false) == 2);
    CHECK(std::ranges::equal(std::span(viewBlock).first(kInverseAt), changed));
    CHECK(viewBlock.back() == kFiller);
    CHECK(pass.apply(pixels, true) == 1);
    CHECK(std::ranges::equal(std::span(pixels).first(kInverseAt), game));
    // The parts' 80 bytes.
    constexpr std::size_t kPartsFloats = 20;
    std::vector<float> parts(kPartsFloats, kFiller);
    std::ranges::copy(game, parts.begin());
    CHECK(pass.apply(parts, false) == 1 && std::ranges::equal(std::span(parts).first(kInverseAt), changed));
    // An object's 240 bytes: its place turned and moved, then the product.
    Matrix4 object{};
    constexpr float kCos = 0.866f;
    constexpr float kSin = 0.5f;
    object = {kCos, 0.0f, -kSin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, kSin, 0.0f, kCos, 0.0f, -1.0f, 0.0f, 2.0f, 1.0f};
    constexpr std::size_t kSingleFloats = 60;
    std::vector<float> single(kSingleFloats, kFiller);
    std::ranges::copy(dtvr::multiply(game, object), single.begin());
    std::ranges::copy(object, single.begin() + kInverseAt);
    CHECK(pass.apply(single, false) == 1);
    const Matrix4 wanted = dtvr::multiply(changed, object);
    for (std::size_t i = 0; i < kInverseAt; i++) {
        CHECK_NEAR(single.at(i), wanted.at(i), 1e-3 * (1.0 + std::fabs(wanted.at(i))));
    }
    CHECK(std::ranges::equal(std::span(single).subspan(kInverseAt, kInverseAt), object));
}

// The game cuts off what is behind its glass's plane in the picture: with the glass turned, what is behind the turned
// glass, and nothing in front of it, as a real turned mirror shows. Here just beside the glass, where a turn of 15
// degrees puts them on the other side of the glass's own plane.
TEST(a_turned_mirror_cuts_off_what_is_behind_the_turned_glass) {
    constexpr double kTurned = 15.0;    // degrees
    constexpr double kAside = 0.4;      // metres along the glass from its centre
    constexpr double kOffGlass = 0.03;  // metres in front of the turned glass, and behind it
    const MirrorGlass glass = leftGlass();
    const Vector3 upright = unit(Vector3{0.0, 1.0, 0.0} - glass.normal * glass.normal.y);
    const Vector3 sight = unit(glass.centre);
    // The glass turned to the left: the way that shows more to the left.
    const auto turnedBy = [&glass, &upright](double degrees) {
        const double angle = degrees * kDegree;
        return glass.normal * std::cos(angle) + cross(upright, glass.normal) * std::sin(angle);
    };
    const auto shownX = [&sight](const Vector3 &normal) {
        return (sight - normal * (2.0 * dot(sight, normal))).x;
    };
    const Vector3 turned =
        shownX(turnedBy(kTurned)) < shownX(turnedBy(-kTurned)) ? turnedBy(kTurned) : turnedBy(-kTurned);
    const Vector3 across = unit(cross(turned, upright));  // along the turned glass
    for (const double k : {1.0, kDrawnThird}) {
        const dtvr::stereo::MirrorChange change = changeOf(mirrorViewProjection(glass, k), glass, {.right = -kTurned});
        for (const double way : {1.0, -1.0}) {
            const Vector3 beside = glass.centre + across * (kAside * way);
            const Vector3 inFront = beside + turned * kOffGlass;
            const Vector3 behind = beside - turned * kOffGlass;
            const auto glassSide = [&glass, &change](const Vector3 &point) {
                return dot(place(times(change.transform, homogeneous(point))) - glass.centre, glass.normal);
            };
            CHECK(glassSide(inFront) > 0.0);
            CHECK(glassSide(behind) < 0.0);
        }
    }
}

// The pickup's left mirror and its inside one look out nearly the same way: by that alone a turn of the machine since
// the last frame took the left mirror's picture for the inside one's (product owner, 2026-12-23: "the left mirror
// display also the center mirror image"). The whole matrix holds where each glass is, and tells them apart.
TEST(a_mirrors_picture_is_known_by_its_whole_matrix) {
    constexpr double kOneDegree = std::numbers::pi / 180.0;
    constexpr Vector3 kInsideCentre{0.48, 0.1, -0.6};  // metres from the eye, as the log of the pickup says
    const MirrorGlass left = leftGlass();
    const Vector3 turned =
        unit(Vector3{left.normal.x * std::cos(kOneDegree) + left.normal.z * std::sin(kOneDegree), left.normal.y,
                     left.normal.z * std::cos(kOneDegree) - left.normal.x * std::sin(kOneDegree)});
    MirrorGlass inside{.centre = kInsideCentre, .normal = turned};
    MirrorGlass leftDrawn = left;
    leftDrawn.viewProjection = mirrorViewProjection(left, kDrawnThird);
    inside.viewProjection = mirrorViewProjection(inside, kDrawnThird);
    const dtvr::stereo::MirrorGlasses glasses{leftDrawn, inside, std::nullopt};
    // This frame the machine has turned a degree: the left mirror's picture looks out as the inside one did.
    const Matrix4 leftNow = mirrorViewProjection({.centre = left.centre, .normal = turned}, kDrawnThird);
    const Vector3 looks = unit({leftNow.at(3), leftNow.at(7), leftNow.at(11)});
    CHECK(dot(looks, inside.normal) > dot(looks, left.normal));  // the way alone picks the inside one
    CHECK(dtvr::stereo::mirrorOf(leftNow, glasses) == std::optional<std::size_t>(0));
    CHECK(dtvr::stereo::mirrorOf(inside.viewProjection, glasses) == std::optional<std::size_t>(1));
    // A picture from somewhere else altogether is of neither.
    const Matrix4 elsewhere = mirrorViewProjection({.centre = left.centre * 3.0, .normal = left.normal}, kDrawnThird);
    CHECK(!dtvr::stereo::mirrorOf(elsewhere, glasses));
}

// The mirrors' keys are kept from the game only while they turn mirrors: Shift, the game's run key, and the arrows
// reach the game on foot, behind a machine, in a menu, with plain mirrors and where no mirror is drawn.
TEST(the_mirror_keys_are_the_games_but_in_a_cab_with_mirrors) {
    CHECK(dtvr::stereo::mirrorKeysTurn(true, true, true, true));
    CHECK(!dtvr::stereo::mirrorKeysTurn(false, true, true, true));  // the game's own mirrors
    CHECK(!dtvr::stereo::mirrorKeysTurn(true, false, true, true));  // on foot, behind the machine, no seat found
    CHECK(!dtvr::stereo::mirrorKeysTurn(true, true, false, true));  // a machine the mod does not know
    CHECK(!dtvr::stereo::mirrorKeysTurn(true, true, true, false));  // no mirror drawn
}

// A mirror's place is told from where the view stands without the head's moves: leaning towards the left mirror does
// not make it the middle one (review of 2026-12-23).
TEST(a_mirrors_place_is_told_from_the_seat_not_the_leaning_head) {
    constexpr Vector3 kRight{1.0, 0.0, 0.0};
    constexpr Vector3 kLeftMirror{-0.7, 0.1, -0.5};    // from the seat's eye place, metres
    constexpr Vector3 kLeaned{-0.2, 0.0, 0.0};         // the head leaned 20 cm to the left
    constexpr Vector3 kMiddleMirror{0.35, 0.2, -0.6};  // inside the cab
    const MirrorGlass seen{.centre = kLeftMirror - kLeaned, .normal = {0.0, 0.0, 1.0}};  // from the leaned eye
    CHECK(dtvr::stereo::placeOf(seen, kRight) == dtvr::stereo::MirrorPlace::centre);     // what it was taken for
    CHECK(dtvr::stereo::placeOf(seen, kRight, kLeaned) == dtvr::stereo::MirrorPlace::left);
    const MirrorGlass inside{.centre = kMiddleMirror - kLeaned, .normal = {0.0, 0.0, 1.0}};
    CHECK(dtvr::stereo::placeOf(inside, kRight, kLeaned) == dtvr::stereo::MirrorPlace::centre);
    const MirrorGlass right{.centre = {1.6, 0.1, -0.5}, .normal = {0.0, 0.0, 1.0}};
    CHECK(dtvr::stereo::placeOf(right, kRight) == dtvr::stereo::MirrorPlace::right);
}

// The glass is known from the eye's last scene, a frame old: while the machine turns, the picture is drawn for the
// glass as it is now. The last glass turned to the normal in the picture's view-projection gives the same picture as
// the glass now; as it was, a side mirror turned out 10 degrees was 5 % of its picture off at a third of a degree.
TEST(a_mirror_follows_the_machine_turning_since_the_last_frame) {
    const MirrorGlass last = leftGlass();
    const auto turned = [](const Vector3 &point, double degrees, bool aboutUp) {
        const double angle = degrees * kDegree;
        const double cosine = std::cos(angle);
        const double sine = std::sin(angle);
        if (aboutUp) {
            return Vector3{(point.x * cosine) + (point.z * sine), point.y, (-point.x * sine) + (point.z * cosine)};
        }
        return Vector3{point.x, (point.y * cosine) - (point.z * sine), (point.y * sine) + (point.z * cosine)};
    };
    constexpr double kFrameTurn = 0.3;  // degrees: 30 degrees a second at 100 frames a second
    constexpr MirrorTurn kOut{.right = -kTurn};
    const Vector3 far = last.centre + Vector3{-5.0, 0.5, 20.0};
    for (const bool aboutUp : {true, false}) {
        const MirrorGlass now{.centre = turned(last.centre, kFrameTurn, aboutUp),
                              .normal = turned(last.normal, kFrameTurn, aboutUp)};
        const Matrix4 viewProjection = mirrorViewProjection(now, kDrawnThird);
        const Matrix4 right = dtvr::multiply(viewProjection, changeOf(viewProjection, now, kOut).transform);
        const MirrorGlass found = dtvr::stereo::glassNow(last, viewProjection);
        const Matrix4 followed = dtvr::multiply(viewProjection, changeOf(viewProjection, found, kOut).transform);
        const Matrix4 stale = dtvr::multiply(viewProjection, changeOf(viewProjection, last, kOut).transform);
        // About the up axis exactly; pitching, the shortest turn of the normal is not quite the machine's.
        constexpr double kNear = 2e-3;  // of the picture's -1 to 1
        CHECK_NEAR(pixel(followed, far)[0], pixel(right, far)[0], kNear);
        CHECK_NEAR(pixel(followed, far)[1], pixel(right, far)[1], kNear);
        constexpr double kStaleOff = 0.01;  // the stale glass's picture is well off
        CHECK(std::fabs(pixel(stale, far)[0] - pixel(right, far)[0]) > kStaleOff ||
              std::fabs(pixel(stale, far)[1] - pixel(right, far)[1]) > kStaleOff);
    }
    // Another mirror's picture, or one far off: the last glass as it was.
    const MirrorGlass other{.centre = last.centre, .normal = turned(last.normal, 20.0, true)};
    const MirrorGlass kept = dtvr::stereo::glassNow(last, mirrorViewProjection(other, kDrawnThird));
    CHECK(kept.normal.x == last.normal.x && kept.centre.z == last.centre.z);
}

// With the game's own cab camera the player looks around, leans and looks over the shoulder with that camera itself:
// each mirror stays the left, the middle or the right one, as it is placed from the seat (product owner, 2026-12-24: a
// mirror's picture changed as the middle of the screen crossed it).
TEST(the_games_cab_camera_looking_around_changes_no_mirrors_place) {
    using dtvr::stereo::MirrorPlace;
    constexpr double kHeading = 0.7;  // radians, of the machine in the world
    constexpr Vector3 kSeatPlace{120.0, 8.0, -340.0};
    constexpr Vector3 kEyes{0.0, 1.2, 0.1};  // the head from the seat, in its axes, metres
    constexpr std::array<Vector3, 3> kMirrors{
        {{-1.2, 1.2, -0.6}, {0.2, 1.6, -0.7}, {1.2, 1.2, -0.6}}};  // from the seat, in its axes, metres
    constexpr std::array<Vector3, 4> kLeans{{{}, {-0.4, -0.05, -0.1}, {0.4, -0.05, 0.1}, {0.0, 0.1, -0.3}}};
    const dtvr::Pose seat{.place = kSeatPlace, .turn = dtvr::aboutUp(kHeading)};
    dtvr::stereo::MirrorSeat mirrorSeat;
    CHECK(!mirrorSeat.known());
    constexpr int kMostYaw = 120;  // degrees
    constexpr int kStep = 10;
    for (const Vector3 &lean : kLeans) {
        for (int yaw = -kMostYaw; yaw <= kMostYaw; yaw += kStep) {
            const Vector3 eye = seat.place + rotate(seat.turn, kEyes + lean);
            mirrorSeat.frame(seat, eye);
            CHECK(mirrorSeat.known());
            // The camera's own right, which the mirrors were placed by before: it turns with the player.
            const Vector3 cameraRight =
                rotate(dtvr::aboutUp(kHeading + static_cast<double>(yaw) * kDegree), {1.0, 0.0, 0.0});
            bool cameraPlacesAll = true;
            for (std::size_t i = 0; i < kMirrors.size(); i++) {
                const MirrorGlass glass{.centre = seat.place + rotate(seat.turn, kMirrors.at(i)) - eye,
                                        .normal = rotate(seat.turn, {0.0, 0.0, 1.0})};
                const auto place = static_cast<MirrorPlace>(i);
                CHECK(dtvr::stereo::placeOf(glass, mirrorSeat.right(), eye - mirrorSeat.eyes()) == place);
                cameraPlacesAll = cameraPlacesAll && dtvr::stereo::placeOf(glass, cameraRight) == place;
            }
            constexpr int kFar = 90;
            CHECK(std::abs(yaw) < kFar || !cameraPlacesAll);
        }
    }
}

// On a slope the eyes are above the seat along the machine, not along the world: a machine that leans 20 degrees has
// them 40 cm aside of the seat.
TEST(the_mirrors_are_placed_from_the_eyes_of_a_leaning_machine) {
    constexpr double kLean = 20.0 * kDegree;
    const dtvr::Pose seat{.place = {5.0, 1.0, 5.0}, .turn = dtvr::aboutBack(kLean)};
    constexpr Vector3 kEyes{0.0, 1.2, 0.0};
    dtvr::stereo::MirrorSeat mirrorSeat;
    const Vector3 eye = seat.place + rotate(seat.turn, kEyes);
    mirrorSeat.frame(seat, eye);
    CHECK_NEAR(mirrorSeat.eyes().x, eye.x, kPixel);
    CHECK_NEAR(mirrorSeat.eyes().y, eye.y, kPixel);
    CHECK_NEAR(mirrorSeat.right().y, 0.0, kPixel);
}

// A frame without the seat keeps the machine's right and the eyes where they were from the camera; out of the cab
// nothing is known, and no mirror is turned then.
TEST(the_mirrors_keep_their_place_while_the_seat_is_missed) {
    const dtvr::Pose seat{.place = {10.0, 0.0, 0.0}, .turn = dtvr::aboutUp(1.0)};
    constexpr Vector3 kCamera{10.2, 1.2, 0.0};
    constexpr Vector3 kDriven{3.0, 0.0, 1.0};  // the machine's way since, metres
    dtvr::stereo::MirrorSeat mirrorSeat;
    mirrorSeat.frame(seat, kCamera);
    const Vector3 right = mirrorSeat.right();
    const Vector3 eyes = mirrorSeat.eyes();
    mirrorSeat.frame(std::nullopt, kCamera + kDriven);
    CHECK(mirrorSeat.known());
    CHECK_NEAR(mirrorSeat.right().x, right.x, kPixel);
    CHECK_NEAR(mirrorSeat.eyes().x, eyes.x + kDriven.x, kPixel);
    CHECK_NEAR(mirrorSeat.eyes().z, eyes.z + kDriven.z, kPixel);
    mirrorSeat.leave();
    CHECK(!mirrorSeat.known());
    mirrorSeat.frame(std::nullopt, kCamera);
    CHECK(!mirrorSeat.known());
}
