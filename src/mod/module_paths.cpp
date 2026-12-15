// module_paths.cpp - where the mod and the game are on disk, from the Windows loader.
#include "mod/module_paths.h"
#include <windows.h>

namespace dtvr {
namespace {

constexpr DWORD kLongestPath = 32768;  // the longest path Windows allows, in characters

// The file of a loaded module (nullptr: the process's executable); empty when Windows cannot say.
std::filesystem::path moduleFile(HMODULE module) {
    std::wstring buffer(kLongestPath, L'\0');
    const DWORD length = GetModuleFileNameW(module, buffer.data(), kLongestPath);
    if (length == 0 || length >= kLongestPath) {
        return {};
    }
    buffer.resize(length);
    return buffer;
}

// Any function of this DLL, to find the DLL by an address inside it.
void anchor() {}

}  // namespace

std::filesystem::path modFolder() {
    HMODULE self = nullptr;
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if (GetModuleHandleExW(flags, reinterpret_cast<LPCWSTR>(&anchor), &self) == 0) {
        return {};
    }
    return moduleFile(self).parent_path();
}

std::filesystem::path gameExecutable() {
    return moduleFile(nullptr);
}

std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

}  // namespace dtvr
