// view_controls.cpp - finding what the game does with a press of its controls for the view.
#include "gamedata/view_controls.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>

namespace dtvr::gamedata {
namespace {

// A key's press: movzx edx, byte [r + 0x28], the action in the key's row; xor r8d, r8d; lea rcx, [rsp + ..]; call.
constexpr std::array<unsigned, 20> kKeyPressed{0x0F, 0xB6, open(0x50, kLast),
                                               0x28, 0x45, 0x31,
                                               0xC0, 0x48, 0x8D,
                                               0x8C, 0x24, kAny,
                                               kAny, kAny, kAny,
                                               0xE8, kAny, kAny,
                                               kAny, kAny};
constexpr std::size_t kKeyCallAt = 16;  // the call's distance, from the 4 bytes' end
// A gamepad's button: movzx edx, byte [r], an action of a list; mov rcx, [r + 0x28]; mov r8d, 1; and the call, after
// add rbx, 1 or before it.
constexpr std::array<unsigned, 13> kButtonPressed{
    0x0F, 0xB6, open(0x13, kLast), 0x49, 0x8B, open(0x48, kLast), 0x28, 0x41, 0xB8, 0x01, 0x00, 0x00, 0x00};
constexpr std::array<unsigned, 5> kCall{0xE8, kAny, kAny, kAny, kAny};
constexpr std::size_t kBeforeCall = 4;  // bytes, at most

// A row of the game's table of controls: a pointer to its name, and what a press of it is.
constexpr std::size_t kActionAt = 0x28;       // the number of the action that a press does; 0: none
constexpr std::size_t kDoesActionAt = 0x29;   // 1 when a press does one
constexpr std::size_t kLeastRowBytes = 0x30;  // to look in: less than a row
constexpr std::string_view kCameraName = "player.camera";

std::optional<std::size_t> buttonDispatch(const Program &program) {
    const std::optional<std::size_t> pressed = onlyMatch(program, kButtonPressed);
    if (!pressed) {
        return std::nullopt;
    }
    const std::size_t from = *pressed + kButtonPressed.size();
    const std::size_t to = std::min(from + kBeforeCall + kCall.size(), program.bytes.size());
    const std::optional<std::size_t> call = firstMatch(program.bytes, from, to, kCall);
    return call ? std::optional(reachedFrom(program, *call + 1)) : std::nullopt;
}

// The function that does an action: the one that every press of a key and of a button goes to.
std::optional<std::size_t> actionDispatch(const Program &program) {
    const std::optional<std::size_t> dispatch = buttonDispatch(program);
    if (!dispatch || !isCode(program, *dispatch, 1)) {
        return std::nullopt;
    }
    int same = 0;
    int others = 0;
    eachMatch(program, kKeyPressed, [&](std::size_t place) {
        (reachedFrom(program, place + kKeyCallAt) == *dispatch ? same : others)++;
        return others == 0;
    });
    return same > 0 && others == 0 ? dispatch : std::nullopt;
}

// The one row with this name, by its pointer to it, which Windows has made right for where the program is; nothing when
// there is none, or more. A row begins at a multiple of 8.
std::optional<std::size_t> controlRow(const Program &program, std::string_view name) {
    const auto base = reinterpret_cast<std::uintptr_t>(program.bytes.data());
    std::optional<std::size_t> found;
    for (const Section &section : program.sections) {
        const std::size_t end = section.begin + section.size;
        if (section.code || end > program.bytes.size()) {
            continue;
        }
        for (std::size_t row = section.begin; row + kLeastRowBytes <= end; row += sizeof base) {
            std::uintptr_t pointer = 0;
            std::memcpy(&pointer, &program.bytes[row], sizeof pointer);
            const std::uintptr_t place = pointer - base;  // wraps below the program: past its end then
            if (place >= program.bytes.size() || !textIsAt(program, place, name)) {
                continue;
            }
            if (found) {
                return std::nullopt;
            }
            found = row;
        }
    }
    return found;
}

}  // namespace

std::optional<ChangeView> findChangeView(const Program &program) {
    const std::optional<std::size_t> dispatch = actionDispatch(program);
    const std::optional<std::size_t> row = dispatch ? controlRow(program, kCameraName) : std::nullopt;
    if (!row) {
        return std::nullopt;
    }
    const ChangeView found{.dispatch = *dispatch,
                           .action = std::to_integer<std::uint8_t>(program.bytes[*row + kActionAt])};
    const bool isAction = program.bytes[*row + kDoesActionAt] == std::byte{1} && found.action != 0;
    return isAction ? std::optional(found) : std::nullopt;
}

}  // namespace dtvr::gamedata
