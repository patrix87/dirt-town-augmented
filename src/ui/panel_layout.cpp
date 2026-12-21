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
// As dirttown-vr-mod's notices, read without effort: 1.5 m ahead and 0.32 m below the middle of the view, 0.8 m wide
// (30 degrees), so its letters are as large as theirs.
constexpr double kMessageBelow = 0.32;
constexpr double kMessageWidth = 0.8;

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
    return {.center = kForward * kDistance + Vector3{0.0, -kMessageBelow, 0.0},
            .orientation = {},
            .width = kMessageWidth,
            .height = kMessageWidth / aspect};
}

}  // namespace dtvr::ui
