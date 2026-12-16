// sdl_table.h - the game's table of SDL functions, and replacing functions in it.
// SDL's dynamic API sends every SDL call of the game through this table. Its order is the list in SDL's own
// SDL_dynapi_procs.h, which only ever grows at the end.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace dtvr {

// Every SDL function, named as in SDL, with its place in the table.
enum class SdlFunction : std::uint16_t {
#define SDL_DYNAPI_PROC(result, name, parameters, arguments, returns) name,
#include <SDL_dynapi_procs.h>
#undef SDL_DYNAPI_PROC
    Count
};

constexpr std::size_t kSdlTableBytes = static_cast<std::size_t>(SdlFunction::Count) * sizeof(void *);

class SdlTable {
  public:
    // The table must hold all of SdlFunction (kSdlTableBytes).
    explicit SdlTable(void *table)
        : slots_(static_cast<void **>(table), static_cast<std::size_t>(SdlFunction::Count)) {}

    template <class Function>
    Function original(SdlFunction function) const {
        return reinterpret_cast<Function>(slots_[static_cast<std::size_t>(function)]);
    }

    // Puts replacement in the table; returns the function that was there.
    template <class Function>
    Function replace(SdlFunction function, Function replacement) const {
        const auto previous = original<Function>(function);
        slots_[static_cast<std::size_t>(function)] = reinterpret_cast<void *>(replacement);
        return previous;
    }

  private:
    std::span<void *> slots_;
};

}  // namespace dtvr
