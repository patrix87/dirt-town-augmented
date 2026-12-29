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
constexpr std::size_t kControlAt = 0x2A;      // the number of the control that is asked for while it is held
constexpr std::string_view kCameraName = "player.camera";
constexpr std::string_view kBehindName = "player.camera_behind";

// Whether Look behind is down: call the function; test al, al; je, to where it is let go; and while it is down the
// frame's time is added to the clock in the play screen's stack frame: vmovsd xmm, [rsp + clock]; vaddsd xmm, xmm, [rsp
// + the frame's time]; vmovsd [rsp + clock], xmm. The frame is less than 64 KB: the offsets' upper bytes are 0.
constexpr std::array<unsigned, 40> kBehindAsked{0xE8,
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0x84,
                                                0xC0,
                                                0x0F,
                                                0x84,
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0xC5,
                                                0xFB,
                                                0x10,
                                                open(0x84, kMiddle),
                                                0x24,
                                                kAny,
                                                kAny,
                                                0x00,
                                                0x00,
                                                0xC5,
                                                open(0x83, 0x78),
                                                0x58,
                                                open(0x84, kMiddle),
                                                0x24,
                                                kAny,
                                                kAny,
                                                0x00,
                                                0x00,
                                                0xC5,
                                                0xFB,
                                                0x11,
                                                open(0x84, kMiddle),
                                                0x24,
                                                kAny,
                                                kAny,
                                                0x00,
                                                0x00};
constexpr std::size_t kReaderAt = 1;     // the call's distance
constexpr std::size_t kLetGoAt = 9;      // the je's
constexpr std::size_t kClockAt = 18;     // its place in the frame, as read
constexpr std::size_t kClockSetAt = 36;  // and as written
// mov edx, the control's number: an argument of that call.
constexpr std::array<unsigned, 5> kWhichControl{0xBA, kAny, 0x00, 0x00, 0x00};
constexpr std::size_t kBeforeAsked = 20;  // bytes, at most

// Let go: vmovsd xmm, [rsp + clock]; vxorpd xmm0, xmm0, xmm0; vcomisd xmm, xmm0; jbe, as it was not down; vmovsd xmm0,
// [the limit]; vcomisd xmm0, xmm; ja, a tap; mov qword [rsp + clock], 0.
constexpr std::array<unsigned, 53> kBehindLetGo{0xC5,
                                                0xFB,
                                                0x10,
                                                open(0x84, kMiddle),
                                                0x24,
                                                kAny,
                                                kAny,
                                                0x00,
                                                0x00,
                                                0xC5,
                                                0xF9,
                                                0x57,
                                                0xC0,
                                                0xC5,
                                                0xF9,
                                                0x2F,
                                                open(0xC0, kMiddle),
                                                0x0F,
                                                0x86,
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0xC5,
                                                0xFB,
                                                0x10,
                                                0x05,
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0xC5,
                                                0xF9,
                                                0x2F,
                                                open(0xC0, kLast),
                                                0x0F,
                                                0x87,
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0x48,
                                                0xC7,
                                                0x84,
                                                0x24,
                                                kAny,
                                                kAny,
                                                0x00,
                                                0x00,
                                                0x00,
                                                0x00,
                                                0x00,
                                                0x00};
constexpr std::size_t kLetGoClockAt = 5;
constexpr std::size_t kLimitAt = 27;  // the limit's distance
constexpr std::size_t kClockEndsAt = 45;
constexpr double kLongestTap = 1.0;  // seconds; 0.25 in both builds: another value this far off is something else

std::optional<std::size_t> buttonDispatch(const Program &program) {
    const std::optional<std::size_t> pressed = onlyMatch(program, kButtonPressed);
    if (!pressed) {
        return std::nullopt;
    }
    const std::size_t from = *pressed + kButtonPressed.size();
    const std::size_t end = std::min(from + kBeforeCall + kCall.size(), program.bytes.size());
    const std::optional<std::size_t> call = firstMatch(program.bytes, from, end, kCall);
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

// The number of the control Look behind, which its row and the call at this place must agree on.
std::optional<std::uint8_t> controlAskedFor(const Program &program, std::size_t call) {
    const std::size_t from = call > kBeforeAsked ? call - kBeforeAsked : 0;
    const std::optional<std::size_t> which = firstMatch(program.bytes, from, call, kWhichControl);
    const std::optional<std::size_t> row = which ? controlRow(program, kBehindName) : std::nullopt;
    if (!row) {
        return std::nullopt;
    }
    const auto control = std::to_integer<std::uint8_t>(program.bytes[*row + kControlAt]);
    const bool same = program.bytes[*which + 1] == program.bytes[*row + kControlAt];
    return same && control != 0 ? std::optional(control) : std::nullopt;
}

// The longest tap, seconds, a constant of the program's; nothing when there is no such number at this place.
std::optional<double> tapLimit(const Program &program, std::size_t place) {
    double limit = 0.0;
    const bool isInside = std::ranges::any_of(program.sections, [place](const Section &section) {
        return place >= section.begin && place - section.begin + sizeof limit <= section.size;
    });
    if (!isInside || place + sizeof limit > program.bytes.size()) {
        return std::nullopt;
    }
    std::memcpy(&limit, &program.bytes[place], sizeof limit);
    return limit > 0.0 && limit <= kLongestTap ? std::optional(limit) : std::nullopt;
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

std::optional<LookBehind> findLookBehind(const Program &program) {
    const std::optional<std::size_t> asked = onlyMatch(program, kBehindAsked);
    if (!asked) {
        return std::nullopt;
    }
    const std::uint32_t clock = number(program.bytes, *asked + kClockAt);
    const std::size_t letGo = reachedFrom(program, *asked + kLetGoAt);
    const std::size_t reader = reachedFrom(program, *asked + kReaderAt);
    if (clock != number(program.bytes, *asked + kClockSetAt) || !isCode(program, reader, 1) ||
        !isCode(program, letGo, kBehindLetGo.size()) || !matches(program.bytes, letGo, kBehindLetGo) ||
        clock != number(program.bytes, letGo + kLetGoClockAt) || clock != number(program.bytes, letGo + kClockEndsAt)) {
        return std::nullopt;
    }
    const std::optional<std::uint8_t> control = controlAskedFor(program, *asked);
    const std::optional<double> limit = tapLimit(program, reachedFrom(program, letGo + kLimitAt));
    if (!control || !limit) {
        return std::nullopt;
    }
    return LookBehind{.reader = reader, .control = *control, .limit = *limit};
}

}  // namespace dtvr::gamedata
