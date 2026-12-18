// text_file.h - reading a whole text file.
#pragma once
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

namespace dtvr {

// Its bytes as they are; nothing when it cannot be opened.
inline std::optional<std::string> readText(const std::filesystem::path &file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), {});
}

}  // namespace dtvr
