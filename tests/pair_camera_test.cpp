// pair_camera_test.cpp - the unit tests of the one camera both eyes are drawn from (Same Camera and One Run): it sees
// all of both eyes, and each eye's picture through it is the eye's own.
#include <array>
#include <cmath>
#include <numbers>
#include "stereo/eye_camera.h"
#include "stereo/game_camera.h"
#include "test.h"

using dtvr::EyeView;
using dtvr::Matrix4;
using dtvr::Vector3;
using dtvr::stereo::EyeCamera;
using dtvr::stereo::EyePair;
using dtvr::stereo::GameCamera;

namespace {

constexpr GameCamera kGame{.position = {100.0, 20.0, -300.0, 0.0},
                           .yaw = 0.6f,
                           .pitch = -0.3f,
                           .fovDegrees = 55.0f,
                           .roll = 0.1f,
                           .nearM = 0.05f,
                           .farM = 2000.0f,
                           .padding = {}};
constexpr double kHalfApart = 0.032;  // metres, half of a usual distance between the eyes
constexpr double kCant = 0.087;       // radians: the Valve Index turns each picture 5 degrees outwards
constexpr double kAspect = 0.9;       // of its eye's picture, width over height
constexpr double kOuter = 1.39;       // tangents of its edges, roughly: outwards
constexpr double kInner = 0.98;       // towards the nose
constexpr double kUpright = 1.25;

// A Valve Index's eyes, roughly: the outer edge wider than the inner one, each picture turned outwards.
std::array<EyeView, 2> indexEyes(const dtvr::Rotation &head) {
    const EyeView left{.position = dtvr::rotate(head, {-kHalfApart, 0.0, 0.0}),
                       .orientation = head * dtvr::aboutUp(kCant),
                       .left = -kOuter,
                       .right = kInner,
                       .up = kUpright,
                       .down = -kUpright};
    EyeView right = left;
    right.position = dtvr::rotate(head, {kHalfApart, 0.0, 0.0});
    right.orientation = head * dtvr::aboutUp(-kCant);
    right.left = -kInner;
    right.right = kOuter;
    return {left, right};
}

EyePair pairOf(const dtvr::Rotation &head) {
    const std::array<EyeView, 2> eyes = indexEyes(head);
    const dtvr::TrackingOrigin origin = dtvr::stereo::originAt(eyes[0], eyes[1]);
    return dtvr::stereo::pairCamera(dtvr::stereo::eyeCamera(kGame, origin, eyes[0], kAspect),
                                    dtvr::stereo::eyeCamera(kGame, origin, eyes[1], kAspect), kAspect);
}

// Whether a point of the world is inside what the renderer's camera sees, with its symmetric view.
bool seen(const GameCamera &camera, double aspect, const Vector3 &point) {
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    const double upright = std::tan(static_cast<double>(camera.fovDegrees) * 0.5 / kDegrees);
    const Vector3 from =
        dtvr::rotate(dtvr::inverse(dtvr::stereo::turnOf(camera)), point - dtvr::stereo::placeOf(camera));
    constexpr double kRounding = 1e-9;
    return -from.z > 0.0 && std::fabs(from.x) <= upright * aspect * -from.z + kRounding &&
           std::fabs(from.y) <= upright * -from.z + kRounding;
}

// A point relative to the camera through a matrix, divided by w.
std::array<double, 3> project(const Matrix4 &matrix, const Vector3 &point) {
    std::array<double, 4> result{};
    const std::array<double, 4> from{point.x, point.y, point.z, 1.0};
    for (std::size_t row = 0; row < 4; row++) {
        for (std::size_t column = 0; column < 4; column++) {
            result.at(row) += static_cast<double>(matrix.at(column * 4 + row)) * from.at(column);
        }
    }
    return {result[0] / result[3], result[1] / result[3], result[2] / result[3]};
}

constexpr dtvr::stereo::DepthRange kDepth{.scale = 0.05 / 1999.95, .offset = 100.0 / 1999.95};

}  // namespace

TEST(every_corner_of_both_eyes_is_inside_the_pair_cameras_view_from_5_cm_to_1_km) {
    for (const dtvr::Rotation &head : {dtvr::Rotation{}, dtvr::aboutUp(0.8) * dtvr::aboutRight(0.4),
                                       dtvr::aboutRight(-1.2) * dtvr::aboutBack(0.5), dtvr::aboutRight(1.5)}) {
        const EyePair pair = pairOf(head);
        CHECK(pair.covers);
        for (const EyeCamera &eye : pair.eyes) {
            for (const double side : {eye.view.left, eye.view.right}) {
                for (const double height : {eye.view.down, eye.view.up}) {
                    const Vector3 way = dtvr::rotate(eye.worldFromEye, {side, height, -1.0});
                    const Vector3 unit = way * (1.0 / std::sqrt(dtvr::dot(way, way)));
                    for (const double distance : {0.05, 0.3, 1.0, 10.0, 1000.0}) {
                        CHECK(seen(pair.camera, kAspect, dtvr::stereo::eyePlace(eye) + unit * distance));
                    }
                }
            }
        }
    }
}

TEST(the_pair_camera_stands_a_little_behind_the_middle_of_the_eyes) {
    const EyePair pair = pairOf({});
    constexpr double kLeast = 0.005;  // metres
    constexpr double kMost = 0.04;
    CHECK(pair.pulledBackM > kLeast && pair.pulledBackM < kMost);
    // Each eye keeps its own place and way.
    const std::array<EyeView, 2> eyes = indexEyes({});
    const dtvr::TrackingOrigin origin = dtvr::stereo::originAt(eyes[0], eyes[1]);
    const EyeCamera own = dtvr::stereo::eyeCamera(kGame, origin, eyes[1], kAspect);
    const Vector3 apart = dtvr::stereo::eyePlace(pair.eyes[1]) - dtvr::stereo::placeOf(own.camera);
    CHECK_NEAR(std::sqrt(dtvr::dot(apart, apart)), 0.0, 1e-9);
    // The camera is wide enough, and not much wider: some 120 degrees upright for the Index at 0.9.
    constexpr double kLeastDegrees = 110.0;
    constexpr double kMostDegrees = 140.0;
    CHECK(pair.camera.fovDegrees > kLeastDegrees && pair.camera.fovDegrees < kMostDegrees);
}

TEST(an_eye_drawn_from_the_pair_camera_lands_where_it_does_from_its_own) {
    const std::array<EyeView, 2> eyes = indexEyes(dtvr::aboutUp(0.3) * dtvr::aboutRight(-0.2));
    const dtvr::TrackingOrigin origin = dtvr::stereo::originAt(eyes[0], eyes[1]);
    const EyePair pair = pairOf(dtvr::aboutUp(0.3) * dtvr::aboutRight(-0.2));
    for (std::size_t i = 0; i < 2; i++) {
        const EyeCamera own = dtvr::stereo::eyeCamera(kGame, origin, eyes.at(i), kAspect);
        const Matrix4 ownView = dtvr::stereo::eyeMatrices(own, kDepth).viewProjection;
        const Matrix4 pairView = dtvr::stereo::eyeMatrices(pair.eyes.at(i), kDepth).viewProjection;
        const Matrix4 pairInverse = dtvr::stereo::eyeMatrices(pair.eyes.at(i), kDepth).inverse;
        const Vector3 ahead = dtvr::rotate(own.worldFromEye, {0.3, -0.2, -1.0});
        for (const double distance : {0.08, 0.5, 3.0, 40.0}) {
            const Vector3 point = dtvr::stereo::placeOf(own.camera) + ahead * distance;
            // The game gives its shaders places relative to the camera it draws from.
            const auto fromOwn = project(ownView, point - dtvr::stereo::placeOf(own.camera));
            const auto fromPair = project(pairView, point - dtvr::stereo::placeOf(pair.camera));
            constexpr double kClose = 1e-4;  // the matrices are floats
            CHECK_NEAR(fromPair[0], fromOwn[0], kClose);
            CHECK_NEAR(fromPair[1], fromOwn[1], kClose);
            CHECK_NEAR(fromPair[2], fromOwn[2], kClose);
            // And the inverse takes the picture back to the place, from the pair camera.
            const Vector3 relative = point - dtvr::stereo::placeOf(pair.camera);
            const auto back = project(pairInverse, {fromPair[0], fromPair[1], fromPair[2]});
            const double scale = 1e-3 * (1.0 + distance);
            CHECK_NEAR(back[0], relative.x, scale);
            CHECK_NEAR(back[1], relative.y, scale);
            CHECK_NEAR(back[2], relative.z, scale);
        }
    }
}

TEST(a_view_past_the_widest_the_game_can_draw_is_said_not_to_cover) {
    std::array<EyeView, 2> eyes = indexEyes({});
    constexpr double kSteep = 20.0;  // some 174 degrees upright
    for (EyeView &eye : eyes) {
        eye.up = kSteep;
        eye.down = -kSteep;
    }
    const dtvr::TrackingOrigin origin = dtvr::stereo::originAt(eyes[0], eyes[1]);
    const EyePair pair = dtvr::stereo::pairCamera(dtvr::stereo::eyeCamera(kGame, origin, eyes[0], kAspect),
                                                  dtvr::stereo::eyeCamera(kGame, origin, eyes[1], kAspect), kAspect);
    CHECK(!pair.covers);
    constexpr double kWidest = 170.0;
    CHECK_NEAR(pair.camera.fovDegrees, kWidest, 1e-3);
}

namespace {

// An angled wide display's eyes, as Pimax's: each turned outwards, its outer edge far wider than its inner one, held
// by a head that looks up and leans. Degrees.
std::array<EyeView, 2> wideEyes(double cant, double outer) {
    constexpr double kRadians = std::numbers::pi / 180.0;
    constexpr double kNose = 45.0;
    constexpr double kUp = 51.0;
    const dtvr::Rotation head = dtvr::aboutUp(-0.4) * dtvr::aboutRight(1.2) * dtvr::aboutBack(0.3);
    const EyeView left{.position = dtvr::rotate(head, {-kHalfApart, 0.0, 0.0}),
                       .orientation = head * dtvr::aboutUp(cant * kRadians),
                       .left = -std::tan(outer * kRadians),
                       .right = std::tan(kNose * kRadians),
                       .up = std::tan(kUp * kRadians),
                       .down = -std::tan(kUp * kRadians)};
    EyeView right = left;
    right.position = dtvr::rotate(head, {kHalfApart, 0.0, 0.0});
    right.orientation = head * dtvr::aboutUp(-cant * kRadians);
    right.left = -left.right;
    right.right = -left.left;
    return {left, right};
}

}  // namespace

TEST(one_camera_covers_angled_displays_until_an_eye_sees_nearly_sideways) {
    const std::array<EyeView, 2> index = indexEyes(dtvr::aboutRight(1.5));
    CHECK(dtvr::stereo::oneCameraCovers(index[0], index[1], kAspect));
    constexpr double kWideAspect = 1.2;
    // Pimax's widest: 10 degrees each, the outer edge 70 from where the eye faces, 80 from ahead.
    const std::array<EyeView, 2> wide = wideEyes(10.0, 70.0);
    CHECK(dtvr::stereo::oneCameraCovers(wide[0], wide[1], kWideAspect));
    // 88 from ahead, and past the side: no camera of the game's sees that.
    for (const double cant : {18.0, 25.0}) {
        const std::array<EyeView, 2> tooWide = wideEyes(cant, 70.0);
        CHECK(!dtvr::stereo::oneCameraCovers(tooWide[0], tooWide[1], kWideAspect));
    }
}
