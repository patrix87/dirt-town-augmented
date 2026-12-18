// bucket_follow.cpp - a hook on the function the game reads its camera settings with.
#include "gamedata/bucket_follow.h"
#include <string_view>
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Reads a setting by its name. Signature found by dirttown-vr-mod.
using SettingReader = void (*)(void *table, const char *name, float *value);

constexpr std::string_view kFollowShare = "cab.follow_share";  // how much of the way to the bucket the view goes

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
    if (name != nullptr && value != nullptr && name == kFollowShare) {
        log::info("the cab camera does not follow the bucket; the game's goes {} of the way", *value);
        *value = 0.0f;
    }
}

}  // namespace

void leaveBucketAlone() {
    if (!replaceReader({kFollowShare, "cab.follow_smooth", "cab.pitch_deg"}, &readSetting, original())) {
        log::write("the game's function that reads its camera settings was not found; the bucket may move the view");
    }
}

}  // namespace dtvr::gamedata
