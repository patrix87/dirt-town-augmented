// log.h - the mod's log file (DirtTownAugmented.log beside the DLL), the first place to look when something goes wrong.
// Any thread may write to it. Every line is flushed, so the log is complete even when the game crashes.
#pragma once
#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

namespace dtvr::log {

// Starts a new log at this path, replacing the last session's. Without it (or when the file cannot be written) the
// mod runs without a log.
void open(const std::filesystem::path &file);

void write(std::string_view message);

template <class... Args>
void info(std::format_string<Args...> format, Args &&...args) {
    write(std::format(format, std::forward<Args>(args)...));
}

}  // namespace dtvr::log
