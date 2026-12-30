// updater.h - what the launcher does about newer versions, behind one interface: CMake's DTVR_UPDATER chooses between
// two makers of it. github_updater.cpp looks for a release on GitHub and installs it when the player says so;
// installer_link.cpp, for the Nexus Mods version, never goes online: it only says where a version that does is.
#pragma once
#include <filesystem>
#include <memory>
#include "launcher/launcher_view.h"

namespace dtvr::launcher {

// For the window's thread, between two frames.
class Updater {
  public:
    Updater() = default;
    Updater(const Updater &) = delete;
    Updater &operator=(const Updater &) = delete;
    virtual ~Updater() = default;

    // What the player asked for: ShowUpdate, Update, CancelUpdate or OpenReleasePage; the others do nothing.
    virtual void act(LauncherAction action, LauncherView &view) = 0;

    // Once a frame: brings what the view shows of it up to date. False once the launcher is to close, for its files to
    // be replaced by the installer that runs.
    virtual bool follow(LauncherView &view) = 0;
};

// modDll: the mod's library, by which the updater tells whether a game uses this copy.
std::unique_ptr<Updater> makeUpdater(LauncherView &view, const std::filesystem::path &modDll);

}  // namespace dtvr::launcher
