// mod_texts.cpp - reading the language files the launcher reads, and Windows' language.
#include "mod/mod_texts.h"
#include <array>
#include <string>
#include <system_error>
#include <vector>
#include <windows.h>
#include "common/text_file.h"
#include "common/utf8.h"
#include "dtvr_english.h"  // kEnglishTexts, lang/en.txt written into a header by CMake

namespace dtvr {
namespace {

// Such as "fr-CA"; empty when Windows does not say.
std::string windowsLanguage() {
    std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> name{};
    const LCID locale = MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT);
    if (LCIDToLocaleName(locale, name.data(), static_cast<int>(name.size()), 0) == 0) {
        return {};
    }
    return utf8(std::filesystem::path(name.data()));
}

std::vector<std::string> languagesIn(const std::filesystem::path &folder) {
    std::vector<std::string> codes{std::string(kEnglish)};
    std::error_code error;
    for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
        if (file->path().extension() == ".txt") {
            codes.push_back(utf8(file->path().stem()));
        }
    }
    return codes;
}

}  // namespace

Texts modTexts(const std::filesystem::path &folder, std::string_view choice) {
    Texts texts;
    texts.read(kEnglishTexts);
    const std::string code = chosenLanguage(choice, windowsLanguage(), languagesIn(folder));
    if (code != kEnglish) {
        if (const std::optional<std::string> file = readText(folder / (code + ".txt"))) {
            texts.read(*file);
        }
    }
    return texts;
}

}  // namespace dtvr
