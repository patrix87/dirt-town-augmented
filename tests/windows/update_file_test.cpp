// update_file_test.cpp - an update's file on the disk: only the released bytes pass, nobody can change them after, and
// nothing is left behind. No installer is run, nor anything downloaded.
#include "test.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <windows.h>
#include "launcher/update_file.h"
#include "launcher/windows_system.h"

using dtvr::launcher::ExpectedFile;
using dtvr::launcher::UpdateFile;

namespace {

constexpr std::string_view kContent = "abc";
constexpr const char *kContentSha256 =
    "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";  // FIPS 180-2

bool written(UpdateFile &file) {
    return file.create("setup.exe") && file.write(std::span(kContent));
}

}  // namespace

TEST(an_update_that_is_the_released_file_passes_and_is_held) {
    std::filesystem::path path;
    {
        UpdateFile file;
        CHECK(written(file));
        path = file.path();
        CHECK(file.check({.size = kContent.size(), .sha256 = kContentSha256}));
        CHECK(!file.write(std::span(kContent)));
        // Neither changed, replaced nor removed by anybody until it runs.
        CHECK(!std::ofstream(path, std::ios::app).is_open());
        std::error_code error;
        CHECK(!std::filesystem::remove(path, error) && std::filesystem::exists(path));
    }
    CHECK(!path.empty() && !std::filesystem::exists(path.parent_path()));  // it did not run: gone, with its folder
}

TEST(an_update_that_is_not_the_released_file_is_not_run) {
    const std::string wrong = "0" + std::string(kContentSha256).substr(1);
    for (const ExpectedFile &expected : {ExpectedFile{.size = kContent.size(), .sha256 = wrong},
                                         ExpectedFile{.size = kContent.size() + 1, .sha256 = kContentSha256},
                                         ExpectedFile{.size = kContent.size(), .sha256 = {}}}) {
        std::filesystem::path folder;
        {
            UpdateFile file;
            CHECK(written(file));
            folder = file.path().parent_path();
            CHECK(!file.check(expected));
            CHECK(!file.run());
        }
        CHECK(!folder.empty() && !std::filesystem::exists(folder));
    }
}

TEST(updates_installed_before_are_removed) {
    UpdateFile inUse;
    CHECK(written(inUse) && inUse.check({.size = kContent.size(), .sha256 = kContentSha256}));
    const std::filesystem::path old =
        std::filesystem::temp_directory_path() / "dirt-town-augmented-update-left-by-a-test";
    std::filesystem::create_directories(old);
    std::ofstream(old / "setup.exe") << kContent;
    dtvr::launcher::removeOldUpdates();
    CHECK(!std::filesystem::exists(old));
    CHECK(std::filesystem::exists(inUse.path()));
}

TEST(a_library_in_use_is_told) {
    std::wstring program(MAX_PATH, L'\0');
    program.resize(GetModuleFileNameW(nullptr, program.data(), MAX_PATH));  // this very program
    CHECK(dtvr::launcher::isLoaded(program));
    const std::filesystem::path file = std::filesystem::temp_directory_path() / "dtvr_not_loaded.dll";
    std::ofstream(file) << kContent;
    CHECK(!dtvr::launcher::isLoaded(file));
    std::filesystem::remove(file);
    CHECK(!dtvr::launcher::isLoaded(file));
}

TEST(a_program_that_is_not_installed_has_no_place) {
    CHECK(!dtvr::launcher::installLocation("{00000000-0000-0000-0000-000000000000}"));
}
