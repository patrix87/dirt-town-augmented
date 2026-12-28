// mirror_test.cpp - the machines' mirrors turned and curved: where the game is to draw each from, the change of its
// picture's view-projection and that change in the game's blocks. The scene is built as the game's: an eye at the
// origin, a mirror to its left and ahead, which shows what is behind and to the left, drawn from c - k (c - E').
#include "test.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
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
#include "stereo/mirror_cone.h"
#include "stereo/mirror_fit.h"
#include "stereo/mirror_pass.h"
#include "stereo/mirror_rota.h"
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
// Drawn from nearer the glass than shown, as the mod has the game do for a turned mirror.
constexpr double kDrawnThird = kThird / 5.0;
constexpr double kWide = 1.0 / kThird;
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

// Where the game draws its picture from: c - k (c - E').
Vector3 cameraOf(const MirrorGlass &glass, double k) {
    const Vector3 reflection = glass.normal * (2.0 * dot(glass.centre, glass.normal));
    return glass.centre - (glass.centre - reflection) * k;
}

float &at(Matrix4 &matrix, std::size_t row, std::size_t column) {
    return matrix.at(column * kSize + row);
}

constexpr double kHalfWidth = 0.12;  // metres, of the glass
constexpr double kHalfHeight = 0.2;

// The game's picture of the glass from a camera behind it, looking out of the glass along its normal, with the glass as
// its window (DirtTownVR's notes): a point is where the line from the camera to it goes through the glass, in halves of
// the glass's width and height, and w is its distance ahead.
Matrix4 pictureFrom(const MirrorGlass &glass, const Vector3 &camera) {
    constexpr double kNear = 0.05;
    const Vector3 &n = glass.normal;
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

// The same from where the game has the camera, for an eye at the origin.
Matrix4 mirrorViewProjection(const MirrorGlass &glass, double k) {
    return pictureFrom(glass, cameraOf(glass, k));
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

// What the picture shows through the glass's centre: the direction from the glass to the point the change puts there,
// far away.
Vector3 seenThroughCentre(const MirrorGlass &glass, const dtvr::stereo::MirrorChange &change) {
    constexpr double kFar = 50.0;  // metres beyond the glass
    const Vector3 reflection = glass.normal * (2.0 * dot(glass.centre, glass.normal));
    const Vector3 along = unit(glass.centre - reflection);
    const Vector3 shown = place(times(change.inverse, homogeneous(glass.centre + along * kFar)));
    return unit(shown - glass.centre);
}

// The change of a picture drawn from there, shown this wide, for an eye at the origin.
dtvr::stereo::MirrorChange changeOf(const MirrorGlass &glass, double k, const MirrorTurn &turn, double width = kWide) {
    const std::optional<dtvr::stereo::MirrorChange> change =
        dtvr::stereo::mirrorChange(glass, cameraOf(glass, k), turn, {.right = kMachineRight}, width, {});
    CHECK(change.has_value());
    return change.value_or(dtvr::stereo::MirrorChange{});
}

double degreesBetween(const Vector3 &lhs, const Vector3 &rhs) {
    return std::acos(std::clamp(dot(lhs, rhs), -1.0, 1.0)) / kDegree;
}

}  // namespace

TEST(a_flat_mirror_not_turned_is_left_alone) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 flat = mirrorViewProjection(glass, 1.0);
    const Matrix4 changed = dtvr::multiply(flat, changeOf(glass, 1.0, {}, 1.0).transform);
    const Vector3 far = glass.centre + Vector3{-3.0, 0.5, 8.0};
    CHECK_NEAR(pixel(changed, far)[0], pixel(flat, far)[0], kPixel);
    CHECK_NEAR(pixel(changed, far)[1], pixel(flat, far)[1], kPixel);
    // Seen from behind, or drawn from in front, it is no picture of the glass.
    const dtvr::stereo::MirrorTurns turns{.right = kMachineRight};
    const Vector3 behind = glass.centre - glass.normal;
    CHECK(!dtvr::stereo::mirrorChange(glass, cameraOf(glass, 1.0), {}, turns, kWide, behind));
    CHECK(!dtvr::stereo::mirrorChange(glass, glass.centre + glass.normal, {}, turns, kWide, {}));
}

// The glass looks its points up in the picture as the game drew it: they stay where they were.
TEST(the_curved_mirror_keeps_the_glass_where_the_game_drew_it) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 viewProjection = mirrorViewProjection(glass, kDrawnThird);
    const dtvr::stereo::MirrorChange change = changeOf(glass, kDrawnThird, {});
    const Matrix4 changed = dtvr::multiply(viewProjection, change.transform);
    const Vector3 across = unit(cross(glass.normal, {0.0, 1.0, 0.0}));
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
    const dtvr::stereo::MirrorChange change = changeOf(glass, kDrawnThird, {});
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
            const std::optional<dtvr::stereo::MirrorChange> change = dtvr::stereo::mirrorChange(
                glass, cameraOf(glass, kDrawnThird), turn, {.right = kMachineRight}, kWide, eye);
            CHECK(change.has_value());
            const Matrix4 picture = dtvr::multiply(between, change.value_or(dtvr::stereo::MirrorChange{}).transform);
            // As in two runs: the world, and so the glass, from the eye.
            const MirrorGlass own{.centre = glass.centre - eye, .normal = glass.normal};
            const Matrix4 ownGame = mirrorViewProjection(own, kDrawnThird);
            const Matrix4 ownPicture = dtvr::multiply(ownGame, changeOf(own, kDrawnThird, turn).transform);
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

// The Mirror Field of View changes at once in the menu: the player's share of the game's widening of its mirrors. A
// convex mirror as wide, or a flat one at 0 %.
TEST(the_mirrors_width_follows_the_menu_at_once) {
    const MirrorGlass glass = leftGlass();
    const Matrix4 game = mirrorViewProjection(glass, kDrawnThird);
    const Matrix4 flat = mirrorViewProjection(glass, 1.0);
    constexpr Vector3 kOffset{1.0, 0.2, 6.0};  // metres from the glass
    const Vector3 point = glass.centre + kOffset;
    const double ahead = dot(kOffset, glass.normal);
    for (const int percent : {0, 50, 100, 200}) {
        const double width = dtvr::mirrorWidth(static_cast<float>(kWide), percent);
        const Matrix4 changed = dtvr::multiply(game, changeOf(glass, kDrawnThird, {}, width).transform);
        const double focal = dtvr::stereo::mirrorFocal(width);
        CHECK((focal == 0.0) == (percent == 0));
        const Vector3 image = focal > 0.0 ? glass.centre + kOffset * (focal / (ahead + focal)) : point;
        CHECK_NEAR(pixel(changed, point)[0], pixel(flat, image)[0], kPixel);
        CHECK_NEAR(pixel(changed, point)[1], pixel(flat, image)[1], kPixel);
    }
}

namespace {

dtvr::stereo::GlassWindow windowOf(const MirrorGlass &glass) {
    const Vector3 upwards = unit(Vector3{0.0, 1.0, 0.0} - glass.normal * glass.normal.y);
    return {.glass = glass,
            .across = cross(upwards, glass.normal),
            .upwards = upwards,
            .halfAcross = kHalfWidth,
            .halfUpwards = kHalfHeight};
}

}  // namespace

namespace {

constexpr double kReach = 300.0;  // metres: how far the game draws in a mirror
// Both eyes and the camera between them, from that camera, metres.
constexpr std::array<Vector3, 3> kFromBothEyes{{{-0.032, 0.004, -0.018}, {0.031, -0.004, -0.02}, {}}};

// The point a mirror shows at this place of its picture, -1 to 1, so far ahead of its glass, metres; back takes the
// picture to the world. Nothing where the picture shows none that far ahead: a mirror turned far shows there what is
// behind its own glass.
std::optional<Vector3> shownAt(const MirrorGlass &glass, const Matrix4 &back, double x, double y, double ahead) {
    // The line of the points shown there: from + depth * along, for the picture's depth, more than 0 before the camera.
    const std::array<double, kSize> from = times(back, {x, y, 0.0, 1.0});
    const std::array<double, kSize> along = times(back, {0.0, 0.0, 1.0, 0.0});
    const auto beyond = [&](const std::array<double, kSize> &point) {
        const Vector3 offset = Vector3{point[0], point[1], point[2]} - glass.centre * point[3];
        return dot(offset, glass.normal) - ahead * point[3];
    };
    const double depth = -beyond(from) / beyond(along);
    std::array<double, kSize> point{};
    for (std::size_t i = 0; i < kSize; i++) {
        point.at(i) = from.at(i) + depth * along.at(i);
    }
    return depth > 0.0 && point[3] > 0.0 ? std::optional(place(point)) : std::nullopt;
}

// How far out in the game's own picture the points of what the mirror shows an eye are, at the most: up to 1 the game's
// camera sees them all. They are at the picture's edges and in its middle, from just past the mirror's own arm to as
// far as the game draws; not so far to the side that only a mirror turned that far looks there, along its own glass (8
// degrees). 0 without any such point.
double farthestOut(const Vector3 &camera, const MirrorGlass &glass, const MirrorTurn &turn, double width,
                   const Vector3 &eye) {
    constexpr std::array<double, 5> kAhead{0.11, 0.5, 3.0, 30.0, 290.0};  // metres
    constexpr double kAlong = 0.14;                                       // the sine of those 8 degrees
    const Matrix4 game = pictureFrom(glass, camera);
    const auto change = dtvr::stereo::mirrorChange(glass, camera, turn, {.right = kMachineRight}, width, eye);
    CHECK(change.has_value());
    const Matrix4 back = inverseOf(dtvr::multiply(game, change.value_or(dtvr::stereo::MirrorChange{}).transform));
    double farthest = 0.0;
    for (const double x : {-1.0, 0.0, 1.0}) {
        for (const double y : {-1.0, 0.0, 1.0}) {
            for (const double ahead : kAhead) {
                const std::optional<Vector3> point = shownAt(glass, back, x, y, ahead);
                if (point && ahead >= kAlong * std::sqrt(dot(*point - glass.centre, *point - glass.centre))) {
                    const std::array<double, 2> seen = pixel(game, *point);
                    farthest = std::max({farthest, std::fabs(seen[0]), std::fabs(seen[1])});
                }
            }
        }
    }
    return farthest;
}

constexpr double kEdge = 1.0 + 1e-3;  // of the game's picture

// A mirror in a cab, and the one on its right.
MirrorGlass insideGlass() {
    constexpr Vector3 kCentre{0.42, 0.3, -0.6};
    constexpr Vector3 kNormal{-0.35, -0.2, 0.92};
    return {.centre = kCentre, .normal = unit(kNormal)};
}

MirrorGlass rightGlass() {
    constexpr Vector3 kCentre{1.49, -0.1, -0.6};
    constexpr Vector3 kNormal{-0.55, 0.0, 0.84};
    return {.centre = kCentre, .normal = unit(kNormal)};
}

}  // namespace

// The game leaves out of a mirror's picture what its camera does not see: from where the mod puts it, it sees all that
// the mirror shows either eye, however it is turned and as wide as the player has it, and not nearly all there is. But
// a mirror turned far or shown very wide has the camera as near the glass as it may be, where a strip at the edges is
// missing: half a glass's half-width beyond the edge at the most, some 4 degrees of the 156 it sees.
TEST(a_mirrors_camera_sees_all_that_the_mirror_shows_and_little_more) {
    constexpr double kNearest = 0.025;  // metres behind the glass (src/stereo/mirror_cone.cpp, kClosest)
    constexpr double kMostOut = 1.55;
    constexpr std::array<MirrorTurn, 4> kTurns{
        {{}, {.right = -10.0}, {.right = 12.0, .up = -5.0}, {.right = -20.0, .up = 10.0}}};
    for (const MirrorGlass &glass : {leftGlass(), insideGlass(), rightGlass()}) {
        for (const double width : {1.0, 3.0, 5.0, 9.0, 12.0}) {
            for (const MirrorTurn &turn : kTurns) {
                const Vector3 from = dtvr::stereo::mirrorCamera(windowOf(glass), turn, {.right = kMachineRight}, width,
                                                                kReach, kFromBothEyes);
                const double behind = -dot(from - glass.centre, glass.normal);
                CHECK(behind >= kNearest - kPixel);
                const double most = behind > kNearest + kPixel ? kEdge : kMostOut;
                for (const Vector3 &eye : kFromBothEyes) {
                    const double farthest = farthestOut(from, glass, turn, width, eye);
                    CHECK(farthest > 0.0 && farthest <= most);
                }
            }
        }
    }
}

// As wide and turned as the mod has them until the player chooses, nothing is missing from any of a cab's mirrors.
TEST(the_mirrors_miss_nothing_by_default) {
    struct Mirror {
        MirrorGlass glass;
        float gameWidth = 1.0f;  // times a flat mirror's
        MirrorTurn turn;
    };

    const std::array<Mirror, 3> mirrors{
        {{.glass = leftGlass(), .gameWidth = 3.0f, .turn = {.right = -dtvr::kDefaultMirrorsOut}},
         {.glass = insideGlass(), .gameWidth = 2.0f, .turn = {}},
         {.glass = rightGlass(), .gameWidth = 3.0f, .turn = {.right = dtvr::kDefaultMirrorsOut}}}};
    for (const Mirror &mirror : mirrors) {
        const double width = dtvr::mirrorWidth(mirror.gameWidth, dtvr::kDefaultMirrorView);
        const Vector3 from = dtvr::stereo::mirrorCamera(windowOf(mirror.glass), mirror.turn, {.right = kMachineRight},
                                                        width, kReach, kFromBothEyes);
        for (const Vector3 &eye : kFromBothEyes) {
            const double farthest = farthestOut(from, mirror.glass, mirror.turn, width, eye);
            CHECK(farthest > 0.0 && farthest <= kEdge);
        }
    }
}

// The pickup's left mirror as the product owner has it, five times as wide as flat and turned ten degrees out: before
// 2026-12-27 its camera saw some 130 degrees across and more upwards, at five times that width.
TEST(a_mirror_is_drawn_no_wider_than_it_needs) {
    constexpr std::array<Vector3, 3> kLevelEyes{{{-0.032, 0.0, -0.018}, {0.032, 0.0, -0.018}, {}}};
    constexpr double kWidthThen = 130.0;  // degrees across, at least
    constexpr double kLeastWidth = 40.0;  // of the glass alone, from the eye
    constexpr double kMostWidth = 90.0;
    const MirrorGlass left{.centre = {-0.68, -0.1, -0.6}, .normal = unit({0.35, 0.0, 0.94})};
    const dtvr::stereo::GlassWindow window = windowOf(left);
    const auto degreesFrom = [&](const Vector3 &camera) {
        const double behind = -dot(camera - left.centre, left.normal);
        const double aside = dot(camera - left.centre, window.across);
        return (std::atan2(kHalfWidth - aside, behind) + std::atan2(kHalfWidth + aside, behind)) / kDegree;
    };
    const double now = degreesFrom(
        dtvr::stereo::mirrorCamera(window, {.right = -10.0}, {.right = kMachineRight}, 5.0, kReach, kLevelEyes));
    const double before = degreesFrom(cameraOf(left, 1.0 / 25.2));
    std::printf("the pickup's left mirror: %.0f degrees across, %.0f before\n", now, before);
    CHECK(before > kWidthThen);
    CHECK(now > kLeastWidth && now < kMostWidth);
}

// A turned glass reflects the line of sight to its centre as a real one turned so far would: the turn of the world is
// twice the glass's, about the glass's axis, which turns that line less when it meets the glass at a slant.
TEST(turning_a_mirror_shows_what_a_turned_glass_reflects) {
    const MirrorGlass glass = leftGlass();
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
    const Vector3 rightward = seenThroughCentre(glass, changeOf(glass, 1.0, {.right = kTurn}, 1.0));
    const Vector3 rightWanted = closer(rightward, reflect(turned(upright, kTurn)), reflect(turned(upright, -kTurn)));
    CHECK_NEAR(degreesBetween(rightward, rightWanted), 0.0, 0.01);
    CHECK(rightward.x > before.x);  // turned right, it shows more to the right
    const Vector3 upward = seenThroughCentre(glass, changeOf(glass, 1.0, {.up = kTurn}, 1.0));
    const Vector3 upWanted = closer(upward, reflect(turned(across, kTurn)), reflect(turned(across, -kTurn)));
    CHECK_NEAR(degreesBetween(upward, upWanted), 0.0, 0.01);
    CHECK(upward.y > before.y);
    const Vector3 leftward = seenThroughCentre(glass, changeOf(glass, 1.0, {.right = -kTurn}, 1.0));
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
    const dtvr::stereo::MirrorChange change = changeOf(glass, kDrawnThird, {.right = kTurn});
    const dtvr::stereo::MirrorPass pass(view, change);
    const Matrix4 changed = dtvr::multiply(game, change.transform);
    constexpr float kFiller = 7.0f;
    constexpr std::size_t kInverseAt = 16;
    std::vector<float> viewBlock(dtvr::stereo::kViewBlockFloats, kFiller);
    std::ranges::copy(game, viewBlock.begin());
    std::ranges::copy(view.inverse, viewBlock.begin() + kInverseAt);
    std::vector<float> pixels = viewBlock;
    // Into another block, whole, but nothing when nothing in it changes.
    std::vector<float> out(viewBlock.size(), 0.0f);
    CHECK(pass.apply(viewBlock, out, false) == 2);
    CHECK(std::ranges::equal(std::span(out).first(kInverseAt), changed) && out.back() == kFiller);
    std::vector<float> untouched(viewBlock.size(), 0.0f);
    CHECK(pass.apply(std::vector<float>(viewBlock.size(), kFiller), untouched, false) == 0);
    CHECK(std::ranges::count(untouched, 0.0f) == std::ssize(untouched));
    CHECK(pass.apply(viewBlock, viewBlock, false) == 2);
    CHECK(std::ranges::equal(std::span(viewBlock).first(kInverseAt), changed));
    CHECK(viewBlock.back() == kFiller);
    CHECK(pass.apply(pixels, pixels, true) == 1);
    CHECK(std::ranges::equal(std::span(pixels).first(kInverseAt), game));
    // The parts' 80 bytes.
    constexpr std::size_t kPartsFloats = 20;
    std::vector<float> parts(kPartsFloats, kFiller);
    std::ranges::copy(game, parts.begin());
    CHECK(pass.apply(parts, parts, false) == 1 && std::ranges::equal(std::span(parts).first(kInverseAt), changed));
    // An object's 240 bytes: its place turned and moved, then the product.
    Matrix4 object{};
    constexpr float kCos = 0.866f;
    constexpr float kSin = 0.5f;
    object = {kCos, 0.0f, -kSin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, kSin, 0.0f, kCos, 0.0f, -1.0f, 0.0f, 2.0f, 1.0f};
    constexpr std::size_t kSingleFloats = 60;
    std::vector<float> single(kSingleFloats, kFiller);
    std::ranges::copy(dtvr::multiply(game, object), single.begin());
    std::ranges::copy(object, single.begin() + kInverseAt);
    CHECK(pass.apply(single, single, false) == 1);
    const Matrix4 wanted = dtvr::multiply(changed, object);
    for (std::size_t i = 0; i < kInverseAt; i++) {
        CHECK_NEAR(single.at(i), wanted.at(i), 1e-3 * (1.0 + std::fabs(wanted.at(i))));
    }
    CHECK(std::ranges::equal(std::span(single).subspan(kInverseAt, kInverseAt), object));
}

// Three glasses of a cab, from the camera, which moves a little: as the game lists them.
std::vector<MirrorGlass> cabGlasses(double moved) {
    constexpr Vector3 kBack{0.0, 0.0, 1.0};
    constexpr std::array<Vector3, 3> kCentres{{{-0.9, 0.0, -0.7}, {0.1, 0.4, -0.6}, {1.6, 0.0, -0.9}}};
    std::vector<MirrorGlass> glasses(kCentres.size());
    std::ranges::transform(kCentres, glasses.begin(), [&](const Vector3 &centre) {
        return MirrorGlass{.centre = centre + Vector3{moved, 0.0, 0.0}, .normal = kBack};
    });
    return glasses;
}

// Which of a run's mirrors are drawn, one bit each; they are drawn.
unsigned drawnIn(dtvr::stereo::MirrorRota &rota, std::span<const MirrorGlass> glasses,
                 const dtvr::stereo::MirrorViewers &viewers) {
    rota.listed(glasses, viewers);
    unsigned drawn = 0;
    for (std::size_t i = 0; i < glasses.size(); i++) {
        if (rota.draws(i)) {
            drawn |= 1U << i;
            rota.drew(i);
        }
    }
    return drawn;
}

TEST(the_mirrors_are_drawn_in_turn) {
    dtvr::stereo::MirrorRota rota;
    const dtvr::stereo::MirrorViewers both{.first = 1, .other = 0};
    constexpr double kStep = 0.02;  // metres a frame
    double moved = 0.0;
    const auto frame = [&](std::size_t count) {
        rota.frameStarted();
        const std::vector<MirrorGlass> glasses = cabGlasses(moved += kStep);
        return drawnIn(rota, std::span(glasses).first(count), both);
    };
    // What each of the next frames draws, one after the other, with so many mirrors in sight.
    const auto framesDraw = [&](std::size_t count, std::initializer_list<unsigned> wanted) {
        return std::ranges::all_of(wanted, [&](unsigned drawn) { return frame(count) == drawn; });
    };
    CHECK(framesDraw(3, {0b111, 0b001, 0b010, 0b100, 0b001, 0b010, 0b100}));  // all at first, then one a frame
    // One out of sight: the others every second frame. Back, it is drawn at once, alone.
    CHECK(framesDraw(2, {0b001, 0b010, 0b001, 0b010}));
    CHECK(framesDraw(3, {0b100, 0b001, 0b010, 0b100}));
    rota.forget();
    CHECK(framesDraw(3, {0b111}));
}

TEST(a_mirror_keeps_its_place_whatever_the_games_order) {
    dtvr::stereo::MirrorRota rota;
    std::vector<MirrorGlass> glasses = cabGlasses(0.0);
    rota.frameStarted();
    CHECK(drawnIn(rota, glasses, {}) == 0b111);
    const std::size_t left = rota.placeOf(0);
    const std::size_t right = rota.placeOf(2);
    std::swap(glasses[0], glasses[2]);
    rota.frameStarted();
    // Still one drawn; each picture is found where it was kept.
    CHECK(std::popcount(drawnIn(rota, glasses, {})) == 1);
    CHECK(rota.placeOf(0) == right && rota.placeOf(2) == left && left != right);
    // The renderer did not run with mirrors for a frame: the pictures are old.
    rota.frameStarted();
    rota.frameStarted();
    CHECK(drawnIn(rota, glasses, {}) == 0b111);
}

// Each eye in a run of its own, from its own place, and one of them sees a mirror the other does not: the mirrors both
// see are drawn in the same frames, and that one is not forgotten.
TEST(both_eyes_have_the_mirrors_of_the_same_moment) {
    dtvr::stereo::MirrorRota rota;
    constexpr double kBetweenEyes = 0.064;  // metres
    constexpr int kFrames = 30;
    constexpr int kOften = 4;  // frames: at least once in so many
    int since = 0;
    for (int i = 0; i < kFrames; i++) {
        rota.frameStarted();
        const std::vector<MirrorGlass> first = cabGlasses(0.0);
        const std::vector<MirrorGlass> second = cabGlasses(-kBetweenEyes);
        const unsigned one = drawnIn(rota, std::span(first).first(2), {.first = 0, .other = std::nullopt});
        const unsigned other = drawnIn(rota, second, {.first = 1, .other = std::nullopt});
        CHECK(one == (other & 0b011U));
        CHECK(i == 0 || std::popcount(one) == 1);
        since = (other & 0b100U) != 0 ? 0 : since + 1;
        CHECK(since < kOften);
    }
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
        const dtvr::stereo::MirrorChange change = changeOf(glass, k, {.right = -kTurned});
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

namespace {

// The angle, radians across the machine, between what a glass shows at its two edges, as the mod draws it: by the
// picture's own matrix, with the ways the two edges' far points lie.
double angleShown(const MirrorGlass &glass, double width) {
    constexpr double kFar = 5000.0;  // metres
    const Matrix4 game = mirrorViewProjection(glass, kDrawnThird);
    const Matrix4 inverse = inverseOf(dtvr::multiply(game, changeOf(glass, kDrawnThird, {}, width).transform));
    std::array<double, 2> angles{};
    for (std::size_t edge = 0; edge < 2; edge++) {
        // The point far away that is drawn at this edge of the glass, at its middle's height. Reversed depth, w ahead.
        const double x = edge == 0 ? -1.0 : 1.0;
        const Vector3 onGlass = place(times(inverse, {x, 0.0, 0.9, 1.0}));
        const Vector3 beyond = place(times(inverse, {x, 0.0, 0.05 / kFar, 1.0}));
        const Vector3 way = beyond - onGlass;
        angles.at(edge) = std::atan2(way.x, way.z);
    }
    return std::fabs(std::remainder(angles[1] - angles[0], 2.0 * std::numbers::pi));
}

}  // namespace

// The pickup's right mirror is farther from the driver than its left one, and is curved more, so that both show as
// much (product owner, 2026-12-27).
TEST(the_farther_mirror_is_curved_more_to_show_as_much) {
    using dtvr::stereo::MirrorPlace;
    constexpr double kWidth = 5.0;  // times as wide as flat: the game's 3 at 200 %
    const MirrorGlass left{.centre = {-0.68, -0.1, -0.6}, .normal = unit({0.35, 0.0, 0.94})};
    const MirrorGlass right{.centre = {1.49, -0.1, -0.6}, .normal = unit({-0.55, 0.0, 0.84})};
    const MirrorGlass inside{.centre = {0.4, 0.3, -0.6}, .normal = unit({-0.3, 0.0, 0.95})};
    dtvr::stereo::MirrorTurns turns{.right = kMachineRight, .placed = true};
    dtvr::stereo::MirrorFits fits;
    CHECK(fits.widthOf(MirrorPlace::left, kWidth) == kWidth);  // nothing known yet
    CHECK(fits.learn(left, turns));
    CHECK(!fits.learn(inside, turns));
    CHECK(fits.widthOf(MirrorPlace::left, kWidth) == kWidth);  // alone
    CHECK(fits.learn(right, turns));
    CHECK(fits.widthOf(MirrorPlace::left, kWidth) == kWidth);
    CHECK(fits.widthOf(MirrorPlace::centre, kWidth) == kWidth);  // the inside one as the player set it
    const double farther = fits.widthOf(MirrorPlace::right, kWidth);
    constexpr double kNoticed = 1.05;
    CHECK(farther > kWidth * kNoticed && farther < kWidth * 2.0);
    // By the very matrices the pictures are drawn with: as much to within a few percent, a glass not being small.
    const double asLeft = angleShown(left, kWidth);
    constexpr double kLess = 0.9;
    CHECK(asLeft > 0.0);
    CHECK(angleShown(right, kWidth) < kLess * asLeft);
    CHECK_NEAR(angleShown(right, farther) / asLeft, 1.0, 0.06);
    // The head leans: the glasses are elsewhere from the eyes, and the same from the seat. Nothing new, and what is out
    // of sight for a moment is kept.
    constexpr Vector3 kLeaned{-0.3, 0.05, -0.2};
    turns.cameraFromSeat = kLeaned;
    const auto from = [&kLeaned](MirrorGlass glass) {
        glass.centre = glass.centre - kLeaned;
        return glass;
    };
    CHECK(!fits.learn(from(left), turns) && !fits.learn(from(right), turns));
    CHECK(fits.widthOf(MirrorPlace::right, kWidth) == farther);
    fits.forget();  // another machine
    CHECK(fits.widthOf(MirrorPlace::right, kWidth) == kWidth);
}

// The driver in the middle of the machine: both mirrors alike, at any width.
TEST(mirrors_as_far_on_both_sides_are_curved_alike) {
    using dtvr::stereo::MirrorPlace;
    const MirrorGlass left{.centre = {-1.2, 0.0, -0.8}, .normal = unit({0.5, 0.0, 0.87})};
    const MirrorGlass right{.centre = {1.2, 0.0, -0.8}, .normal = unit({-0.5, 0.0, 0.87})};
    dtvr::stereo::MirrorFits fits;
    const dtvr::stereo::MirrorTurns turns{.right = kMachineRight, .placed = true};
    CHECK(fits.learn(left, turns) && fits.learn(right, turns));
    for (const double width : {1.0, 3.0, 9.0}) {
        CHECK_NEAR(fits.widthOf(MirrorPlace::left, width), width, 1e-9);
        CHECK_NEAR(fits.widthOf(MirrorPlace::right, width), width, 1e-9);
    }
    // Seen from behind or from its edge, a glass has no sight.
    CHECK(!dtvr::stereo::sightOf({.centre = {0.0, 0.0, -1.0}, .normal = {0.0, 0.0, -1.0}}, {}));
    constexpr Vector3 kAslant{-1.0, 0.0, -0.1};
    CHECK(!dtvr::stereo::sightOf({.centre = kAslant, .normal = {0.0, 0.0, 1.0}}, {}));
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
