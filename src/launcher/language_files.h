// language_files.h - the launcher's languages: English built in, and the files in the mod's lang folder.
#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include "common/texts.h"

namespace dtvr::launcher {

// The mod's folder for them, beside its DLL.
constexpr const char *kLanguageFolder = "lang";

struct LanguageFile {
    std::string code;  // the file's name without .txt, such as "fr"
    std::string name;  // the language's own name for itself, such as "Français"
};

// lang/en.txt as it was built in, and its words: every text, even when the file is gone.
std::string_view englishFile();
Texts englishTexts();

// Every language file in the folder, by name; English always.
std::vector<LanguageFile> languageFiles(const std::filesystem::path &folder);

// The words of one language: English, then the language's file over it, so a text it lacks stays English.
Texts loadTexts(const std::filesystem::path &folder, const std::string &code);

}  // namespace dtvr::launcher
