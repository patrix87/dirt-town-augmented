// caller_frame.cpp - going up the stack from here, a caller at a time, as Windows does for an exception.
#include "gamedata/caller_frame.h"
#include <cstdint>
#include <windows.h>

namespace dtvr::gamedata {

const std::byte *callerFrame(const void *begin, const void *end) {
    constexpr int kMostCallers = 64;  // the mod's own functions, then the game's between its renderer and the caller
    const auto first = reinterpret_cast<DWORD64>(begin);
    const auto last = reinterpret_cast<DWORD64>(end);
    ULONG_PTR low = 0;
    ULONG_PTR high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    CONTEXT context{};
    RtlCaptureContext(&context);
    for (int i = 0; i < kMostCallers; ++i) {
        // A stack pointer outside the stack: a function without a table was not what it seemed. Stop.
        if (context.Rip == 0 || context.Rsp < low || context.Rsp + sizeof(DWORD64) > high) {
            return nullptr;
        }
        if (context.Rip >= first && context.Rip < last) {
            // NOLINTNEXTLINE(performance-no-int-to-ptr): a register's value, as the processor has it
            return reinterpret_cast<const std::byte *>(context.Rsp);
        }
        DWORD64 image = 0;
        RUNTIME_FUNCTION *function = RtlLookupFunctionEntry(context.Rip, &image, nullptr);
        if (function == nullptr) {
            // No table: a function that calls nothing and moves no stack pointer, so its caller's address is on top.
            // NOLINTNEXTLINE(performance-no-int-to-ptr): the same
            context.Rip = *reinterpret_cast<const DWORD64 *>(context.Rsp);
            context.Rsp += sizeof(DWORD64);
            continue;
        }
        void *handlerData = nullptr;
        DWORD64 frame = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, context.Rip, function, &context, &handlerData, &frame, nullptr);
    }
    return nullptr;
}

}  // namespace dtvr::gamedata
