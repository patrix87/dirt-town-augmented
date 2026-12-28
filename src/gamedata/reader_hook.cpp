// reader_hook.cpp - the game's program in memory, and a MinHook hook in it.
#include "gamedata/reader_hook.h"
#include <cstddef>
#include <optional>
#include <span>
#include <vector>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/named_reader.h"

namespace dtvr::gamedata {

Program gameProgram() {
    const auto *image = reinterpret_cast<const std::byte *>(GetModuleHandleW(nullptr));
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(image);
    const auto *headers = reinterpret_cast<const IMAGE_NT_HEADERS64 *>(image + dos->e_lfanew);
    Program program{.bytes = {image, headers->OptionalHeader.SizeOfImage}, .sections = {}};
    for (const IMAGE_SECTION_HEADER &section :
         std::span(IMAGE_FIRST_SECTION(headers), headers->FileHeader.NumberOfSections)) {
        // The loader may already have released .reloc. Never scan it for action names or pointers.
        constexpr DWORD kReadable = IMAGE_SCN_MEM_READ;
        constexpr DWORD kDiscardable = IMAGE_SCN_MEM_DISCARDABLE;
        if ((section.Characteristics & (kReadable | kDiscardable)) != kReadable) {
            continue;
        }
        program.sections.push_back({.begin = section.VirtualAddress,
                                    .size = section.Misc.VirtualSize,
                                    .code = (section.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0});
    }
    return program;
}

namespace {

// Made at the first search, on the game's first SDL call, and kept: the code does not change while the game runs.
const std::vector<NamedCall> &gameNamedCalls() {
    static const std::vector<NamedCall> kCalls = namedCalls(gameProgram());
    return kCalls;
}

bool hook(const Program &program, std::size_t place, void *with, void *&original) {
    auto *function = const_cast<std::byte *>(&program.bytes[place]);
    return MH_CreateHook(function, with, &original) == MH_OK && MH_EnableHook(function) == MH_OK;
}

// Whether this place is in the function that begins at that one, by the table Windows unwinds the game's stack with.
bool isWithin(const Program &program, std::size_t place, std::size_t function) {
    DWORD64 image = 0;
    const RUNTIME_FUNCTION *entry =
        RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(&program.bytes[place]), &image, nullptr);
    return entry != nullptr && image == reinterpret_cast<DWORD64>(program.bytes.data()) &&
           entry->BeginAddress == function;
}

}  // namespace

bool replaceReader(std::initializer_list<std::string_view> names, void *with, void *&original) {
    const Program program = gameProgram();
    const std::optional<std::size_t> place = findReader(program, gameNamedCalls(), names);
    if (!place) {
        return false;
    }
    return hook(program, *place, with, original);
}

std::optional<std::size_t> replaceLoader(std::string_view name, void *with, void *&original) {
    const Program program = gameProgram();
    const std::optional<KeptSetting> setting = findKeptSetting(program, name);
    if (!setting || !isWithin(program, setting->kept, setting->loader) ||
        !hook(program, setting->loader, with, original)) {
        return std::nullopt;
    }
    return setting->field;
}

}  // namespace dtvr::gamedata
