// panel_layout.cpp - the sizes and distances of the panels, in metres.
#include "ui/panel_layout.h"
#include "ui/cursor_image.h"

namespace dtvr::ui {
namespace {

// As in DirtTownVR, whose players find the interface easy to read: a window 62 degrees wide.
constexpr double kDistance = 1.5;
constexpr double kWidth = 1.8;
constexpr double kCursorSize = 0.09;    // of its picture; the arrow is two thirds as high
constexpr double kCursorAhead = 0.005;  // of the interface, towards the player
// Read without effort, in front of the interface's panel, which is 1.5 m ahead: 1 m ahead and 0.21 m below the middle
// of the view, 0.3 m wide (17 degrees), its letters about 1.1 degrees high. At 1.5 m it went through the interface,
// and 0.8 m wide was far too big (product owner's tests, 2026-12-21).
constexpr double kMessageDistance = 1.0;
constexpr double kMessageBelow = 0.21;
constexpr double kMessageWidth = 0.3;
// 2 m ahead and 2 cm wide: 0.6 degrees, the size of the game's own crosshair on a monitor. Seen by one eye, its
// distance only sets its size.
constexpr double kAimMarkDistance = 2.0;
constexpr double kAimMarkSize = 0.02;

}  // namespace

Panel interfacePanel(const TrackingOrigin &origin, double aspect) {
    const Rotation facing = aboutUp(origin.heading);
    return {.center = origin.position + rotate(facing, kForward * kDistance),
            .orientation = facing,
            .width = kWidth,
            .height = kWidth / aspect};
}

Panel cursorPanel(const Panel &interfacePanel, double fromLeft, double fromTop) {
    const double toCenter = (0.5 - kCursorTip) * kCursorSize;
    const Vector3 onPanel{(fromLeft - 0.5) * interfacePanel.width + toCenter,
                          (0.5 - fromTop) * interfacePanel.height - toCenter, kCursorAhead};
    return {.center = interfacePanel.center + rotate(interfacePanel.orientation, onPanel),
            .orientation = interfacePanel.orientation,
            .width = kCursorSize,
            .height = kCursorSize};
}

Panel messagePanel(double aspect) {
    return {.center = kForward * kMessageDistance + Vector3{0.0, -kMessageBelow, 0.0},
            .orientation = {},
            .width = kMessageWidth,
            .height = kMessageWidth / aspect};
}

Panel aimMarkPanel(double eyeAside) {
    return {.center = kForward * kAimMarkDistance + Vector3{eyeAside, 0.0, 0.0},
            .orientation = {},
            .width = kAimMarkSize,
            .height = kAimMarkSize};
}

}  // namespace dtvr::ui
