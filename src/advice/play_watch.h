// play_watch.h - follows how long the frames of a VR session work, for the recommendations in the Comfort tab
// (src/common/performance_advice.h), and keeps the last session that told enough in a file beside the settings
// (src/common/play_record.h).
// Cost in VR: some comparisons and three counts a frame. Flat, nothing calls it but the menu.
// Everything runs on the game's render thread; the file is written on a thread of Windows' pool.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <windows.h>
#include "common/performance_advice.h"
#include "common/play_record.h"
#include "common/steamvr_settings.h"
#include "common/work_history.h"

namespace dtvr {

class PlayWatch {
  public:
    PlayWatch() = default;

    ~PlayWatch() {
        stop();
    }

    PlayWatch(const PlayWatch &) = delete;
    PlayWatch &operator=(const PlayWatch &) = delete;
    PlayWatch(PlayWatch &&) = delete;
    PlayWatch &operator=(PlayWatch &&) = delete;

    // Once, before the first frame: reads the last session's file.
    void start(std::filesystem::path file);

    // A headset has connected, as the game started or later: steamVr, SteamVR runs it, so that its settings count, and
    // are read. With another VR software than before, the counting starts afresh.
    void headsetConnected(bool steamVr);

    // The game ends: what was measured since the last writing goes to the file, before this returns.
    void stop();

    // SteamVR's render resolution as the headset connected, percent; 0: not known.
    int steamVrScale() const {
        return steamVr_.renderScale;
    }

    // At the end of each frame of a session in the headset.
    struct Frame {
        double nowMs = 0.0;                // the processor's clock
        double waitedMs = 0.0;             // of the frame, for the headset, the window and the Frame Rate Limit
        std::optional<double> graphicsMs;  // the graphics card's work on a frame a few before (workOf)
        bool counts = false;               // the headset showed the frame, and the game was played
        double periodMs = 0.0;             // how often the headset wants a frame
    };

    // setup: what the frame was drawn with. When it is another than the frame's before, the counting starts afresh.
    void frame(const Frame &frame, const PlaySetup &setup);

    // A moment for the file, as the headset is taken off: what was measured goes to it, when it tells enough.
    void save();

    // The advice now, for a player with these settings: from this session once it has begun, else from the last one.
    // Some hundreds of additions: for the menu, not for every frame.
    Advice advice(const AdviceContext &now) const;

  private:
    struct WorkEnd {
        void operator()(TP_WORK *work) const {
            WaitForThreadpoolWorkCallbacks(work, FALSE);
            CloseThreadpoolWork(work);
        }
    };

    static void CALLBACK write(PTP_CALLBACK_INSTANCE instance, void *watch, PTP_WORK work);

    std::filesystem::path file_;
    SteamVrSettings steamVr_;
    std::optional<PlayRecord> last_;  // the last session's, from the file
    PlayRecord now_;                  // this session's setup; its work is in history_
    WorkHistory history_;
    HeadsetRate rate_;
    double leastPlayMs_ = kLeastPlayMs;  // for the file
    std::optional<double> endedAt_;      // the frame before
    double writtenMs_ = 0.0;             // of play, in the file
    bool began_ = false;                 // a frame of this session counted
    PlayRecord toWrite_;                 // the pool thread's from save() until it has written
    std::atomic<bool> failed_ = false;   // the last writing
    std::unique_ptr<TP_WORK, WorkEnd> writer_;
};

}  // namespace dtvr
