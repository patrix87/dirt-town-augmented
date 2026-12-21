// language_files.cpp - finding and reading the launcher's language files.
#include "launcher/language_files.h"
#include <algorithm>
#include <system_error>
#include "common/text_file.h"
#include "common/utf8.h"
#include "dtvr_english.h"  // kEnglishTexts, lang/en.txt written into a header by CMake

namespace dtvr::launcher {

std::string_view englishFile() {
    return kEnglishTexts;
}

Texts englishTexts() {
    Texts texts;
    texts.read(kEnglishTexts);
    return texts;
}

std::vector<LanguageFile> languageFiles(const std::filesystem::path &folder) {
    std::vector<LanguageFile> files{{.code = std::string(kEnglish), .name = englishTexts().of(Text::languageName)}};
    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(folder, error)) {
        const std::filesystem::path &file = entry.path();
        const std::string code = utf8(file.stem());
        if (file.extension() != ".txt" || code == kEnglish) {
            continue;
        }
        Texts texts;
        texts.read(readText(file).value_or(std::string()));
        const std::string &name = texts.of(Text::languageName);
        files.push_back({.code = code, .name = name.empty() ? code : name});
    }
    std::sort(files.begin() + 1, files.end(),
              [](const LanguageFile &one, const LanguageFile &other) { return one.name < other.name; });
    return files;
}

Texts loadTexts(const std::filesystem::path &folder, const std::string &code) {
    Texts texts = englishTexts();
    if (const auto file = readText(folder / pathFromUtf8(code + ".txt"))) {
        texts.read(*file);
    }
    return texts;
}

}  // namespace dtvr::launcher
