// panel_layout.h - where the game's interface and the mouse cursor are in the player's room.
#pragma once
#include "common/eye_view.h"
#include "common/panel.h"

namespace dtvr::ui {

// Ahead of where the player started from, upright. aspect: width over height of the game's window.
Panel interfacePanel(const TrackingOrigin &origin, double aspect);

// The square panel of the cursor's picture (cursor_image.h), with its tip at a place of the interface: from 0 to 1,
// from the left and from the top.
Panel cursorPanel(const Panel &interfacePanel, double fromLeft, double fromTop);

// A message, fixed to the head, in the head's space (x right, y up, -z ahead): below the middle of the view, where it
// is read without hiding what the player looks at. aspect: width over height of its picture.
Panel messagePanel(double aspect);

}  // namespace dtvr::ui
