// performance_window.h - what the performance view shows, with Dear ImGui in the current context: a top line of the
// refresh rate, the frames a second, the late and the dropped frames, each in the colour of how it fares; the
// processor's and the graphics card's times, the game's and the mod's; while a machine turns, how evenly; and a graph
// of each time over the last seconds, a bar for each frame. Under them, when asked for, a legend that says what each
// line, colour and number means. On the game's render thread.
#pragma once
#include <string>
#include "common/performance_stats.h"
#include "common/texts.h"

namespace dtvr::menu {

// The view's layout at 100 %, pixels: the four lines of text and the two graphs.
constexpr float kPerformanceWidth = 440.0f;
constexpr float kPerformanceHeight = 250.0f;
constexpr double kPerformanceAspect = static_cast<double>(kPerformanceWidth) / kPerformanceHeight;
// The legend under it, and how much higher the view is with it: its share of the view's own height, and that.
constexpr float kPerformanceLegendHeight = 328.0f;
constexpr double kPerformanceGrowth = 1.0 + static_cast<double>(kPerformanceLegendHeight) / kPerformanceHeight;

// The view's words, made from the numbers a few times a second and not in every frame: the texts are filled anew then
// (a few allocations).
struct PerformanceLines {
    std::string refresh;
    std::string frames;
    std::string late;
    std::string dropped;
    std::string processor;
    std::string graphics;
    std::string processorGraph;  // the graphs' names
    std::string graphicsGraph;
    std::string turn;  // how evenly the machine turns; empty while it does not
    // The colour of each of those, after how it fares.
    Rating framesRating = Rating::good;
    Rating lateRating = Rating::good;
    Rating droppedRating = Rating::good;
    Rating processorRating = Rating::good;
    Rating graphicsRating = Rating::good;
    Rating turnRating = Rating::good;
    bool empty = true;  // made of no frames: made again in the next frame
};

// The last second of these numbers, in the player's words.
PerformanceLines performanceLines(const PerformanceStats &stats, const Texts &texts);

// The view's look in the current context, from the settings' own at this scale (1 = 100 %): tighter, and the game half
// seen through it.
void setPerformanceLook(float scale);

// The view, filling the current context's display, in a frame of it. legend: the player's language, for the legend in
// the lower part of a display that has room for it (kPerformanceGrowth); nullptr: none. Whether everything fits.
bool drawPerformanceWindow(const PerformanceLines &lines, const PerformanceStats &stats, const Texts *legend);

}  // namespace dtvr::menu
