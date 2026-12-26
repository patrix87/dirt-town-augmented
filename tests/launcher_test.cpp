// launcher_test.cpp - the launcher's logic: Steam's file format, finding the game, planning its start.
#include "test.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "common/mod_input.h"
#include "common/text_file.h"
#include "common/upscalers.h"
#include "common/utf8.h"
#include "launcher/game_options.h"
#include "launcher/game_start.h"
#include "launcher/key_values.h"
#include "launcher/language_files.h"
#include "common/pad_capture.h"
#include "launcher/launcher_status.h"
#include "launcher/launcher_view.h"
#include "launcher/release_check.h"
#include "launcher/report.h"
#include "launcher/steam_library.h"
#include "launcher/vr_runtime.h"

namespace fs = std::filesystem;
using dtvr::launcher::findKey;
using dtvr::launcher::parseKeyValues;

namespace {

// A folder for one test, removed at the end of it.
class TemporaryFolder {
  public:
    explicit TemporaryFolder(const char *name) : path_(fs::temp_directory_path() / "dtvr_tests" / name) {
        fs::remove_all(path_);
        fs::create_directories(path_);
    }

    TemporaryFolder(const TemporaryFolder &) = delete;
    TemporaryFolder &operator=(const TemporaryFolder &) = delete;

    ~TemporaryFolder() {
        try {
            fs::remove_all(path_);
        } catch (const std::exception &error) {
            std::printf("  could not remove the test folder: %s\n", error.what());
        }
    }

    const fs::path &path() const {
        return path_;
    }

  private:
    fs::path path_;
};

void writeText(const fs::path &file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

dtvr::launcher::LauncherStatus readyStatus() {
    return {.game = dtvr::launcher::SteamGame{.folder = "game", .build = "7"},
            .steamRunning = true,
            .modPresent = true,
            .vr = {.installed = {{.manifest = "C:/steamxr.json", .name = "SteamVR", .label = "SteamVR"}},
                   .byDefault = 0,
                   .chosen = {}}};
}

// An OpenXR runtime's manifest with this name in it.
void writeManifest(const fs::path &file, const std::string &name) {
    writeText(file, R"({ "runtime" : { "library_path" : "a.dll", "name": ")" + name + "\" } }");
}

}  // namespace

TEST(key_values_nested_blocks_and_escapes) {
    const auto entries =
        parseKeyValues("// a comment\n\"Root\" { \"a\" \"1\" inner { \"path\" \"C:\\\\x \\\"y\\\"\" } }");
    const auto *root = findKey(entries, "root");
    CHECK(root != nullptr);
    if (root != nullptr) {
        CHECK(findKey(root->children, "a")->value == "1");
        CHECK(findKey(findKey(root->children, "inner")->children, "path")->value == "C:\\x \"y\"");
        CHECK(findKey(root->children, "missing") == nullptr);
    }
}

TEST(key_values_damaged_text_is_empty) {
    for (const char *text : {"\"a\" {", "\"a", "\"a\" }", "{ }", "\"key without value\""}) {
        CHECK(parseKeyValues(text).empty());
    }
}

TEST(steam_library_folders) {
    const auto folders = dtvr::launcher::libraryFolders(
        "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Steam\"\n\t\t\"apps\" { \"228980\" \"1\" }\n\t}\n"
        "\t\"1\" { \"path\" \"E:\\\\Games\" }\n}\n");
    CHECK(folders.size() == 2);
    if (folders.size() == 2) {
        CHECK(dtvr::utf8(folders[0]) == "C:\\Steam");
        CHECK(dtvr::utf8(folders[1]) == "E:\\Games");
    }
}

TEST(steam_game_found_in_second_library) {
    const TemporaryFolder steam("steam");
    const TemporaryFolder library("library");
    const std::string libraryText = dtvr::utf8(library.path().generic_string());
    writeText(steam.path() / "steamapps/libraryfolders.vdf",
              "\"libraryfolders\" { \"1\" { \"path\" \"" + libraryText + "\" } }");
    writeText(library.path() / "steamapps/appmanifest_42.acf",
              "\"AppState\" { \"buildid\" \"7\" \"installdir\" \"Dirt Town\" }");
    CHECK(!dtvr::launcher::findSteamGame(steam.path(), "42"));  // the manifest is there, the game's folder is not
    fs::create_directories(library.path() / "steamapps/common/Dirt Town");
    const auto game = dtvr::launcher::findSteamGame(steam.path(), "42");
    CHECK(game && game->build == "7" && fs::equivalent(game->folder, library.path() / "steamapps/common/Dirt Town"));
    CHECK(!dtvr::launcher::findSteamGame(steam.path(), "43"));
}

TEST(game_start_names_the_mod_and_the_steam_app) {
    const auto start = dtvr::launcher::planStart("game", "mod/DirtTownAugmented.dll");
    CHECK(start.executable == fs::path("game") / "dirttown.exe");
    CHECK(start.workingFolder == "game");
    CHECK(start.environment.size() == 3);
    CHECK(start.environment[0].first == "SDL3_DYNAMIC_API");
    CHECK(start.environment[0].second == "mod/DirtTownAugmented.dll");
    // Flat: the mod is told so, and the headset is not started.
    const auto flat = dtvr::launcher::planStart("game", "mod/DirtTownAugmented.dll", true);
    CHECK(flat.environment.size() == 4);
    CHECK(flat.environment.back().first == "DTVR_PLAY" && flat.environment.back().second == "flat");
}

TEST(game_start_names_the_vr_software_only_when_it_is_not_the_default) {
    const auto inVr = dtvr::launcher::planStart("game", "mod/DirtTownAugmented.dll", false, "vr/other.json");
    CHECK(inVr.environment.size() == 4);
    CHECK(inVr.environment.back().first == "XR_RUNTIME_JSON" && inVr.environment.back().second == "vr/other.json");
    // Flat, the headset is not started, so there is nothing to tell.
    const auto flat = dtvr::launcher::planStart("game", "mod/DirtTownAugmented.dll", true, "vr/other.json");
    CHECK(flat.environment.size() == 4 && flat.environment.back().first == "DTVR_PLAY");
}

TEST(launcher_starts_only_when_everything_is_ready) {
    const dtvr::launcher::LauncherStatus ready = readyStatus();
    CHECK(dtvr::launcher::canStart(ready));
    const dtvr::Texts english = dtvr::launcher::englishTexts();
    auto noGame = ready;
    noGame.game.reset();
    auto noSteam = ready;
    noSteam.steamRunning = false;
    auto noMod = ready;
    noMod.modPresent = false;
    for (const auto &status : {noGame, noSteam, noMod}) {
        CHECK(!dtvr::launcher::canStart(status));
        const auto lines = dtvr::launcher::statusLines(status, english);
        CHECK(std::ranges::count(lines, false, &dtvr::launcher::StatusLine::ready) == 1);
    }
}

// Both ways to play are there whether the VR software runs yet or not; without any, the desktop is.
TEST(vr_can_be_played_with_any_vr_software_installed) {
    const dtvr::Texts english = dtvr::launcher::englishTexts();
    dtvr::launcher::LauncherStatus status = readyStatus();
    for (const char *name : {"SteamVR", "Oculus"}) {
        status.vr.installed.front().name = name;
        CHECK(dtvr::launcher::canStart(status) && dtvr::launcher::canStartInVr(status));
        CHECK(dtvr::launcher::readyText(status, english) ==
              english.of(dtvr::Text::readyToPlay, {{.name = "runtime", .value = name}}));
    }
    status.steamRunning = false;
    CHECK(!dtvr::launcher::canStartInVr(status));
    status.steamRunning = true;
    status.vr = {};
    CHECK(dtvr::launcher::canStart(status) && !dtvr::launcher::canStartInVr(status));
    CHECK(dtvr::launcher::readyText(status, english) == english.of(dtvr::Text::readyVrMissing));
}

// lang/en.txt gives every text its words, once, and names no text that does not exist.
TEST(english_has_every_text) {
    const dtvr::Texts english = dtvr::launcher::englishTexts();
    for (std::size_t i = 0; i < dtvr::kTexts; i++) {
        CHECK(!english.of(static_cast<dtvr::Text>(i)).empty());
    }
    dtvr::Texts counted;
    CHECK(counted.read(dtvr::launcher::englishFile()) == dtvr::kTexts);
}

TEST(translation_over_english) {
    const fs::path folder = fs::temp_directory_path() / "dtvr_languages";
    fs::create_directories(folder);
    std::ofstream(folder / "fr.txt", std::ios::binary)
        << "\xEF\xBB\xBF# notes\nlanguage_name = Français\nstart_game = Lancer Dirt Town\nnot_a_text = x\n";
    const dtvr::Texts french = dtvr::launcher::loadTexts(folder, "fr");
    CHECK(french.of(dtvr::Text::startGame) == "Lancer Dirt Town");
    const dtvr::Texts english = dtvr::launcher::englishTexts();  // compared with, so lang/en.txt can be reworded
    CHECK(french.of(dtvr::Text::saveReport) == english.of(dtvr::Text::saveReport));  // missing: English
    const auto files = dtvr::launcher::languageFiles(folder);
    CHECK(files.size() == 2 && files[0].code == "en" && files[1].name == "Français");
    CHECK(dtvr::launcher::loadTexts(folder, "de").of(dtvr::Text::startGame) == english.of(dtvr::Text::startGame));
    fs::remove_all(folder);
}

TEST(language_chosen_by_player_then_windows) {
    const std::vector<std::string> available{"en", "fr", "de"};
    CHECK(dtvr::chosenLanguage("de", "fr-CA", available) == "de");
    CHECK(dtvr::chosenLanguage("", "fr-CA", available) == "fr");
    CHECK(dtvr::chosenLanguage("it", "ja-JP", available) == "en");
    CHECK(dtvr::chosenLanguage("", "", available) == "en");
}

TEST(pad_combo_chosen_when_the_buttons_are_let_go) {
    dtvr::PadCapture capture;
    constexpr std::uint32_t kView = dtvr::mod_input::bit(dtvr::pad::kView);
    constexpr std::uint32_t kUp = dtvr::mod_input::bit(dtvr::pad::kDPadUp);
    CHECK(!capture.update(kView));        // held: maybe for a combo
    CHECK(!capture.update(kView | kUp));  // the second
    CHECK(!capture.update(kView));
    CHECK((capture.update(0) == dtvr::PadCombo{.held = dtvr::pad::kView, .button = dtvr::pad::kDPadUp}));
    CHECK(!capture.update(kUp));
    CHECK((capture.update(0) == dtvr::PadCombo{.button = dtvr::pad::kDPadUp}));
    CHECK(!capture.update(0));  // nothing pressed
}

TEST(texts_filled_in) {
    CHECK(dtvr::filled("{key}: also {action}", {{.name = "key", .value = "F5"}, {.name = "action", .value = "X"}}) ==
          "F5: also X");
    CHECK(dtvr::filled("{unknown} and {", {{.name = "key", .value = "F5"}}) == "{unknown} and {");
}

TEST(newer_release_read_from_github) {
    const auto release = dtvr::launcher::parseLatestRelease(
        R"({"url": "x", "html_url": "https://github.com/patrix87/dirt-town-augmented/releases/tag/v0.3.0",)"
        R"( "id": 1, "tag_name": "v0.3.0", "name": "Dirt Town Augmented v0.3.0"})");
    CHECK(release.has_value() && release->version == "0.3.0");
    CHECK(release.has_value() && release->page.ends_with("/v0.3.0"));
    CHECK(!dtvr::launcher::parseLatestRelease(R"({"tag_name": "v0.3", "html_url": "https://github.com/x"})"));
    CHECK(!dtvr::launcher::parseLatestRelease(R"({"tag_name": "v1.0.0", "html_url": "https://evil.example/"})"));
    CHECK(!dtvr::launcher::parseLatestRelease("not json"));
    CHECK(dtvr::launcher::isNewer("0.3.0", "0.2.0"));
    CHECK(dtvr::launcher::isNewer("0.10.0", "0.9.1"));  // numbers, not text
    CHECK(!dtvr::launcher::isNewer("0.2.0", "0.2.0"));
    CHECK(!dtvr::launcher::isNewer("0.1.0", "0.2.0"));
    CHECK(!dtvr::launcher::isNewer("0.3.0", "0.0.0"));  // a local build
}

TEST(runtime_named_as_in_its_manifest) {
    const TemporaryFolder folder("runtime");
    const fs::path manifest = folder.path() / "some_openxr_64.json";
    CHECK(!dtvr::launcher::runtimeName(manifest));  // set as the active one, but removed
    writeText(manifest, "{ \"runtime\" : { \"library_path\" : \"a.dll\", \"name\": \"SteamVR\" } }");
    CHECK(dtvr::launcher::runtimeName(manifest) == "SteamVR");
    writeText(manifest, "{ \"runtime\" : { \"library_path\" : \"a.dll\" } }");
    CHECK(dtvr::launcher::runtimeName(manifest) == "some_openxr_64");
}

TEST(vr_software_is_listed_once_without_what_was_removed) {
    const TemporaryFolder folder("runtimes");
    const fs::path steamVr = folder.path() / "steamxr_win64.json";
    const fs::path other = folder.path() / "other.json";
    const fs::path removed = folder.path() / "removed.json";
    writeManifest(steamVr, "SteamVR");
    writeManifest(other, "Other");
    const std::vector<fs::path> registered{removed, other, folder.path() / "." / "steamxr_win64.json", other};
    const auto software = dtvr::launcher::vrSoftware(steamVr, registered, "");
    CHECK(software.installed.size() == 2);
    CHECK(software.byDefault == std::optional<std::size_t>(0) && !software.chosen);
    CHECK(software.installed.front().name == "SteamVR" && software.installed.front().label == "SteamVR");
    CHECK(software.installed.back().name == "Other");
    CHECK(dtvr::launcher::runtimeToUse(software) == &software.installed.front());
    CHECK(dtvr::launcher::manifestForGame(software).empty());
    // Nothing installed, or only what was removed.
    const auto none = dtvr::launcher::vrSoftware(removed, {removed}, dtvr::utf8(removed));
    CHECK(none.installed.empty() && !none.byDefault && !none.chosen);
    CHECK(dtvr::launcher::runtimeToUse(none) == nullptr && dtvr::launcher::manifestForGame(none).empty());
}

TEST(vr_software_to_use_is_the_players_then_the_default_then_any) {
    using dtvr::launcher::manifestForGame;
    using dtvr::launcher::runtimeToUse;
    const TemporaryFolder folder("runtime_choice");
    const fs::path steamVr = folder.path() / "steamxr_win64.json";
    const fs::path other = folder.path() / "other.json";
    const fs::path removed = folder.path() / "removed.json";
    writeManifest(steamVr, "SteamVR");
    writeManifest(other, "Other");
    const auto chosen = dtvr::launcher::vrSoftware(steamVr, {other}, dtvr::utf8(other));
    CHECK(runtimeToUse(chosen)->name == "Other" && manifestForGame(chosen) == other);
    // The default chosen by its name: the game finds it by itself.
    const auto same = dtvr::launcher::vrSoftware(steamVr, {other}, dtvr::utf8(steamVr));
    CHECK(same.chosen == same.byDefault && manifestForGame(same).empty());
    // The one chosen was removed: the default.
    const auto gone = dtvr::launcher::vrSoftware(steamVr, {other}, dtvr::utf8(removed));
    CHECK(!gone.chosen && runtimeToUse(gone)->name == "SteamVR" && manifestForGame(gone).empty());
    // No default: the first there is, which the game must then be told of.
    const auto noDefault = dtvr::launcher::vrSoftware(removed, {other, steamVr}, "");
    CHECK(!noDefault.byDefault && runtimeToUse(noDefault)->name == "Other" && manifestForGame(noDefault) == other);
    CHECK(dtvr::launcher::vrSoftware(std::nullopt, {steamVr}, "").chosen == std::optional<std::size_t>(0));
}

TEST(vr_software_of_one_name_is_told_apart_by_its_path) {
    const TemporaryFolder folder("runtime_names");
    const fs::path one = folder.path() / "one.json";
    const fs::path two = folder.path() / "two.json";
    writeManifest(one, "Same");
    writeManifest(two, "Same");
    const auto software = dtvr::launcher::vrSoftware(one, {two}, "");
    CHECK(software.installed.size() == 2);
    CHECK(software.installed.front().label == "Same - " + dtvr::utf8(one));
    CHECK(software.installed.back().label == "Same - " + dtvr::utf8(two));
    CHECK(software.installed.back().name == "Same");
}

TEST(steamvr_is_found_in_a_steam_library) {
    const TemporaryFolder steam("steamvr");
    CHECK(!dtvr::launcher::steamVrManifest(steam.path()));
    writeText(steam.path() / "steamapps/appmanifest_250820.acf", R"("AppState" { "installdir" "SteamVR" })");
    fs::create_directories(steam.path() / "steamapps/common/SteamVR");
    CHECK(dtvr::launcher::steamVrManifest(steam.path()) ==
          steam.path() / "steamapps" / "common" / "SteamVR" / "steamxr_win64.json");
}

TEST(report_names_the_vr_software_used_and_the_rest) {
    dtvr::launcher::ReportFacts facts{.version = "1.2.3",
                                      .status = readyStatus(),
                                      .windows = "24H2",
                                      .graphicsCards = {},
                                      .activeManifest = "C:/steamxr.json",
                                      .vrLayers = {},
                                      .log = {},
                                      .personalFolder = "C:/Users/Alex"};
    facts.status.vr.installed.push_back({.manifest = "C:/Users/Alex/other.json", .name = "Other", .label = "Other"});
    facts.status.vr.chosen = 1;
    const std::string chosen = dtvr::launcher::reportText(facts);
    for (const char *line : {"VR software: Other (~/other.json), in the place of Windows' default\n",
                             "VR software installed: SteamVR (C:/steamxr.json), Other (~/other.json)\n",
                             "Active OpenXR runtime: C:/steamxr.json\n"}) {
        CHECK(chosen.find(line) != std::string::npos);
    }
    facts.status.vr = {};
    const std::string none = dtvr::launcher::reportText(facts);
    for (const char *line : {"VR software: none found\n", "VR software installed: none\n",
                             "Active OpenXR runtime: C:/steamxr.json (its file is missing)\n"}) {
        CHECK(none.find(line) != std::string::npos);
    }
}

TEST(report_has_the_facts_but_not_the_players_name) {
    const std::string text = dtvr::launcher::reportText({.version = "1.2.3",
                                                         .status = readyStatus(),
                                                         .windows = "24H2",
                                                         .graphicsCards = {"One card", "Another"},
                                                         .activeManifest = "C:/steamxr.json",
                                                         .vrLayers = {},
                                                         .log = "loaded from C:\\Users\\Alex\\mod and C:/Users/Alex/x",
                                                         .personalFolder = "C:\\Users\\Alex"});
    for (const char *fact : {"1.2.3", "build 7", "One card, Another", "SteamVR (C:/steamxr.json), Windows' default",
                             "layers: none", "[ok] Steam is running", "loaded from ~\\mod and ~/x"}) {
        CHECK(text.find(fact) != std::string::npos);
    }
    CHECK(text.find("Alex") == std::string::npos);
}

TEST(cameras_that_follow_the_bucket_are_switched_off) {
    using dtvr::launcher::withoutBucketFollowing;
    CHECK(withoutBucketFollowing("mirrors = true\nfollow_bucket = true\nchase_follow_bucket = true\n") ==
          "mirrors = true\nfollow_bucket = false\nchase_follow_bucket = false\n");
    CHECK(withoutBucketFollowing("excavator_follow_bucket = true\r\nhud = true") ==
          "excavator_follow_bucket = false\r\nhud = true");
    const std::string_view kept = "follow_bucket = false\nkeep_speed = true\n[cab_fov]\n\"loaders\" = 90\n";
    CHECK(withoutBucketFollowing(kept) == kept);
}

TEST(bucket_cameras_off_in_each_accounts_options) {
    const TemporaryFolder data("game_options");
    writeText(data.path() / "1" / "settings.machine.toml", "follow_bucket = true\n");
    writeText(data.path() / "2" / "other.toml", "follow_bucket = true\n");
    CHECK(dtvr::launcher::stopBucketFollowing(data.path()));
    CHECK(dtvr::readText(data.path() / "1" / "settings.machine.toml") ==
          std::optional<std::string>("follow_bucket = false\n"));
    CHECK(dtvr::readText(data.path() / "2" / "other.toml") == std::optional<std::string>("follow_bucket = true\n"));
    CHECK(dtvr::launcher::stopBucketFollowing(data.path() / "none"));
}

TEST(upscalers_are_greyed_only_where_they_cannot_run) {
    using dtvr::GraphicsAdapter;
    using dtvr::Smoothing;
    using dtvr::Text;
    constexpr std::uint32_t kAmd = 0x1002;
    constexpr std::uint32_t kIntel = 0x8086;
    const GraphicsAdapter warp{
        .vendor = dtvr::kMicrosoftVendor, .name = "Microsoft Basic Render Driver", .software = true};
    const GraphicsAdapter rtx{.vendor = dtvr::kNvidiaVendor, .name = "NVIDIA GeForce RTX 4090", .software = false};
    const GraphicsAdapter gtx{.vendor = dtvr::kNvidiaVendor, .name = "NVIDIA GeForce GTX 1660", .software = false};
    const GraphicsAdapter radeon{.vendor = kAmd, .name = "AMD Radeon RX 7900 XT", .software = false};
    const GraphicsAdapter intel{.vendor = kIntel, .name = "Intel(R) UHD Graphics 770", .software = false};
    // An RTX card beside the processor's own: everything runs.
    const std::vector<GraphicsAdapter> gaming{intel, rtx, warp};
    const dtvr::UpscalerSupport all = dtvr::upscalerSupport(gaming, true, true);
    CHECK(!all.dlss && !all.fsr);
    // AMD's and an older NVIDIA card: no DLSS, FSR still.
    for (const GraphicsAdapter &card : {radeon, gtx}) {
        const dtvr::UpscalerSupport noRtx = dtvr::upscalerSupport(std::vector{card, warp}, true, true);
        CHECK(noRtx.dlss == Text::smoothNeedsRtx && !noRtx.fsr);
    }
    // Only Windows' software card: neither.
    const dtvr::UpscalerSupport none = dtvr::upscalerSupport(std::vector{warp}, true, true);
    CHECK(none.dlss == Text::smoothNeedsRtx && none.fsr == Text::smoothNeedsCard);
    // The files missing beside the mod.
    const dtvr::UpscalerSupport noFiles = dtvr::upscalerSupport(gaming, false, false);
    CHECK(noFiles.dlss == Text::smoothFilesMissing && noFiles.fsr == Text::smoothFilesMissing);
    // Which choices that greys: DLAA and the DLSS ones with DLSS, the FSR ones with FSR; nothing before it is known.
    const dtvr::UpscalerSupport noDlss = dtvr::upscalerSupport(std::vector{radeon}, true, true);
    CHECK(dtvr::whyNotHere(Smoothing::dlaa, noDlss) == Text::smoothNeedsRtx);
    CHECK(dtvr::whyNotHere(Smoothing::dlssUltra, noDlss) == Text::smoothNeedsRtx);
    CHECK(!dtvr::whyNotHere(Smoothing::fsrNative, noDlss));
    CHECK(!dtvr::whyNotHere(Smoothing::taa, none) && !dtvr::whyNotHere(Smoothing::smaa, none));
    CHECK(dtvr::whyNotHere(Smoothing::fsrQuality, none) == Text::smoothNeedsCard);
    CHECK(!dtvr::whyNotHere(Smoothing::dlaa, std::nullopt));
}

TEST(pad_combo_waits_for_the_button_that_started_choosing_to_be_let_go) {
    constexpr std::uint32_t kButtonA = dtvr::mod_input::bit(dtvr::pad::kButtonA);
    constexpr std::uint32_t kButtonY = dtvr::mod_input::bit(dtvr::pad::kButtonY);
    dtvr::PadCapture capture(kButtonA);  // A pressed the button to choose, in the mod's menu
    CHECK(!capture.update(kButtonA));
    CHECK(!capture.update(0));  // let go: not a combo
    CHECK(!capture.update(kButtonY));
    CHECK((capture.update(0) == dtvr::PadCombo{.button = dtvr::pad::kButtonY}));
}

TEST(the_launchers_window_is_no_taller_than_its_monitor) {
    constexpr int kWanted = 990;
    constexpr int kBorders = 39;
    constexpr int kFullHd = 1032;  // without a taskbar of 48 pixels
    CHECK(dtvr::launcher::fittingHeight(kWanted, kFullHd, kBorders) == kWanted);
    constexpr int kWantedLarger = 1238;  // at 125 %
    CHECK(dtvr::launcher::fittingHeight(kWantedLarger, kFullHd, kBorders) == kFullHd - kBorders);
    CHECK(dtvr::launcher::fittingHeight(kWanted, 0, kBorders) == kWanted);  // SDL gave no room at all
}
