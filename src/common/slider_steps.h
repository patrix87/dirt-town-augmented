// slider_steps.h - the round values the settings' sliders stop at.
// A slider is 290 pixels wide and one of them has 1500 values: dragged by the pixel, most values, such as 500, could
// not be chosen again once left (product owner, 2026-12-27). A value between the stops can be typed, and stays until
// its slider is moved. No platform calls.
#pragma once
#include <algorithm>
#include <utility>

namespace dtvr {

// The stop nearest to where a slider was dragged. The bounds are stops too.
constexpr int nearestStop(int dragged, int step, std::pair<int, int> bounds) {
    const int fromLeast = dragged - bounds.first;
    return std::clamp(bounds.first + (fromLeast + step / 2) / step * step, bounds.first, bounds.second);
}

// The next stop from a value, for the arrow keys and the gamepad: up or down.
constexpr int nextStop(int value, bool upwards, int step, std::pair<int, int> bounds) {
    const int fromLeast = value - bounds.first;
    const int next = upwards ? fromLeast / step + 1 : (fromLeast + step - 1) / step - 1;
    return std::clamp(bounds.first + next * step, bounds.first, bounds.second);
}

}  // namespace dtvr
