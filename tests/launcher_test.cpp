// launcher_test.cpp - the launcher's logic: Steam's file format, finding the game, planning its start.
#include "test.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string_view>
#include "common/utf8.h"
#include "launcher/game_start.h"
#include "launcher/key_values.h"
#include "launcher/launcher_status.h"
#include "launcher/steam_library.h"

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
    writeText(library.path() / "steamapps/appmanifest_42.acf", "\"AppState\" { \"installdir\" \"Dirt Town\" }");
    CHECK(!dtvr::launcher::findSteamGame(steam.path(), "42"));  // the manifest is there, the game's folder is not
    fs::create_directories(library.path() / "steamapps/common/Dirt Town");
    const auto game = dtvr::launcher::findSteamGame(steam.path(), "42");
    CHECK(game && fs::equivalent(*game, library.path() / "steamapps/common/Dirt Town"));
    CHECK(!dtvr::launcher::findSteamGame(steam.path(), "43"));
}

TEST(game_start_names_the_mod_and_the_steam_app) {
    const auto start = dtvr::launcher::planStart("game", "mod/DirtTownVR.dll");
    CHECK(start.executable == fs::path("game") / "dirttown.exe");
    CHECK(start.workingFolder == "game");
    CHECK(start.environment.size() == 3);
    CHECK(start.environment[0].first == "SDL3_DYNAMIC_API");
    CHECK(start.environment[0].second == "mod/DirtTownVR.dll");
}

TEST(launcher_starts_only_when_everything_is_ready) {
    const dtvr::launcher::LauncherStatus ready{.gameFolder = "game", .steamRunning = true, .modPresent = true};
    CHECK(dtvr::launcher::canStart(ready));
    auto noGame = ready;
    noGame.gameFolder.reset();
    auto noSteam = ready;
    noSteam.steamRunning = false;
    auto noMod = ready;
    noMod.modPresent = false;
    for (const auto &status : {noGame, noSteam, noMod}) {
        CHECK(!dtvr::launcher::canStart(status));
        const auto lines = dtvr::launcher::statusLines(status);
        CHECK(std::ranges::count(lines, false, &dtvr::launcher::StatusLine::ready) == 1);
    }
}
