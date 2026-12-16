// driver_seat.cpp - a hook on the function the game reads its machines' data with.
#include "gamedata/driver_seat.h"
#include <atomic>
#include <span>
#include <string_view>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/named_reader.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Reads a value of a machine by its name. Signature found by dirttown-vr-mod.
using MachineReader = float (*)(void *table, const char *name, float valueWhenMissing);

constexpr std::string_view kSeatTravel = "seat_travel";  // metres

struct SeatHook {
    MachineReader original = nullptr;
    std::atomic<bool> logged{false};  // the game loads machines on several threads
};

SeatHook &hook() {
    static SeatHook instance;
    return instance;
}

float readMachine(void *table, const char *name, float valueWhenMissing) {
    const MachineReader original = hook().original;
    if (original == nullptr) {
        return valueWhenMissing;  // cannot be: it is set before the hook is on
    }
    const float value = original(table, name, valueWhenMissing);
    if (name == nullptr || name != kSeatTravel) {
        return value;
    }
    if (!hook().logged.exchange(true)) {
        log::info("the driver's seat stays still; the game bounces it by {} m", value);
    }
    return 0.0f;
}

// The game's program as Windows has loaded it.
Program gameProgram() {
    const auto *image = reinterpret_cast<const std::byte *>(GetModuleHandleW(nullptr));
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(image);
    const auto *headers = reinterpret_cast<const IMAGE_NT_HEADERS64 *>(image + dos->e_lfanew);
    Program program{.bytes = {image, headers->OptionalHeader.SizeOfImage}, .sections = {}};
    for (const IMAGE_SECTION_HEADER &section :
         std::span(IMAGE_FIRST_SECTION(headers), headers->FileHeader.NumberOfSections)) {
        program.sections.push_back({.begin = section.VirtualAddress,
                                    .size = section.Misc.VirtualSize,
                                    .code = (section.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0});
    }
    return program;
}

}  // namespace

void holdDriverSeats() {
    const Program program = gameProgram();
    const std::optional<std::size_t> place = findReader(program, {kSeatTravel, "seat_hz", "seat_damping"});
    if (!place) {
        log::write("the game's function that reads its machines was not found; the driver's seat bounces");
        return;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[*place]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&readMachine), &original);
    if (status == MH_OK) {
        hook().original = reinterpret_cast<MachineReader>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        log::info("the driver's seat bounces: the game's function could not be hooked ({})", MH_StatusToString(status));
    }
}

}  // namespace dtvr::gamedata
