// frame_times.h - where the time of a frame goes, on the processor and on the graphics card, part by part: summed up
// for the log, and frame by frame for a table.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include "common/graphics_parts.h"

namespace dtvr {

class FrameTimes {
  public:
    // What the game's render thread spends a frame on. Milliseconds each.
    enum class Part : std::uint8_t {
        headset,    // waiting until the headset wants the next frame
        window,     // waiting for the game's window, or for the graphics card to catch up
        limit,      // waiting for the Frame Rate Limit, while the headset does not pace the game
        drawing,    // the game's renderer, for both eyes, with the mod's work in it: the next four
        seat,       // the game's renderer, asked where the driver's seat is, with the first three of them
        uniforms,   // in the renderer: the game's shader constants looked through, and the view's replaced
        draws,      // in the renderer: each of the game's draws checked, whether to leave it out
        passes,     // in the renderer: each pass the game begins followed, and the lens mask drawn into it
        eyePasses,  // after each eye: the mod's own passes recorded (black corners, a copy, SMAA, the depth kept)
        outside,    // the same three hooks, in what the game draws outside its scene's renderer
        panels,     // the game's interface repeated for its panel in the headset
        smoothing,  // the commands of both eyes' motion pass and DLSS recorded and sent
        copies,     // the headset's images acquired, the pictures copied into them, the images released
        submit,     // the frame handed to the headset
        replay,     // in the renderer, One Run: the eye's passes played again for the other eye
        measuring,  // the reading of the clock in the hooks, which is in the parts above
    };

    static constexpr std::size_t kParts = 16;

    // The mod's own work on the processor, for the performance view: its hooks in the game's renderer and outside
    // it, its passes after each eye, the interface's panel, the smoothing's commands, the copies into the headset's
    // images and the frame handed to the headset. The game's renderer itself, also when it is asked for the seat, is
    // the game's; the measuring is in the parts it measures.
    static constexpr std::array<Part, 10> kModParts{Part::uniforms, Part::draws,  Part::passes,    Part::eyePasses,
                                                    Part::outside,  Part::panels, Part::smoothing, Part::copies,
                                                    Part::submit,   Part::replay};

    struct Name {
        std::string_view column;  // in the table of frames
        std::string_view words;   // in the log
    };

    static constexpr std::array<Name, kParts> kPartNames{{
        {"headset", "waiting for the headset"},
        {"window", "waiting for the window"},
        {"limit", "waiting for the frame rate limit"},
        {"drawing", "drawing"},
        {"seat", "asking for the seat"},
        {"uniforms", "the shader constants"},
        {"draws", "the draws checked"},
        {"passes", "the passes followed"},
        {"eye_passes", "the mod's passes after an eye"},
        {"outside", "the same hooks outside the renderer"},
        {"panels", "the interface's panel"},
        {"smoothing", "DLSS's commands"},
        {"copies", "the copies into the headset's images"},
        {"submit", "handing the frame to the headset"},
        {"replay", "the eye's passes played again"},
        {"measuring", "the measuring itself"},
    }};

    // What the render thread spent on a part of this frame.
    void add(Part part, double time) {
        parts_.at(static_cast<std::size_t>(part)) += time;
    }

    // What the graphics card spent on a frame, some frames later.
    void addGraphics(const GraphicsTimes &times) {
        graphics_.add(times.whole);
        for (std::size_t i = 0; i < kGraphicsParts; i++) {
            graphicsNow_.parts.at(i) += times.parts.at(i);
        }
        graphicsNow_.whole += times.whole;
        graphicsNow_.queued += times.queued;
        graphicsNow_.idle += times.idle;
        graphicsCount_++;
    }

    // Where the view of this frame looks, seen from above, for the frames' table. Degrees, positive to the right.
    struct Turn {
        double displayMs = 0.0;             // when the headset will show it, by OpenXR's clock
        double gameHeading = 0.0;           // as the game and the player's looking around have it, without the head
        double shownHeading = 0.0;          // evened out, without the head
        std::optional<double> seatHeading;  // the machine's seat's, when the view is from one
    };

    void setTurn(const Turn &turn) {
        turn_ = turn;
    }

    // How long before its display time the frame before was with the headset (xrEndFrame returned), milliseconds.
    void setLead(std::optional<double> lead) {
        lead_ = lead;
    }

    // What the game did to its world in this frame, for the frames' table, where its functions are timed
    // (src/gamedata/step_hook.h). The game makes a step in two parts, which may fall in two frames.
    struct Steps {
        int ended = 0;           // steps whose second part ran
        int begun = 0;           // steps whose first part ran
        double firstMs = 0.0;    // in the first parts
        double secondMs = 0.0;   // in the second parts
        double betweenMs = 0.0;  // in working out what is drawn between two steps
    };

    void setSteps(const Steps &steps) {
        steps_ = steps;
    }

    // How long the game's render thread waited for the graphics card to end commands of its own (SDL_WaitForGPUFences),
    // milliseconds, for the frames' table: it is left in the times above and the game's own, and told apart here.
    void addFenceWait(double time) {
        fenceMs_ += time;
    }

    // Each frame's times are also kept as lines of a table (comma-separated, under rowsHeader()), until taken: to find
    // the frames that come late, which the averages hide. Their room is made once.
    void keepRows() {
        constexpr std::size_t kRoom = std::size_t{1} << 20U;  // bytes: 10 s at 144 Hz takes about 400 KB
        keepingRows_ = true;
        rows_.reserve(kRoom);
    }

    // The rows since the last time, then none.
    std::string takeRows() {
        std::string taken = std::move(rows_);
        rows_.clear();
        rows_.reserve(taken.capacity());
        return taken;
    }

    // In each row: the time of day of the frame's end, the frame, the processor's share of it (without the
    // waits), then the processor's parts, the graphics card's whole time, its wait on the queue and the
    // time it had nothing of the frame to do (GraphicsTimes::idle, in none of the others), and the graphics card's
    // parts; milliseconds. The graphics card's times are the ones that arrived in that frame, for a frame a few before;
    // 0 when none did, and their average when those of several frames did. Last the rate the headset wants frames at
    // (Headset::periodMs), frames a second; 0 before the headset's first frame. And the
    // frame's display time and headings (Turn): nan for a frame the headset does not show, or without a seat. And how
    // early the frame before came (setLead): nan where the headset's software does not tell. Last the steps of its
    // world the game ended and began in the frame and the time in their parts (Steps): nan where they are not timed.
    // And the frame's waits (Wait).
    static std::string rowsHeader() {
        std::string header = "day_ms,frame_ms,processor_ms";
        for (const Name &name : kPartNames) {
            std::format_to(std::back_inserter(header), ",{}_ms", name.column);
        }
        header += ",graphics_ms,queue_ms,gpu_idle_ms";
        for (const GraphicsPartName &name : kGraphicsPartNames) {
            std::format_to(std::back_inserter(header), ",{}_ms", name.column);
        }
        return header + ",headset_hz,display_ms,game_heading_deg,shown_heading_deg,seat_heading_deg,lead_ms,ticks,"
                        "ticks_begun,step_first_ms,step_second_ms,step_between_ms,fence_ms\n";
    }

    // The lines for the log: the frame as a whole, the mod's parts on the processor, the graphics card's parts.
    struct Report {
        std::string whole;
        std::string processor;
        std::string graphics;
    };

    // The frame the last endFrame() ended, milliseconds: none when it began the times, or after resume().
    struct Last {
        double frame = 0.0;      // from the end of the frame before
        double processor = 0.0;  // without the waits for the headset, the window and the Frame Rate Limit
        double mod = 0.0;        // the mod's own parts of that (kModParts)
        // The graphics card's work on a frame a few before (workOf), and the mod's share of it, when one arrived in
        // this frame; their average when several did.
        std::optional<double> graphics;
        double graphicsMod = 0.0;
    };

    const std::optional<Last> &last() const {
        return last_;
    }

    // Measuring again after a pause: the next frame begins at the next endFrame(), and the time between is no frame.
    void resume() {
        frameStartMs_.reset();
        parts_ = {};
        graphicsNow_ = {};
        graphicsCount_ = 0;
    }

    // At the end of each frame, with the time now and how often the headset wants a frame, and the time of day for the
    // rows. Every ten seconds, the lines for the log.
    std::optional<Report> endFrame(double nowMs, double periodMs, double dayMs = 0.0) {
        constexpr double kReportEveryMs = 10'000.0;
        last_.reset();
        if (frameStartMs_) {
            addFrame(nowMs - *frameStartMs_, periodMs, dayMs);
        }
        graphicsNow_ = {};
        graphicsCount_ = 0;
        frameStartMs_ = nowMs;
        parts_ = {};
        turn_.reset();
        lead_.reset();
        steps_.reset();
        fenceMs_ = 0.0;
        if (!reportedMs_) {
            reportedMs_ = nowMs;
        }
        if (nowMs - *reportedMs_ < kReportEveryMs || frames_ == 0) {
            return std::nullopt;
        }
        Report lines{
            .whole = report(nowMs - *reportedMs_, periodMs),
            .processor = partsReport("timing, the mod on the processor", kPartNames, partSpreads_,
                                     static_cast<std::size_t>(Part::uniforms)),
            .graphics = partsReport("timing, the graphics card", kGraphicsPartNames, graphicsSpreads_, 0) +
                        std::format("; waiting on the queue {:.2f} ({:.2f}); idle before the drawing, in no other time "
                                    "{:.2f} ({:.2f})",
                                    queued_.average(), queued_.mostOfThem(), idle_.average(), idle_.mostOfThem())};
        reportedMs_ = nowMs;
        frames_ = 0;
        sums_ = {};
        processor_ = {};
        graphics_ = {};
        queued_ = {};
        idle_ = {};
        partSpreads_ = {};
        graphicsSpreads_ = {};
        return lines;
    }

  private:
    // The average of some times, and what 95 of 100 stay under, to a tenth of a millisecond.
    class Spread {
      public:
        void add(double time) {
            const double place = std::clamp(time / kStepMs, 0.0, static_cast<double>(kSteps - 1));
            counts_.at(static_cast<std::size_t>(place))++;
            sum_ += time;
            count_++;
        }

        double average() const {
            return count_ == 0 ? 0.0 : sum_ / static_cast<double>(count_);
        }

        double mostOfThem() const {
            constexpr std::size_t kOf = 100;
            constexpr std::size_t kMost = 95;
            std::size_t seen = 0;
            for (std::size_t i = 0; i < kSteps; i++) {
                seen += counts_.at(i);
                if (count_ != 0 && seen * kOf >= count_ * kMost) {
                    return static_cast<double>(i + 1) * kStepMs;
                }
            }
            return 0.0;
        }

      private:
        static constexpr double kStepMs = 0.1;
        static constexpr std::size_t kSteps = 500;
        std::array<std::size_t, kSteps> counts_{};
        double sum_ = 0.0;
        std::size_t count_ = 0;
    };

    // The same for a part, whose times are from a microsecond to many milliseconds: in steps of a sixth more each, so
    // what 95 of 100 stay under is told to a sixth, with little memory for each part.
    class PartSpread {
      public:
        void add(double time) {
            const double steps = time > kLeastMs ? std::log(time / kLeastMs) / std::log(kStep) + 1.0 : 0.0;
            counts_.at(static_cast<std::size_t>(std::min(steps, static_cast<double>(kSteps - 1))))++;
            sum_ += time;
            count_++;
        }

        double average() const {
            return count_ == 0 ? 0.0 : sum_ / static_cast<double>(count_);
        }

        double mostOfThem() const {
            constexpr std::uint32_t kOf = 100;
            constexpr std::uint32_t kMost = 95;
            std::uint32_t seen = 0;
            for (std::size_t i = 0; i < kSteps; i++) {
                seen += counts_.at(i);
                if (count_ != 0 && seen * kOf >= count_ * kMost) {
                    return i == 0 ? 0.0 : kLeastMs * std::pow(kStep, static_cast<double>(i));
                }
            }
            return 0.0;
        }

      private:
        static constexpr double kLeastMs = 0.001;
        static constexpr double kStep = 7.0 / 6.0;
        static constexpr std::size_t kSteps = 80;  // up to 190 ms
        std::array<std::uint32_t, kSteps> counts_{};
        double sum_ = 0.0;
        std::uint32_t count_ = 0;
    };

    void addFrame(double time, double periodMs, double dayMs) {
        frames_++;
        for (std::size_t i = 0; i < kParts; i++) {
            sums_.at(i) += parts_.at(i);
            partSpreads_.at(i).add(parts_.at(i));
        }
        const double waiting = part(parts_, Part::headset) + part(parts_, Part::window) + part(parts_, Part::limit);
        const double processor = std::max(time - waiting, 0.0);
        processor_.add(processor);
        if (graphicsCount_ > 1) {
            // Of one frame, as the others: the average of those that arrived together.
            const double frames = graphicsCount_;
            graphicsNow_.whole /= frames;
            graphicsNow_.queued /= frames;
            graphicsNow_.idle /= frames;
            for (double &value : graphicsNow_.parts) {
                value /= frames;
            }
        }
        double mod = 0.0;
        for (const Part which : kModParts) {
            mod += part(parts_, which);
        }
        last_ = Last{.frame = time, .processor = processor, .mod = mod, .graphics = std::nullopt, .graphicsMod = 0.0};
        if (graphicsCount_ != 0) {
            const double work = workOf(graphicsNow_);
            last_->graphics = work;
            last_->graphicsMod = std::max(modsShare(graphicsNow_) - (graphicsNow_.whole - work), 0.0);
            queued_.add(graphicsNow_.queued);
            idle_.add(graphicsNow_.idle);
            for (std::size_t i = 0; i < kGraphicsParts; i++) {
                graphicsSpreads_.at(i).add(graphicsNow_.parts.at(i));
            }
        }
        if (keepingRows_) {
            addRow(time, processor, periodMs, dayMs);
        }
    }

    void addRow(double time, double processor, double periodMs, double dayMs) {
        const auto out = std::back_inserter(rows_);
        std::format_to(out, "{:.0f},{:.3f},{:.3f}", dayMs, time, processor);
        for (const double value : parts_) {
            std::format_to(out, ",{:.3f}", value);
        }
        std::format_to(out, ",{:.3f},{:.3f},{:.3f}", graphicsNow_.whole, graphicsNow_.queued, graphicsNow_.idle);
        for (const double value : graphicsNow_.parts) {
            std::format_to(out, ",{:.3f}", value);
        }
        constexpr double kMsPerSecond = 1000.0;
        std::format_to(out, ",{:.1f}", periodMs > 0.0 ? kMsPerSecond / periodMs : 0.0);
        constexpr double kNone = std::numeric_limits<double>::quiet_NaN();
        const Turn turn = turn_.value_or(
            Turn{.displayMs = kNone, .gameHeading = kNone, .shownHeading = kNone, .seatHeading = std::nullopt});
        std::format_to(out, ",{:.3f},{:.4f},{:.4f},{:.4f},{:.3f}", turn.displayMs, turn.gameHeading, turn.shownHeading,
                       turn.seatHeading.value_or(kNone), lead_.value_or(kNone));
        if (steps_) {
            std::format_to(out, ",{},{},{:.3f},{:.3f},{:.3f}", steps_->ended, steps_->begun, steps_->firstMs,
                           steps_->secondMs, steps_->betweenMs);
        } else {
            rows_ += ",nan,nan,nan,nan,nan";
        }
        std::format_to(out, ",{:.3f}\n", fenceMs_);
    }

    static double part(const std::array<double, kParts> &times, Part which) {
        return times.at(static_cast<std::size_t>(which));
    }

    std::string report(double time, double periodMs) const {
        constexpr double kMsPerSecond = 1000.0;
        const double frames = frames_;
        const auto average = [&](Part which) {
            return part(sums_, which) / frames;
        };
        // The mod's own work outside the game's renderer is not the game's.
        const double own = processor_.average() - average(Part::drawing) - average(Part::seat) -
                           average(Part::outside) - average(Part::panels) - average(Part::smoothing) -
                           average(Part::copies) - average(Part::submit);
        return std::format(
            "timing: {:.0f} frames per second, the headset wants {:.0f}. Graphics card {:.1f} ms, {:.1f} in "
            "the slow ones. Processor {:.1f} ms, {:.1f} in the slow ones: {:.1f} drawing, {:.1f} asking for "
            "the seat, {:.1f} the game's own. Waiting for the headset {:.1f} ms, for the window {:.1f} ms, for the "
            "frame rate limit {:.1f} ms",
            frames * kMsPerSecond / time, periodMs > 0.0 ? kMsPerSecond / periodMs : 0.0, graphics_.average(),
            graphics_.mostOfThem(), processor_.average(), processor_.mostOfThem(), average(Part::drawing),
            average(Part::seat), own, average(Part::headset), average(Part::window), average(Part::limit));
    }

    // Each part's average and, in brackets, what 95 of 100 frames stay under, from the part numbered `first` on.
    template <class Names, class Spreads>
    static std::string partsReport(std::string_view title, const Names &names, const Spreads &spreads,
                                   std::size_t first) {
        std::string line = std::format("{}, ms a frame (in the slow ones)", title);
        for (std::size_t i = first; i < names.size(); i++) {
            std::format_to(std::back_inserter(line), "{} {} {:.2f} ({:.2f})", i == first ? ":" : ";", names.at(i).words,
                           spreads.at(i).average(), spreads.at(i).mostOfThem());
        }
        return line;
    }

    std::array<double, kParts> parts_{};  // of this frame
    std::array<double, kParts> sums_{};   // since the last report
    Spread processor_;
    Spread graphics_;
    PartSpread queued_;
    PartSpread idle_;
    std::array<PartSpread, kParts> partSpreads_;
    std::array<PartSpread, kGraphicsParts> graphicsSpreads_;
    std::optional<double> frameStartMs_;
    std::optional<double> reportedMs_;
    int frames_ = 0;
    GraphicsTimes graphicsNow_;  // the graphics card's times that came in this frame
    int graphicsCount_ = 0;      // of how many frames
    bool keepingRows_ = false;
    std::string rows_;
    std::optional<Last> last_;
    std::optional<Turn> turn_;  // this frame's
    std::optional<double> lead_;
    std::optional<Steps> steps_;  // this frame's
    double fenceMs_ = 0.0;        // this frame's
};

}  // namespace dtvr
