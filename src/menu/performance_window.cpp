// performance_window.cpp - the performance view's lines and graphs, with Dear ImGui's widgets and its draw list.
#include "menu/performance_window.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <imgui.h>
#include "settings_ui/style.h"

namespace dtvr::menu {
namespace {

constexpr double kMsPerSecond = 1000.0;
constexpr double kSummaryMs = 1000.0;  // the lines tell the last second
constexpr double kGraphMs = 4000.0;    // the graphs show the last four seconds, the newest frame on the right
constexpr float kGraphTop = 2.0f;      // the top of a graph is twice the budget of a frame: its line in the middle
constexpr float kDropMark = 4.0f;      // pixels at 100 %: the red mark at the top of a frame after dropped ones
constexpr float kLabelInset = 4.0f;    // pixels at 100 %, of a graph's name from its corner

constexpr ImVec4 kGraphBackground{0.0f, 0.0f, 0.0f, 0.45f};
constexpr ImVec4 kProcessorBar{0.45f, 0.75f, 0.35f, 1.0f};  // the green of the style
constexpr ImVec4 kGraphicsBar{0.35f, 0.62f, 0.90f, 1.0f};
constexpr ImVec4 kBudgetLine{0.95f, 0.70f, 0.13f, 0.9f};  // the machines' yellow

ImVec4 colourOf(Rating rating) {
    switch (rating) {
        case Rating::fair:
            return settings_ui::kYellow;
        case Rating::poor:
            return settings_ui::kRed;
        default:
            return settings_ui::kGreen;
    }
}

std::string oneDecimal(double value) {
    return std::format("{:.1f}", value);
}

// A bar of the graph: the frames from `left` to `right` in pixels, as high as the longest of them.
struct Bar {
    float left = 0.0f;
    float right = 0.0f;
    double timeMs = 0.0;
    bool dropped = false;  // after one of them, frames were dropped
};

struct Graph {
    ImVec2 from;  // its top left corner on the display
    ImVec2 to;    // its bottom right one
    double budgetMs = 0.0;
    ImU32 colour = 0;  // of a bar within the budget
};

void drawBar(ImDrawList &draw, const Graph &graph, const Bar &bar) {
    const float height = graph.to.y - graph.from.y;
    const double top = graph.budgetMs * kGraphTop;
    const auto share = static_cast<float>(std::clamp(bar.timeMs / top, 0.0, 1.0));
    const Rating rating = rateTime(bar.timeMs, graph.budgetMs);
    const ImU32 colour = rating == Rating::good ? graph.colour : ImGui::GetColorU32(colourOf(rating));
    draw.AddRectFilled({bar.left, graph.to.y - share * height}, {bar.right, graph.to.y}, colour);
    if (bar.dropped) {
        const float mark = graph.from.y + settings_ui::scaled(kDropMark);
        draw.AddRectFilled({bar.left, graph.from.y}, {bar.right, mark}, ImGui::GetColorU32(settings_ui::kRed));
    }
}

// The frames from the newest on the right to the oldest the graph has room for, each as wide as the time from the
// frame before: frames narrower than a pixel together in one bar, the highest of them, so a graph has some hundreds of
// rectangles at most.
void drawBars(ImDrawList &draw, const Graph &graph, const PerformanceStats &stats, bool graphics) {
    const float perMs = (graph.to.x - graph.from.x) / static_cast<float>(kGraphMs);
    float right = graph.to.x;
    Bar bar;
    bool open = false;
    for (std::size_t i = 0; i < stats.count() && right > graph.from.x; i++) {
        const FrameSample &frame = stats.back(i);
        const float left = std::max(right - static_cast<float>(frame.intervalMs) * perMs, graph.from.x);
        const double timeMs = graphics ? frame.graphicsMs : frame.processorMs;
        if (!open) {
            bar = {.left = left, .right = right, .timeMs = timeMs, .dropped = frame.dropped > 0};
            open = true;
        } else {
            bar.left = left;
            bar.timeMs = std::max(bar.timeMs, timeMs);
            bar.dropped = bar.dropped || frame.dropped > 0;
        }
        // On whole pixels, without seams of half covered ones between the bars.
        if (std::round(bar.right) - std::round(bar.left) >= 1.0f) {
            bar.left = std::round(bar.left);
            bar.right = std::round(bar.right);
            drawBar(draw, graph, bar);
            open = false;
        }
        right = left;
    }
    if (open) {
        drawBar(draw, graph, bar);
    }
}

// A graph of a time of each frame, with its name in its corner and the budget's line.
void drawGraph(const std::string &name, const PerformanceStats &stats, bool graphics, float height) {
    ImDrawList &draw = *ImGui::GetWindowDrawList();
    const ImVec2 from = ImGui::GetCursorScreenPos();
    const Graph graph{.from = from,
                      .to = {from.x + ImGui::GetContentRegionAvail().x, from.y + height},
                      .budgetMs = stats.count() != 0 ? stats.back(0).budgetMs : 0.0,
                      .colour = ImGui::GetColorU32(graphics ? kGraphicsBar : kProcessorBar)};
    draw.AddRectFilled(graph.from, graph.to, ImGui::GetColorU32(kGraphBackground));
    if (graph.budgetMs > 0.0) {
        drawBars(draw, graph, stats, graphics);
        const float middle = std::round(graph.to.y - height / kGraphTop);
        draw.AddLine({graph.from.x, middle}, {graph.to.x, middle}, ImGui::GetColorU32(kBudgetLine),
                     std::max(1.0f, settings_ui::scaled(1.0f)));
    }
    const float inset = settings_ui::scaled(kLabelInset);
    draw.AddText({graph.from.x + inset, graph.from.y + inset}, ImGui::GetColorU32(settings_ui::kText), name.c_str());
    ImGui::Dummy({graph.to.x - graph.from.x, height});
}

void drawTopLine(const PerformanceLines &lines) {
    const auto separator = [] {
        ImGui::SameLine();
        ImGui::TextColored(settings_ui::kFaintText, "\xC2\xB7");  // a middle dot
        ImGui::SameLine();
    };
    ImGui::TextColored(settings_ui::kText, "%s", lines.refresh.c_str());
    separator();
    ImGui::TextColored(colourOf(lines.framesRating), "%s", lines.frames.c_str());
    separator();
    ImGui::TextColored(colourOf(lines.lateRating), "%s", lines.late.c_str());
    separator();
    ImGui::TextColored(colourOf(lines.droppedRating), "%s", lines.dropped.c_str());
}

}  // namespace

PerformanceLines performanceLines(const PerformanceStats &stats, const Texts &texts) {
    const PerformanceStats::Summary last = stats.summary(kSummaryMs);
    const double budget = last.refreshHz > 0.0 ? kMsPerSecond / last.refreshHz : 0.0;
    const double game = std::max(last.processorMs - last.modMs, 0.0);
    PerformanceLines lines;
    lines.refresh = texts.of(Text::perfRefresh, {{.name = "rate", .value = std::format("{:.0f}", last.refreshHz)}});
    lines.frames = texts.of(Text::perfFrames, {{.name = "rate", .value = std::format("{:.0f}", last.framesPerSecond)}});
    lines.framesRating = rateFrameRate(last.framesPerSecond, last.refreshHz);
    lines.late = texts.of(Text::perfLate, {{.name = "percent", .value = oneDecimal(last.latePercent)}});
    lines.lateRating = rateLate(last.latePercent);
    lines.dropped = texts.of(Text::perfDropped, {{.name = "count", .value = std::format("{}", stats.droppedTotal())}});
    lines.droppedRating = rateDropped(stats.msSinceLastDrop(), kGraphMs);
    lines.processor = texts.of(Text::perfProcessor, {{.name = "game", .value = oneDecimal(game)},
                                                     {.name = "mod", .value = oneDecimal(last.modMs)},
                                                     {.name = "total", .value = oneDecimal(last.processorMs)}});
    lines.processorRating = rateTime(last.processorMs, budget);
    lines.graphics = texts.of(Text::perfGraphics, {{.name = "total", .value = oneDecimal(last.graphicsMs)},
                                                   {.name = "mod", .value = oneDecimal(last.graphicsModMs)}});
    lines.graphicsRating = rateTime(last.graphicsMs, budget);
    lines.processorGraph = texts.of(Text::perfGraphProcessor);
    lines.graphicsGraph = texts.of(Text::perfGraphGraphics);
    if (const std::optional<double> turn = stats.turnVariation(kSummaryMs)) {
        lines.turn = texts.of(Text::perfTurn, {{.name = "percent", .value = oneDecimal(*turn)}});
        lines.turnRating = rateTurn(*turn);
    }
    lines.empty = last.frames == 0;
    return lines;
}

void drawPerformanceWindow(const PerformanceLines &lines, const PerformanceStats &stats) {
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                        ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("performance", nullptr, kFlags)) {
        drawTopLine(lines);
        ImGui::TextColored(colourOf(lines.processorRating), "%s", lines.processor.c_str());
        ImGui::TextColored(colourOf(lines.graphicsRating), "%s", lines.graphics.c_str());
        if (!lines.turn.empty()) {  // at the right end of the graphics card's line, where it moves nothing else
            ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(lines.turn.c_str()).x);
            ImGui::TextColored(colourOf(lines.turnRating), "%s", lines.turn.c_str());
        }
        const float gap = ImGui::GetStyle().ItemSpacing.y;
        const float height = std::max((ImGui::GetContentRegionAvail().y - gap) * 0.5f, 1.0f);
        drawGraph(lines.processorGraph, stats, false, height);
        drawGraph(lines.graphicsGraph, stats, true, height);
    }
    ImGui::End();
}

}  // namespace dtvr::menu
