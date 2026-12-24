// panel_layout.h - where the game's interface and the mouse cursor are in the player's room, and where a message is in
// the headset and on the flat game's window.
#pragma once
#include "common/eye_view.h"
#include "common/panel.h"

namespace dtvr::ui {

// Ahead of where the player started from, upright. aspect: width over height of the game's window.
Panel interfacePanel(const TrackingOrigin &origin, double aspect);

// The square panel of the cursor's picture (cursor_image.h), with its tip at a place of the interface: from 0 to 1,
// from the left and from the top.
Panel cursorPanel(const Panel &interfacePanel, double fromLeft, double fromTop);

// The mod's settings menu, fixed in the room where the player looked as it opened: ahead of the head as it was then,
// turned with its heading only, upright, a little below the eyes. aspect: width over height of its picture.
Panel menuPanel(const TrackingOrigin &head, double aspect);

// A message, fixed to the head, in the head's space (x right, y up, -z ahead): below the middle of the view, where it
// is read without hiding what the player looks at. aspect: width over height of its picture.
Panel messagePanel(double aspect);

// The performance view, fixed to the head, in the head's space (x right, y up, -z ahead): low in the left of the view,
// where it hides no road ahead. aspect: width over height of its picture.
Panel performancePanel(double aspect);

// A part of a window, in its pixels from its top left corner, whole.
struct WindowRect {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
};

// A message on the flat game's window, of so many pixels across and down: in the lower middle, about as large in the
// player's view as in the headset. aspect: width over height of its picture.
WindowRect windowMessagePlace(double windowWidth, double windowHeight, double aspect);

// The performance view on the game's window, of so many pixels across and down: in its top left corner, a fifth of its
// height, never wider than most of a narrow window. aspect: width over height of its picture.
WindowRect windowPerformancePlace(double windowWidth, double windowHeight, double aspect);

// The mod's settings menu on the flat game's window, of so many pixels across and down: in the middle, as high as it
// fits with a margin, never wider than the window with one. aspect: width over height of its layout.
WindowRect windowMenuPlace(double windowWidth, double windowHeight, double aspect);

}  // namespace dtvr::ui
