// panel_layout.cpp - the sizes and distances of the panels, in metres.
#include "ui/panel_layout.h"
#include <algorithm>
#include <cmath>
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
// On the window, as in the headset: 17 degrees of a monitor some 55 degrees wide is 30 % of a window 16 by 9 across, a
// fifteenth of its height for a picture 8 times as wide as high, its letters 36 pixels high at 1080. Its middle three
// quarters of the way down, below what the player looks at and above the game's bar of tools. Never wider than most
// of a narrow window.
constexpr double kWindowMessageHeight = 1.0 / 15.0;  // of the window's height
constexpr double kWindowMessageMiddle = 0.75;        // from the top, of the window's height
constexpr double kWindowMessageWidest = 0.9;         // of the window's width
// In the headset, the menu nearer than the interface's panel, which is 1.5 m ahead, so it is in front of it, and a
// little below the eyes, where it is read looking slightly down: 1 m wide at 1 m, 53 degrees, its letters some 1.05
// degrees high (menu.cpp). To tune in the headset.
constexpr double kMenuDistance = 1.0;
constexpr double kMenuBelow = 0.1;
constexpr double kMenuWidth = 1.0;
// The menu over the middle of the window, with a margin around it in which the game is still seen: 900 x 960 pixels
// of its layout fit 1080 at 0.9 of the height, as the launcher's window does at 100 %.
constexpr double kWindowMenuShare = 0.9;  // of the window's height, and at most of its width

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

Panel menuPanel(const TrackingOrigin &head, double aspect) {
    const Rotation facing = aboutUp(head.heading);
    return {.center = head.position + rotate(facing, kForward * kMenuDistance) + Vector3{0.0, -kMenuBelow, 0.0},
            .orientation = facing,
            .width = kMenuWidth,
            .height = kMenuWidth / aspect};
}

Panel messagePanel(double aspect) {
    return {.center = kForward * kMessageDistance + Vector3{0.0, -kMessageBelow, 0.0},
            .orientation = {},
            .width = kMessageWidth,
            .height = kMessageWidth / aspect};
}

WindowRect windowMessagePlace(double windowWidth, double windowHeight, double aspect) {
    double height = std::round(windowHeight * kWindowMessageHeight);
    double width = std::round(height * aspect);
    if (width > windowWidth * kWindowMessageWidest) {
        width = std::floor(windowWidth * kWindowMessageWidest);
        height = std::round(width / aspect);
    }
    return {.x = std::round((windowWidth - width) * 0.5),
            .y = std::clamp(std::round(windowHeight * kWindowMessageMiddle - height * 0.5), 0.0,
                            std::max(windowHeight - height, 0.0)),
            .width = width,
            .height = height};
}

WindowRect windowMenuPlace(double windowWidth, double windowHeight, double aspect) {
    double height = std::floor(windowHeight * kWindowMenuShare);
    double width = std::floor(height * aspect);
    if (width > windowWidth * kWindowMenuShare) {
        width = std::floor(windowWidth * kWindowMenuShare);
        height = std::floor(width / aspect);
    }
    return {.x = std::round((windowWidth - width) * 0.5),
            .y = std::round((windowHeight - height) * 0.5),
            .width = width,
            .height = height};
}

}  // namespace dtvr::ui
