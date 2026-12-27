// play_watch.cpp - counting a VR session's frames, and writing them out of the frames' way.
#include "advice/play_watch.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>
#include <system_error>
#include <utility>
#include "mod/log.h"
#include "steam/steam_folder.h"

namespace dtvr {
namespace {

// How much more play before the file is written again: what a crash may lose.
constexpr double kWriteEveryMs = 300'000.0;

// The least play the file is written for: three minutes, or fewer for the tests (DTVR_LEAST_PLAY_MS in the
// environment), whose game lasts seconds.
double leastPlayMs() {
    std::array<char, 16> text{};
    const DWORD length = GetEnvironmentVariableA("DTVR_LEAST_PLAY_MS", text.data(), static_cast<DWORD>(text.size()));
    int least = 0;
    if (length == 0 || length >= text.size() ||
        std::from_chars(text.data(), text.data() + length, least).ec != std::errc() || least < 0) {
        return kLeastPlayMs;
    }
    return least;
}

}  // namespace

void PlayWatch::start(std::filesystem::path file) {
    file_ = std::move(file);
    leastPlayMs_ = leastPlayMs();
    last_ = loadPlayRecord(file_);
    log::write(last_ ? "advice: the last VR session's measurements are read"
                     : "advice: no measurements of an earlier VR session");
}

void PlayWatch::headsetConnected(bool steamVr) {
    if (steamVr != now_.steamVr) {
        save();  // what the other one told, if enough
        history_.restart();
        writtenMs_ = 0.0;
    }
    steamVr_ = {};
    if (steamVr) {
        steamVr_ = readSteamVrSettings();
        rate_.isSetTo(steamVr_.refreshHz);
        log::info("advice: SteamVR's settings: render resolution {} %, refresh rate {} Hz (0: not known){}",
                  steamVr_.renderScale, steamVr_.refreshHz, steamVr_.valveIndex ? ", a Valve Index" : "");
    }
    now_.steamVr = steamVr;
    now_.valveIndex = steamVr_.valveIndex;
}

void PlayWatch::stop() {
    save();
    writer_.reset();  // once it has written
    if (failed_.exchange(false)) {
        log::write("advice: the session's measurements could not be written");
    }
}

void PlayWatch::frame(const Frame &frame, const PlaySetup &setup) {
    const std::optional<double> before = std::exchange(endedAt_, frame.nowMs);
    if (setup != now_.setup) {
        save();  // what the old setup told, if enough
        now_.setup = setup;
        history_.restart();
        writtenMs_ = 0.0;
    }
    if (!before) {
        return;
    }
    if (frame.counts) {
        began_ = true;
        rate_.sees(frame.periodMs);
    }
    const double interval = frame.nowMs - *before;
    history_.add({.intervalMs = interval,
                  .processorMs = std::max(interval - frame.waitedMs, 0.0),
                  .graphicsMs = frame.graphicsMs,
                  .counts = frame.counts});
    if (history_.work().playedMs - writtenMs_ >= kWriteEveryMs) {
        save();
    }
}

// In play, once in five minutes of it: a copy of some kilobytes and a call that hands it to Windows' pool; the words
// and the file are made there.
void PlayWatch::save() {
    const double played = history_.work().playedMs;
    if (played < leastPlayMs_ || played <= writtenMs_ || history_.work().longer.total() == 0) {
        return;
    }
    if (!writer_) {
        writer_.reset(CreateThreadpoolWork(&PlayWatch::write, this, nullptr));
        if (!writer_) {
            return;
        }
    }
    WaitForThreadpoolWorkCallbacks(writer_.get(), FALSE);  // done minutes ago
    writtenMs_ = played;
    toWrite_ = now_;
    toWrite_.headsetHz = rate_.hz();
    toWrite_.work = history_.work();
    SubmitThreadpoolWork(writer_.get());
}

// On a thread of Windows' pool.
void CALLBACK PlayWatch::write(PTP_CALLBACK_INSTANCE /*instance*/, void *watch, PTP_WORK /*work*/) {
    auto &self = *static_cast<PlayWatch *>(watch);
    self.failed_.store(!savePlayRecord(self.file_, self.toWrite_));
}

Advice PlayWatch::advice(const AdviceContext &now) const {
    if (!began_) {
        return adviceOf(last_ ? &*last_ : nullptr, now);
    }
    PlayRecord record = now_;
    record.headsetHz = rate_.hz();
    record.work = history_.work();
    return adviceOf(&record, now);
}

}  // namespace dtvr
