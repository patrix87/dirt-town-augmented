// ui_test.cpp - where the interface and the cursor are in the headset, and the cursor's picture.
#include "test.h"
#include <numbers>
#include "ui/aim_mark_image.h"
#include "ui/cursor_image.h"
#include "ui/panel_layout.h"

using dtvr::Panel;
using dtvr::Vector3;
using dtvr::ui::CursorImage;

namespace {

constexpr double kTolerance = 1e-6;
constexpr double kWide = 16.0 / 9.0;

// Where the arrow's tip is in the room.
Vector3 tipOf(const Panel &cursor) {
    const double toTip = (dtvr::ui::kCursorTip - 0.5) * cursor.width;
    return cursor.center + dtvr::rotate(cursor.orientation, {toTip, -toTip, 0.0});
}

int byteAt(const CursorImage &image, double fromLeft, double fromTop, std::size_t channel) {
    const auto column = static_cast<std::size_t>(fromLeft * dtvr::ui::kCursorPixels);
    const auto row = static_cast<std::size_t>(fromTop * dtvr::ui::kCursorPixels);
    return image.at((row * dtvr::ui::kCursorPixels + column) * 4 + channel);
}

}  // namespace

TEST(the_interface_hangs_ahead_of_where_the_player_started) {
    constexpr double kEyeHeight = 1.2;
    const Panel ahead = dtvr::ui::interfacePanel({.position = {2.0, kEyeHeight, 0.0}, .heading = 0.0}, kWide);
    CHECK_NEAR(ahead.center.x, 2.0, kTolerance);
    CHECK_NEAR(ahead.center.y, kEyeHeight, kTolerance);
    CHECK(ahead.center.z < -1.0);
    CHECK_NEAR(ahead.width / ahead.height, kWide, kTolerance);

    // Turned a quarter to the left, ahead is along -x, and the panel still faces the player.
    const Panel left = dtvr::ui::interfacePanel({.position = {}, .heading = std::numbers::pi * 0.5}, kWide);
    CHECK_NEAR(left.center.x, ahead.center.z, kTolerance);
    CHECK_NEAR(left.center.z, 0.0, kTolerance);
    const Vector3 looking = dtvr::rotate(left.orientation, dtvr::kForward);
    CHECK_NEAR(looking.x, -1.0, kTolerance);
}

TEST(the_cursors_tip_is_where_the_mouse_is) {
    const Panel panel = dtvr::ui::interfacePanel({}, kWide);
    const Vector3 middle = tipOf(dtvr::ui::cursorPanel(panel, 0.5, 0.5));
    CHECK_NEAR(middle.x, 0.0, kTolerance);
    CHECK_NEAR(middle.y, 0.0, kTolerance);
    CHECK(middle.z > panel.center.z);

    const Vector3 topLeft = tipOf(dtvr::ui::cursorPanel(panel, 0.0, 0.0));
    CHECK_NEAR(topLeft.x, panel.width * -0.5, kTolerance);
    CHECK_NEAR(topLeft.y, panel.height * 0.5, kTolerance);
    const Vector3 bottomRight = tipOf(dtvr::ui::cursorPanel(panel, 1.0, 1.0));
    CHECK_NEAR(bottomRight.x, panel.width * 0.5, kTolerance);
    CHECK_NEAR(bottomRight.y, panel.height * -0.5, kTolerance);
}

TEST(the_cursor_is_white_with_a_black_edge) {
    constexpr std::size_t kAlpha = 3;
    constexpr int kFull = 255;
    constexpr double kEdge = 0.04;    // on the arrow's left edge
    constexpr double kInside = 0.25;  // well inside
    constexpr double kOutside = 0.9;
    const CursorImage image = dtvr::ui::cursorImage();
    CHECK(byteAt(image, kInside, 0.5, 0) == kFull);
    CHECK(byteAt(image, kInside, 0.5, kAlpha) == kFull);
    CHECK(byteAt(image, kEdge, 0.5, 0) == 0);
    CHECK(byteAt(image, kEdge, 0.5, kAlpha) == kFull);
    CHECK(byteAt(image, kOutside, 0.5, kAlpha) == 0);
    bool premultiplied = true;
    for (std::size_t i = 0; i < image.size(); i += 4) {
        premultiplied = premultiplied && image.at(i) <= image.at(i + kAlpha);
    }
    CHECK(premultiplied);
}

TEST(a_message_is_below_the_middle_of_the_view_ahead) {
    constexpr double kAspect = 6.0;  // a message's picture, 768 x 128
    const Panel message = dtvr::ui::messagePanel(kAspect);
    CHECK_NEAR(message.center.x, 0.0, kTolerance);
    CHECK(message.center.y < 0.0 && message.center.y > -0.5);                // below the middle, still well in view
    CHECK(message.center.z < -0.5);                                          // ahead, at a reading distance
    CHECK(message.center.z > dtvr::ui::interfacePanel({}, kWide).center.z);  // in front of the interface
    CHECK_NEAR(message.width / message.height, kAspect, kTolerance);
    const Vector3 facing = dtvr::rotate(message.orientation, dtvr::kForward);
    CHECK_NEAR(facing.z, -1.0, kTolerance);  // turned to the player, who looks along -z
}

TEST(the_aim_mark_is_straight_ahead_of_one_eye) {
    constexpr double kAside = 0.032;  // metres: half a common distance between the eyes
    const Panel mark = dtvr::ui::aimMarkPanel(kAside);
    CHECK_NEAR(mark.center.x, kAside, kTolerance);
    CHECK_NEAR(mark.center.y, 0.0, kTolerance);
    CHECK(mark.center.z < -1.0);
    CHECK_NEAR(mark.width, mark.height, kTolerance);
}

TEST(the_aim_mark_is_a_white_dot_in_a_dark_ring) {
    const dtvr::ui::AimMarkImage image = dtvr::ui::aimMarkImage();
    constexpr std::size_t kSide = dtvr::ui::kAimMarkPixels;
    const auto byteOf = [&image](std::size_t column, std::size_t row, std::size_t channel) {
        return static_cast<int>(image.at((row * kSide + column) * 4 + channel));
    };
    constexpr int kOpaque = 255;
    constexpr std::size_t kRingPixel = kSide / 2 + 6;  // between the dot's radius, 5, and the ring's, 8
    CHECK(byteOf(kSide / 2, kSide / 2, 0) == kOpaque && byteOf(kSide / 2, kSide / 2, 3) == kOpaque);  // the white dot
    CHECK(byteOf(kRingPixel, kSide / 2, 0) == 0 && byteOf(kRingPixel, kSide / 2, 3) > 0);             // the dark ring
    CHECK(byteOf(0, 0, 3) == 0);                                                                      // clear around
}
