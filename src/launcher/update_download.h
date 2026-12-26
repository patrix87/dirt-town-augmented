// update_download.h - Windows: downloads the installer of a newer release on a thread of its own, checks it and runs
// it.
#pragma once
#include <atomic>
#include <cstdint>
#include <future>
#include <string>
#include "common/texts.h"
#include "launcher/release_check.h"
#include "launcher/update_file.h"

namespace dtvr::launcher {

enum class DownloadResult : std::uint8_t {
    ready,      // downloaded, and checked to be the released file
    cancelled,  // by the player
    noDownload,
    notSaved,   // a full disk, most likely
    wrongFile,  // not the bytes GitHub's list of the release's files says: deleted, never run
};

// What to tell the player when nothing was installed: why, or for a ready one that the installer did not start.
Text wordsFor(DownloadResult result);

// Starts with its making, and only the player's word makes one. Its functions are for the window's thread.
class UpdateDownload {
  public:
    UpdateDownload(const std::string &version, const ExpectedFile &expected);
    UpdateDownload(const UpdateDownload &) = delete;
    UpdateDownload &operator=(const UpdateDownload &) = delete;
    // Cancels it if it goes on, waits for its end, and removes the file unless the installer runs.
    ~UpdateDownload();

    // It ends at the next piece of the file: at once, or in some seconds when the network has stopped answering.
    void cancel();

    // How much of the file there is, 0 to 1.
    float progress() const;

    bool finished() const;

    // How it ended: once, after finished().
    DownloadResult result();

    // Runs the installer, after a result of ready. Whether it started: then the launcher is to close.
    bool run();

  private:
    // On the thread. Not whether it was cancelled, which result() knows.
    DownloadResult download(const std::string &version);

    ExpectedFile expected_;
    UpdateFile file_;                          // the thread's until finished()
    std::atomic<std::uint64_t> received_ = 0;  // bytes
    std::atomic<bool> cancelled_ = false;
    std::future<DownloadResult> thread_;  // the last member: it uses the others
};

}  // namespace dtvr::launcher
