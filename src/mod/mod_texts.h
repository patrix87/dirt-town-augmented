// mod_texts.h - the words of the mod's messages in the headset, in the player's language: the launcher's language files
// (lang beside the mod), English built in.
#pragma once
#include <filesystem>
#include <string_view>
#include "common/texts.h"

namespace dtvr {

// The language the player chose (empty: Windows' own), from the files in folder; English for what a file lacks. Once,
// at start: it reads files.
Texts modTexts(const std::filesystem::path &folder, std::string_view choice);

}  // namespace dtvr
