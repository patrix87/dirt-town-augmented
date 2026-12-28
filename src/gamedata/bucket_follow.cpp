// bucket_follow.cpp - a hook on the function the game reads its camera settings with, or on the one that reads them
// all.
#include "gamedata/bucket_follow.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Reads a setting by its name. Signature found by dirttown-vr-mod.
using SettingReader = void (*)(void *table, const char *name, float *value);

// Reads all the settings of a file into an object. Its result is an int; what is behind the second argument is the
// file's name, passed on as it is (build 27700264, 0x53cc0, called at 0x56441).
using SettingsLoader = std::int64_t (*)(std::byte *settings, void *file);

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

struct Loader {
    SettingsLoader original = nullptr;
    std::size_t shareAt = 0;  // in the settings, bytes: a float
};

Loader &loader() {
    static Loader instance;
    return instance;
}

// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
std::int64_t loadSettings(std::byte *settings, void *file) {
    const Loader &game = loader();
    if (game.original == nullptr) {
        return 0;  // cannot be: the hook is put in before the game reads its settings
    }
    const std::int64_t result = game.original(settings, file);
    if (settings == nullptr || game.shareAt == 0) {
        return result;
    }
    float share = 0.0F;
    std::memcpy(&share, settings + game.shareAt, sizeof share);
    if (!(share >= 0.0F && share <= 1.0F)) {  // not a share of the way: not the setting, and left alone
        log::info("the game's setting for the cab camera is not as expected ({}); the bucket may move the view", share);
        return result;
    }
    log::info("the cab camera does not follow the bucket; the game's goes {} of the way", share);
    share = 0.0F;
    std::memcpy(settings + game.shareAt, &share, sizeof share);
    return result;
}

// Whether the function that reads all the settings is hooked, where the game has none that reads one.
bool replaceSettingsLoader() {
    void *original = nullptr;
    const std::optional<std::size_t> shareAt =
        replaceLoader(kFollowShare, reinterpret_cast<void *>(&loadSettings), original);
    if (!shareAt) {
        return false;
    }
    loader() = {.original = reinterpret_cast<SettingsLoader>(original), .shareAt = *shareAt};
    return true;
}

}  // namespace

void leaveBucketAlone() {
    if (!replaceReader({kFollowShare, "cab.follow_smooth", "cab.pitch_deg"}, &readSetting, original()) &&
        !replaceSettingsLoader()) {
        log::write("the game's function that reads its camera settings was not found; the bucket may move the view");
    }
}

}  // namespace dtvr::gamedata
