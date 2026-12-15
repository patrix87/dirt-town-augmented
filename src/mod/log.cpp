// log.cpp - the mod's log file: one timestamped line per message, flushed at once, written under a lock.
#include "mod/log.h"
#include <chrono>
#include <fstream>
#include <mutex>
#include "common/log_line.h"

namespace dtvr::log {
namespace {

struct LogState {
    std::mutex lock;
    std::ofstream file;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};

LogState &state() {
    static LogState instance;
    return instance;
}

}  // namespace

void open(const std::filesystem::path &file) {
    LogState &log = state();
    const std::scoped_lock guard(log.lock);
    log.file.close();  // opening an open stream fails and leaves it failed: every later write would be lost
    log.file.clear();
    log.file.open(file);  // an ofstream writes from the start: the last session's log is replaced
    log.start = std::chrono::steady_clock::now();
}

void write(std::string_view message) {
    LogState &log = state();
    const std::scoped_lock guard(log.lock);
    if (!log.file.is_open()) {
        return;
    }
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - log.start;
    log.file << logLine(elapsed.count(), message) << '\n' << std::flush;
}

}  // namespace dtvr::log
