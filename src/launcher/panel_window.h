// panel_window.h - the frame of a panel over the launcher's window, in its middle, which takes the input until it is
// closed. Needs a current Dear ImGui context.
#pragma once
#include <functional>
#include <imgui.h>

namespace dtvr::launcher {

// Draws the panel and content in it while open, which content sets to false to close it: it is read again after
// content. name: its own to Dear ImGui. size: in pixels at a display scale of 100 %, made smaller when the window is; a
// height of 0 is as high as the content.
void drawPanelWindow(const char *name, ImVec2 size, const bool &open, const std::function<void()> &content);

}  // namespace dtvr::launcher
