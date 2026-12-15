// log_line.h - one line of the mod's log: the time since the log was opened, then the message.
#pragma once
#include <format>
#include <string>
#include <string_view>

namespace dtvr {

// "[   12.345] message": seconds since the log was opened, right-aligned so the messages line up for an hour of play.
inline std::string logLine(double seconds, std::string_view message) {
    return std::format("[{:9.3f}] {}", seconds, message);
}

}  // namespace dtvr
