// update_download.cpp - the download of an update: from the release's own address on GitHub to a checked file.
#include "launcher/update_download.h"
#include <chrono>
#include <span>
#include "launcher/windows_web.h"

namespace dtvr::launcher {
namespace {

constexpr int kPatienceMs = 15000;  // without a byte: a network that has gone, not a slow one

}  // namespace

Text wordsFor(DownloadResult result) {
    switch (result) {
        case DownloadResult::cancelled:
            return Text::updateCancelled;
        case DownloadResult::notSaved:
            return Text::updateNotSaved;
        case DownloadResult::wrongFile:
            return Text::updateWrongFile;
        case DownloadResult::ready:
            return Text::updateNotStarted;
        case DownloadResult::noDownload:
            break;
    }
    return Text::updateNoDownload;
}

UpdateDownload::UpdateDownload(const std::string &version, const ExpectedFile &expected) : expected_(expected) {
    // NOLINTNEXTLINE(bugprone-exception-escape): std::async keeps an exception for result()
    thread_ = std::async(std::launch::async, [this, version] { return download(version); });
}

UpdateDownload::~UpdateDownload() {
    cancel();  // thread_, which goes before the other members, waits for the end
}

void UpdateDownload::cancel() {
    cancelled_ = true;
}

float UpdateDownload::progress() const {
    return static_cast<float>(static_cast<double>(received_.load()) / static_cast<double>(expected_.size));
}

bool UpdateDownload::finished() const {
    return thread_.valid() && thread_.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

DownloadResult UpdateDownload::result() {
    const DownloadResult ended = thread_.get();
    return cancelled_ ? DownloadResult::cancelled : ended;  // also when the player cancels at the very end
}

bool UpdateDownload::run() {
    return file_.run();
}

DownloadResult UpdateDownload::download(const std::string &version) {
    if (!file_.create(installerName(version))) {
        return DownloadResult::notSaved;
    }
    bool saved = true;
    bool fits = true;
    const bool whole = httpsGet(installerUrl(version), kPatienceMs, [&](std::span<const char> piece) {
        fits = received_ + piece.size() <= expected_.size;  // no more than it is to be, whatever is sent
        saved = !fits || file_.write(piece);
        received_ += piece.size();
        return fits && saved && !cancelled_;
    });
    if (!saved) {
        return DownloadResult::notSaved;
    }
    if (!fits) {
        return DownloadResult::wrongFile;
    }
    if (!whole || received_ != expected_.size) {
        return DownloadResult::noDownload;
    }
    return file_.check(expected_) ? DownloadResult::ready : DownloadResult::wrongFile;
}

}  // namespace dtvr::launcher
