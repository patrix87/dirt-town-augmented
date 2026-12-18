// flat_mirrors.cpp - a hook on the function the game reads how its machines look with.
#include "gamedata/flat_mirrors.h"
#include <string_view>
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Reads a setting by its name.
using SettingReader = void (*)(void *table, const char *name, float *value);

// How much wider than a flat mirror they show: outside a cab, and in one. The meaning is from DirtTownVR's notes.
constexpr std::string_view kWide = "machine.mirror_wide";
constexpr std::string_view kCabWide = "machine.cab_mirror_wide";

SettingReader &original() {
    static SettingReader reader = nullptr;
    return reader;
}

// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
void readSetting(void *table, const char *name, float *value) {
    if (original() == nullptr) {
        return;  // cannot be: it is set before the hook is on
    }
    original()(table, name, value);
    if (name != nullptr && value != nullptr && (name == kWide || name == kCabWide)) {
        log::info("flat mirrors: {} is 1 instead of {}", name, *value);
        *value = 1.0f;
    }
}

}  // namespace

void flattenMirrors() {
    if (!replaceReader({kWide, kCabWide, "machine.mirror_reach"}, &readSetting, original())) {
        log::write("the game's function that reads how its machines look was not found; the mirrors stay wide");
    }
}

}  // namespace dtvr::gamedata
