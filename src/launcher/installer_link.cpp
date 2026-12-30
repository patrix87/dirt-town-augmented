// installer_link.cpp - in the place of the updater in the Nexus Mods version, which must not go online: a panel that
// says where the version with updates is, and its page opened in the player's browser when they press the button.
#include <SDL3/SDL.h>
#include "launcher/installer_panel.h"
#include "launcher/updater.h"

namespace dtvr::launcher {
namespace {

class InstallerLink final : public Updater {
  public:
    void act(LauncherAction action, LauncherView &view) override {
        if (action == LauncherAction::ShowUpdate && view.installer) {
            view.installer->open = true;
        } else if (action == LauncherAction::OpenReleasePage) {
            SDL_OpenURL(kInstallerPage);
        }
    }

    bool follow(LauncherView & /*view*/) override {
        return true;
    }
};

}  // namespace

std::unique_ptr<Updater> makeUpdater(LauncherView &view, const std::filesystem::path & /*modDll*/) {
    view.installer.emplace();
    return std::make_unique<InstallerLink>();
}

}  // namespace dtvr::launcher
