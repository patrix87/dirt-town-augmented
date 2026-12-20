"""Which code of the game writes a place in its memory, caught by the processor as it happens: the step after
tools/memory_watch.py in docs/game-memory.md, to find the function that changes a value.

  python tools/write_watch.py                  # the game's view (world +0x15500): press C four times in a machine
  python tools/write_watch.py --place 0x15500 --presses 4

With the game running with the mod of build/Release/mod, whose log gives where the game's world is. The script attaches
to the game as a debugger, sets the processor's watch on four bytes of the world (a debug register, in every thread),
and records each instruction that writes them, with the return addresses on the stack, as places in dirttown.exe. It
speaks its steps, and lets the game go again when the player has pressed the key. The game runs on as usual; it only
stops for a moment at each write.
"""

import argparse
import ctypes
import pathlib
import struct
import sys
import time
from collections import Counter
from dataclasses import dataclass, field

import memory_watch

WAIT_MS = 50  # how long one wait for the game's events lasts, so keys are seen in between
EXCEPTION_DEBUG_EVENT = 1
CREATE_THREAD_DEBUG_EVENT = 2
CREATE_PROCESS_DEBUG_EVENT = 3
EXIT_THREAD_DEBUG_EVENT = 4
LOAD_DLL_DEBUG_EVENT = 6
EXCEPTION_BREAKPOINT = 0x80000003
EXCEPTION_SINGLE_STEP = 0x80000004
DBG_CONTINUE = 0x00010002
DBG_EXCEPTION_NOT_HANDLED = 0x80010001
DEBUG_EVENT_BYTES = 176  # sizeof(DEBUG_EVENT) on 64-bit Windows

# CONTEXT on 64-bit Windows (winnt.h): its size, alignment and the places of the fields used.
CONTEXT_BYTES = 1232
CONTEXT_ALIGN = 16
CONTEXT_FLAGS_AT = 0x30
DR0_AT = 0x48
DR6_AT = 0x68
DR7_AT = 0x70
RSP_AT = 0x98
RIP_AT = 0xF8
CONTEXT_CONTROL_AND_DEBUG = 0x00100011  # CONTEXT_AMD64 | CONTEXT_CONTROL | CONTEXT_DEBUG_REGISTERS
WATCH_WRITES_OF_4_BYTES = 0x1 | (0x1 << 16) | (0x3 << 18)  # DR7: L0, RW0 = write, LEN0 = 4 bytes

STACK_WORDS = 64  # 8-byte words of the stack looked at for return addresses
MOST_CALLERS = 6
EXE_BYTES = 0x3000000  # the exe's size in memory, roughly: return addresses past it are not its


@dataclass
class Debugger:
    pid: int
    kernel: ctypes.WinDLL = field(default_factory=lambda: ctypes.WinDLL("kernel32", use_last_error=True))
    threads: dict[int, int] = field(default_factory=dict)  # thread id: handle
    base: int = 0
    place: int = 0
    process: int = 0
    writes: Counter[tuple[int, ...]] = field(default_factory=Counter)

    def __post_init__(self) -> None:
        for name in ("GetThreadContext", "SetThreadContext", "SuspendThread", "ResumeThread", "CloseHandle"):
            getattr(self.kernel, name).argtypes = [ctypes.c_void_p] + ([ctypes.c_void_p] if "Context" in name else [])
        self.kernel.ContinueDebugEvent.argtypes = [ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32]
        self.kernel.WaitForDebugEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
        self.kernel.DebugActiveProcess.argtypes = [ctypes.c_uint32]
        self.kernel.DebugActiveProcessStop.argtypes = [ctypes.c_uint32]
        self.kernel.ReadProcessMemory.argtypes = [
            ctypes.c_void_p,
            ctypes.c_void_p,
            ctypes.c_void_p,
            ctypes.c_size_t,
            ctypes.POINTER(ctypes.c_size_t),
        ]

    def context(self, thread: int) -> tuple[ctypes.Array[ctypes.c_char], int] | None:
        """The thread's registers: a buffer, and where in it the aligned CONTEXT starts."""
        buffer = ctypes.create_string_buffer(CONTEXT_BYTES + CONTEXT_ALIGN)
        start = (-ctypes.addressof(buffer)) % CONTEXT_ALIGN
        struct.pack_into("<I", buffer, start + CONTEXT_FLAGS_AT, CONTEXT_CONTROL_AND_DEBUG)
        if not self.kernel.GetThreadContext(thread, ctypes.addressof(buffer) + start):
            return None
        return buffer, start

    def set_watch(self, thread: int, on: bool) -> None:
        found = self.context(thread)
        if found is None:
            return
        buffer, start = found
        struct.pack_into("<Q", buffer, start + DR0_AT, self.place if on else 0)
        struct.pack_into("<Q", buffer, start + DR6_AT, 0)
        struct.pack_into("<Q", buffer, start + DR7_AT, WATCH_WRITES_OF_4_BYTES if on else 0)
        self.kernel.SetThreadContext(thread, ctypes.addressof(buffer) + start)

    def read(self, address: int, size: int) -> bytes:
        buffer = ctypes.create_string_buffer(size)
        done = ctypes.c_size_t(0)
        self.kernel.ReadProcessMemory(self.process, address, buffer, size, ctypes.byref(done))
        return buffer.raw[: done.value]

    def caught(self, thread: int) -> None:
        """A write: the instruction after it, and the return addresses on the stack, as places in the exe."""
        found = self.context(thread)
        if found is None:
            return
        buffer, start = found
        rip, rsp = (
            struct.unpack_from("<Q", buffer, start + RIP_AT)[0],
            struct.unpack_from("<Q", buffer, start + RSP_AT)[0],
        )
        stack = self.read(rsp, STACK_WORDS * 8)
        words = [struct.unpack_from("<Q", stack, i)[0] for i in range(0, len(stack) - 7, 8)]
        callers = [w - self.base for w in words if self.base <= w < self.base + EXE_BYTES][:MOST_CALLERS]
        self.writes[(rip - self.base, *callers)] += 1
        self.set_watch(thread, True)  # DR6 cleared, the watch kept

    def handle(self, event: bytes) -> int:
        code, _, thread_id = struct.unpack_from("<III", event, 0)
        if code == CREATE_PROCESS_DEBUG_EVENT:
            file, self.process, thread, self.base = struct.unpack_from("<QQQQ", event, 16)
            self.kernel.CloseHandle(file)
            self.threads[thread_id] = thread
            self.set_watch(thread, True)
        elif code == CREATE_THREAD_DEBUG_EVENT:
            thread = struct.unpack_from("<Q", event, 16)[0]
            self.threads[thread_id] = thread
            self.set_watch(thread, True)
        elif code == EXIT_THREAD_DEBUG_EVENT:
            self.threads.pop(thread_id, None)
        elif code == LOAD_DLL_DEBUG_EVENT:
            self.kernel.CloseHandle(struct.unpack_from("<Q", event, 16)[0])
        elif code == EXCEPTION_DEBUG_EVENT:
            exception = struct.unpack_from("<I", event, 16)[0]
            if exception == EXCEPTION_SINGLE_STEP and thread_id in self.threads:
                self.caught(self.threads[thread_id])
                return DBG_CONTINUE
            return DBG_CONTINUE if exception == EXCEPTION_BREAKPOINT else DBG_EXCEPTION_NOT_HANDLED
        return DBG_CONTINUE

    def step(self) -> bool:
        """Handles the game's next event, if one comes soon. Whether one came."""
        event = ctypes.create_string_buffer(DEBUG_EVENT_BYTES)
        if not self.kernel.WaitForDebugEvent(event, WAIT_MS):
            return False
        answer = self.handle(event.raw)
        pid, thread_id = struct.unpack_from("<II", event.raw, 4)
        self.kernel.ContinueDebugEvent(pid, thread_id, answer)
        return True

    def let_go(self) -> None:
        """Every watch off, then the game is no longer debugged; it runs on."""
        for thread in self.threads.values():
            self.kernel.SuspendThread(thread)
            self.set_watch(thread, False)
            self.kernel.ResumeThread(thread)
        while self.step():  # writes caught in between are still answered
            pass
        self.kernel.DebugActiveProcessStop(self.pid)


def watch(debugger: Debugger, key: str, presses: int) -> None:
    user32 = ctypes.WinDLL("user32")
    code = ord(key.upper())
    pressed = 0
    was_down = False
    last = 0.0
    while pressed < presses or time.monotonic() < last + memory_watch.SETTLED:
        debugger.step()
        down = memory_watch.key_down(user32, code)
        if down and not was_down and pressed < presses:
            pressed += 1
            last = time.monotonic()
            print(f"write_watch: press {pressed}, {sum(debugger.writes.values())} write(s) so far")
        was_down = down


def report(debugger: Debugger, log: pathlib.Path) -> None:
    lines = [
        f"{count} x the instruction before {rip:#x}, from {', '.join(f'{c:#x}' for c in callers)}"
        for (rip, *callers), count in debugger.writes.most_common()
    ]
    out = log.with_name("write_watch.txt")
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    print(f"write_watch: {len(lines)} different write(s), written to {out}")


PROCESS_VM_WRITE_AND_OPERATION = 0x0020 | 0x0008 | 0x0010  # PROCESS_VM_WRITE, PROCESS_VM_OPERATION, PROCESS_VM_READ
VIEW_COPY = 0x15500  # the world's copy of the game's view, each frame (build 27366926: docs/game-memory.md)


def try_setting(pid: int, world: int, setting: str, key: str) -> None:
    """After one more press of the key, one byte of the world set as the game would, to see the game follow it."""
    place_text, value_text = setting.split("=")
    place, value = int(place_text, 16), int(value_text)
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenProcess.restype = ctypes.c_void_p
    kernel.WriteProcessMemory.argtypes = [
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_size_t,
        ctypes.c_void_p,
    ]
    process = memory_watch.Process(pid)
    memory_watch.say(f"Now press {key} once more, then do nothing.")
    user32 = ctypes.WinDLL("user32")
    while not memory_watch.key_down(user32, ord(key.upper())):
        time.sleep(0.01)
    time.sleep(2 * memory_watch.SETTLED)
    before = process.read(world + VIEW_COPY, 4), process.read(world + place, 1)
    handle = kernel.OpenProcess(PROCESS_VM_WRITE_AND_OPERATION, False, pid)
    written = handle and kernel.WriteProcessMemory(handle, world + place, bytes([value]), 1, None)
    time.sleep(memory_watch.SETTLED)
    after = process.read(world + VIEW_COPY, 4), process.read(world + place, 1)
    print(f"write_watch: set {place:#x} to {value}: {bool(written)}; view copy and byte before {before}, after {after}")
    memory_watch.say("Set. Did the view change?")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument(
        "--place", type=lambda text: int(text, 16), default=0x15500, help="bytes from the world's start"
    )
    parser.add_argument("--key", default="C", help="the key the player presses (a letter)")
    parser.add_argument("--presses", type=int, default=4, help="how many times")
    parser.add_argument("--log", type=pathlib.Path, default=memory_watch.LOG, help="the mod's log")
    parser.add_argument("--then-set", help="PLACE=VALUE: one byte of the world set after one more press, as 0x34a04=1")
    args = parser.parse_args()
    pid = memory_watch.game_pid()
    if pid is None:
        print("write_watch: the game is not running")
        return 1
    _, _, world = memory_watch.wait_in_machine(args.log)
    debugger = Debugger(pid, place=world + args.place)
    if not debugger.kernel.DebugActiveProcess(pid):
        print(f"write_watch: cannot debug the game: error {ctypes.get_last_error()}")
        return 1
    debugger.kernel.DebugSetProcessKillOnExit(False)  # the game lives on if this script stops
    try:
        memory_watch.say(f"Ready. Press {args.key} {args.presses} times, slowly.")
        watch(debugger, args.key, args.presses)
    finally:
        debugger.let_go()
    report(debugger, args.log)
    if args.then_set:
        try_setting(pid, world, args.then_set, args.key)
    else:
        memory_watch.say("Done. Thank you.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
