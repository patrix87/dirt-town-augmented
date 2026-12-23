// mirror_view.cpp - a hook on the function the game reads how its machines look with, for its mirrors' width.
#include "gamedata/mirror_view.h"
#include <string_view>
#include "common/settings.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Reads a setting by its name.
using SettingReader = void (*)(void *table, const char *name, float *value);

// How much wider than a flat mirror they show: outside a cab, and in one. The meaning is from DirtTownVR's notes
// (its mirror_math.h: the mirror's camera is at 1 / this of the eye's reflection's distance from the glass).
constexpr std::string_view kWide = "machine.mirror_wide";
constexpr std::string_view kCabWide = "machine.cab_mirror_wide";

// The game's function, and the player's choice: both set once, before the hook is on.
struct MirrorHook {
    SettingReader original = nullptr;
    int percent = kDefaultMirrorView;
};

MirrorHook &hook() {
    static MirrorHook state{};
    return state;
}

// On the game's thread, as it loads its settings: a few times a game, when it loads a map.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
void readSetting(void *table, const char *name, float *value) {
    const MirrorHook &mirrors = hook();
    if (mirrors.original == nullptr) {
        return;  // cannot be: it is set before the hook is on
    }
    mirrors.original(table, name, value);
    if (name != nullptr && value != nullptr && (name == kWide || name == kCabWide)) {
        const float game = *value;
        *value = mirrorWidth(game, mirrors.percent);
        log::info("mirrors: {} is {:.2f} instead of {:.2f}", name, *value, game);
    }
}

}  // namespace

void setMirrorView(int percent) {
    if (percent == kDefaultMirrorView) {
        log::info("mirrors: as wide as the game makes them");
        return;  // no hook: the game's own costs nothing
    }
    hook().percent = percent;
    if (!replaceReader({kWide, kCabWide, "machine.mirror_reach"}, &readSetting, hook().original)) {
        log::write("the game's function that reads how its machines look was not found; the mirrors stay as the game "
                   "makes them");
    }
}

}  // namespace dtvr::gamedata
