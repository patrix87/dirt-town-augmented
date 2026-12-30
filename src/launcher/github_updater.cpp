// github_updater.cpp - the updater of the usual version: asks GitHub for the latest release at start, and downloads and
// runs its installer when the player says so.
#include <chrono>
#include <cstdint>
#include <future>
#include <optional>
#include <string>
#include <utility>
#include <SDL3/SDL.h>
#include "common/texts.h"
#include "launcher/install_place.h"
#include "launcher/release_check.h"
#include "launcher/release_notes.h"
#include "launcher/update_download.h"
#include "launcher/update_file.h"
#include "launcher/update_panel.h"
#include "launcher/updater.h"
#include "launcher/windows_system.h"
#include "launcher/windows_web.h"
#include "dtvr_version.h"  // DTVR_INSTALLER_ID, written by CMake

namespace dtvr::launcher {
namespace {

constexpr std::uint64_t kGameCheckEveryMs = 1000;  // whether the mod is in use, while the panel is open

// Whether a newer release is out, asked at start out of the window's way. Nothing is said when GitHub cannot be
// reached. Before that, on the same thread, what updates installed earlier left in the temporary folder goes.
std::future<std::optional<Release>> askLatestRelease() {
    return std::async(std::launch::async, [] {
        removeOldUpdates();
        const std::optional<std::string> answer = httpsText(kLatestReleaseUrl);
        return answer ? parseLatestRelease(*answer) : std::nullopt;
    });
}

class GitHubUpdater final : public Updater {
  public:
    explicit GitHubUpdater(std::filesystem::path modDll) : modDll_(std::move(modDll)), latest_(askLatestRelease()) {}

    void act(LauncherAction action, LauncherView &view) override {
        if (!view.update) {
            return;
        }
        UpdatePanel &panel = *view.update;
        const Release &release = panel.release;
        if (action == LauncherAction::ShowUpdate) {
            show(panel, view.gameRunning);
        } else if (action == LauncherAction::OpenReleasePage) {
            SDL_OpenURL(releasePage(release.version).c_str());
        } else if (action == LauncherAction::CancelUpdate && download_) {
            download_->cancel();
            panel.cancelling = true;
        } else if (action == LauncherAction::Update && !download_ && release.installer) {
            panel.problem.clear();
            download_.emplace(release.version, *release.installer);
            panel.progress = 0.0f;
        }
    }

    bool follow(LauncherView &view) override {
        takeAnswer(view);
        if (!view.update) {
            return true;
        }
        if (SDL_GetTicks() - checked_ >= kGameCheckEveryMs) {
            checked_ = SDL_GetTicks();
            if (view.update->open) {
                view.update->gameRunning = modInUse(view.gameRunning);
            }
        }
        return followDownload(view, *view.update);
    }

  private:
    // Whether the mod is in use, so that its files cannot be replaced: also by a game another launcher started.
    bool modInUse(bool gameRunning) const {
        return gameRunning || isLoaded(modDll_);
    }

    // The panel, as things are now.
    void show(UpdatePanel &panel, bool gameRunning) const {
        panel.installed = isInstalledCopy(installLocation(DTVR_INSTALLER_ID), modDll_.parent_path().parent_path());
        panel.gameRunning = modInUse(gameRunning);
        panel.problem.clear();
        panel.open = true;
    }

    // GitHub's answer, once, when it is there.
    void takeAnswer(LauncherView &view) {
        if (!latest_ || latest_->wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return;
        }
        const std::optional<Release> release = latest_->get();
        latest_.reset();
        if (release && isNewer(release->version, view.version)) {
            view.update.emplace();
            view.update->release = *release;
            view.update->notes = plainNotes(release->notes);
        }
    }

    // How far the download is, if there is one, and at its end the installer started. False once it is.
    bool followDownload(const LauncherView &view, UpdatePanel &panel) {
        if (!download_) {
            return true;
        }
        panel.progress = download_->progress();
        if (!download_->finished()) {
            return true;
        }
        const DownloadResult result = download_->result();
        panel.gameRunning = modInUse(view.gameRunning);
        if (result == DownloadResult::ready && !panel.gameRunning && download_->run()) {
            return false;
        }
        download_.reset();  // with the file
        panel.progress.reset();
        panel.cancelling = false;
        // The panel says by itself that the game runs, when that is why.
        panel.problem =
            result == DownloadResult::ready && panel.gameRunning ? std::string() : view.tabs.texts.of(wordsFor(result));
        return true;
    }

    std::filesystem::path modDll_;
    std::optional<std::future<std::optional<Release>>> latest_;
    std::optional<UpdateDownload> download_;  // of the newer release's installer, once the player asked for it
    std::uint64_t checked_ = 0;               // SDL's milliseconds
};

}  // namespace

std::unique_ptr<Updater> makeUpdater(LauncherView & /*view*/, const std::filesystem::path &modDll) {
    return std::make_unique<GitHubUpdater>(modDll);
}

}  // namespace dtvr::launcher
