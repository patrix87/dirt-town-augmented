// update_file.h - Windows: the installer of an update on the disk: written into a new folder of its own, checked, run,
// and removed again unless it runs.
#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include "launcher/release_check.h"

namespace dtvr::launcher {

// Used by one thread at a time.
class UpdateFile {
  public:
    UpdateFile() = default;
    UpdateFile(const UpdateFile &) = delete;
    UpdateFile &operator=(const UpdateFile &) = delete;
    // Removes the file and its folder, unless the installer runs.
    ~UpdateFile();

    // The empty file of that name in a new folder with a name nobody can guess, in the user's temporary folder: nothing
    // can be in it already, such as a library the installer would load. Whether it could.
    bool create(const std::string &name);

    // Whether it could: not on a full disk.
    bool write(std::span<const char> bytes);

    // Ends the writing and reads the file back from the disk: whether it is the expected one, byte for byte. From here
    // on it is held open so that no program can change or replace it until it runs.
    bool check(const ExpectedFile &expected);

    // Runs it, once check said yes: a window with its progress and no questions, which cannot be cancelled halfway, as
    // the installed version is removed first; then the launcher starts again (installer/setup.iss). Whether it started.
    // It replaces the launcher's files: the launcher is to close now.
    bool run();

    // Where it is; empty before create.
    const std::filesystem::path &path() const {
        return path_;
    }

  private:
    struct Closer {
        void operator()(void *handle) const;
    };

    std::filesystem::path folder_;
    std::filesystem::path path_;
    std::unique_ptr<void, Closer> file_;
    bool checked_ = false;
    bool running_ = false;
};

// Removes the folders of updates installed before, which an installer cannot remove itself while it runs. One still in
// use stays for the next time.
void removeOldUpdates();

}  // namespace dtvr::launcher
