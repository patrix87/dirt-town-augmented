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
// The menu over the middle of the window, with a margin around it in which the game is still seen: its layout of
// 900 x 800 pixels is drawn 972 high at 1080, some 1.2 times as large.
constexpr double kWindowMenuShare = 0.9;  // of the window's height, and at most of its width
// The performance view at the top of the view, in its middle (product owner, 2026-12-24: hard to see low in the left):
// 1 m ahead as the messages, 0.4 m wide (22 degrees), its middle 0.25 m above the eyes (14 degrees) and its lower edge
// some 8 degrees above them, clear of the road ahead; its letters some 0.9 degrees high
// (performance_view.cpp), a little smaller than the message's, as it is glanced at rather than read. To tune in the
// headset.
constexpr double kPerformanceDistance = 1.0;
constexpr double kPerformanceAbove = 0.25;
constexpr double kPerformanceWidth = 0.4;
// On the window, at its top in the middle, as in the headset: a fifth of the window's height, its letters some 17
// pixels high at 1080; never wider than most of a narrow window.
constexpr double kWindowPerformanceHeight = 0.2;    // of the window's height
constexpr double kWindowPerformanceMargin = 0.015;  // from its top edge, of the window's height
constexpr double kWindowPerformanceWidest = 0.6;    // of the window's width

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

Panel performancePanel(double aspect, double growth) {
    const double height = kPerformanceWidth / aspect;
    const double below = height * (growth - 1.0);
    return {.center = kForward * kPerformanceDistance + Vector3{0.0, kPerformanceAbove - below * 0.5, 0.0},
            .orientation = {},
            .width = kPerformanceWidth,
            .height = height + below};
}

WindowRect windowPerformancePlace(double windowWidth, double windowHeight, double aspect, double growth) {
    double height = std::round(windowHeight * kWindowPerformanceHeight);
    double width = std::round(height * aspect);
    if (width > windowWidth * kWindowPerformanceWidest) {
        width = std::floor(windowWidth * kWindowPerformanceWidest);
        height = std::round(width / aspect);
    }
    const double margin = std::round(windowHeight * kWindowPerformanceMargin);
    return {.x = std::round((windowWidth - width) / 2.0),
            .y = margin,
            .width = width,
            .height = std::round(height * growth)};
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

WindowRect windowNoticePlace(double windowWidth, double windowHeight, double aspect, double below) {
    WindowRect place = windowMessagePlace(windowWidth, windowHeight, aspect);
    place.y = std::clamp(below + std::round(windowHeight * kWindowPerformanceMargin), 0.0,
                         std::max(windowHeight - place.height, 0.0));
    return place;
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
