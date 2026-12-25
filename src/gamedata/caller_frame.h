// caller_frame.h - the stack frame of a function further up the stack: one that called, directly or through others,
// the code that asks. Windows unwinds the stack for it, with the tables every program has for its exceptions.
#pragma once
#include <cstddef>

namespace dtvr::gamedata {

// The stack pointer of the nearest caller whose code is in [begin, end): the one its instructions reach its local
// variables from (`[rsp + ..]`), as it is at each of its calls. Nullptr when none of the callers is in that code. On
// any thread. Some microseconds: for when the callers change, not for each frame.
const std::byte *callerFrame(const void *begin, const void *end);

}  // namespace dtvr::gamedata
