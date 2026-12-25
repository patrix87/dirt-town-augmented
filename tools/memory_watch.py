"""Watching the game's memory while the player changes one thing again and again, to find where the game keeps it: the
last step of docs/game-memory.md. It only reads; the game runs on as usual.

  python tools/memory_watch.py                 # the view: C pressed six times in a machine, as the voice says
  python tools/memory_watch.py --key V --presses 8

With the game running with the mod of build/Release/mod: the mod's log gives where the game's world and the player's
machine are. The script speaks its steps with Windows' voice, watches the key, and takes pictures of the world, the
machine and what they point to. A place that takes two values in turn, once at each press and still between presses, is
a candidate; they are printed and written to memory_watch.txt beside the log.
"""

import argparse
import ctypes
import pathlib
import pickle
import re
import subprocess
import sys
import time
from dataclasses import dataclass, field

ROOT = pathlib.Path(__file__).resolve().parent.parent
LOG = ROOT / "build/Release/mod/DirtTownAugmented.log"
GAME = "dirttown.exe"

PROCESS_VM_READ = 0x0010
PROCESS_QUERY_INFORMATION = 0x0400
KEY_DOWN = 0x8000  # GetAsyncKeyState: the key is down now

WORLD_BYTES = 0x20000  # the world's places found so far are below 0x16000 (build 27366926)
MACHINE_BYTES = 0x10000  # a machine's own object, as far as it can be read
POINTED_BYTES = 0x400  # of each object the world or the machine points to
MOST_POINTED = 2000  # objects followed, at most
LOWEST_POINTER = 0x10000
HIGHEST_POINTER = 0x7FFF_FFFF_FFFF  # the top of a process's own memory on 64-bit Windows

PICTURE_EVERY = 0.25  # seconds between pictures
SETTLED = 1.0  # seconds after a press before the new value counts: the game changes the view over a few frames
LEAST_GAP = 2.0  # seconds between presses the player is asked for
MOST_SHOWN = 40  # candidates printed


@dataclass
class Region:
    name: str
    address: int
    size: int


@dataclass
class Picture:
    when: float
    data: list[bytes | None]


@dataclass
class Session:
    regions: list[Region]
    pictures: list[Picture] = field(default_factory=list)
    presses: list[float] = field(default_factory=list)


class Process:
    """The game's process, opened to read its memory."""

    def __init__(self, pid: int) -> None:
        self.kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        self.kernel.OpenProcess.restype = ctypes.c_void_p
        self.kernel.ReadProcessMemory.argtypes = [
            ctypes.c_void_p,
            ctypes.c_void_p,
            ctypes.c_void_p,
            ctypes.c_size_t,
            ctypes.POINTER(ctypes.c_size_t),
        ]
        self.handle = self.kernel.OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, False, pid)
        if not self.handle:
            raise OSError(f"cannot open the game's process {pid}: error {ctypes.get_last_error()}")

    def read(self, address: int, size: int) -> bytes | None:
        buffer = ctypes.create_string_buffer(size)
        done = ctypes.c_size_t(0)
        ok = self.kernel.ReadProcessMemory(self.handle, address, buffer, size, ctypes.byref(done))
        return buffer.raw[: done.value] if ok and done.value == size else None


def game_pid() -> int | None:
    found = subprocess.run(
        ["tasklist", "/FI", f"IMAGENAME eq {GAME}", "/FO", "CSV", "/NH"], capture_output=True, text=True, check=False
    )
    for line in found.stdout.splitlines():
        cells = line.strip('"').split('","')
        if len(cells) > 1 and cells[0].lower() == GAME:
            return int(cells[1])
    return None


def player(log: pathlib.Path) -> tuple[str, int, int] | None:
    """The machine the player controls now, its address and the world's, from the mod's log; only in a world where the
    player has walked, as the main menu's scene has machines too but no walker."""
    lines = re.findall(
        r"the player controls (\S+), at (0x[0-9a-f]+) in a world at (0x[0-9a-f]+)", log.read_text("utf-8")
    )
    if not lines:
        return None
    name, machine, world = lines[-1]
    if not any(walked == "walker" and place == world for walked, _, place in lines):
        return None
    return name, int(machine, 16), int(world, 16)


def say(text: str) -> None:
    """Spoken with Windows' voice, without waiting."""
    script = (
        f"Add-Type -AssemblyName System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).Speak('{text}')"
    )
    subprocess.Popen(["powershell", "-NoProfile", "-Command", script])
    print(f"memory_watch: {text}")


def readable(process: Process, address: int, size: int) -> int:
    """How many bytes from address can be read, in pages of 4 KiB, up to size."""
    page = 0x1000
    done = 0
    while done < size and process.read(address + done, page) is not None:
        done += page
    return done


def regions(process: Process, world: int, machine: int) -> list[Region]:
    """The world, the machine, and the start of every object they point to."""
    own = [Region("world", world, readable(process, world, WORLD_BYTES))]
    own.append(Region("machine", machine, readable(process, machine, MACHINE_BYTES)))
    pointed: list[Region] = []
    seen: set[int] = set()
    for region in own:
        data = process.read(region.address, region.size) or b""
        for offset in range(0, len(data) - 7, 8):
            value = int.from_bytes(data[offset : offset + 8], "little")
            if LOWEST_POINTER < value < HIGHEST_POINTER and value not in seen and len(pointed) < MOST_POINTED:
                seen.add(value)
                if process.read(value, POINTED_BYTES) is not None:
                    pointed.append(Region(f"{region.name}+{offset:#x}->", value, POINTED_BYTES))
    return own + pointed


def picture(process: Process, watched: list[Region]) -> Picture:
    return Picture(time.monotonic(), [process.read(r.address, r.size) for r in watched])


def key_down(user32: ctypes.WinDLL, key: int) -> bool:
    return bool(user32.GetAsyncKeyState(key) & KEY_DOWN)


def watch(process: Process, session: Session, key: str, presses: int) -> None:
    user32 = ctypes.WinDLL("user32")
    code = ord(key.upper())
    was_down = False
    next_picture = 0.0
    told = 0
    while True:
        now = time.monotonic()
        if now >= next_picture:
            session.pictures.append(picture(process, session.regions))
            next_picture = now + PICTURE_EVERY
        down = key_down(user32, code)
        if down and not was_down and len(session.presses) < presses:
            session.presses.append(now)
        was_down = down
        if len(session.presses) > told and now > session.presses[-1] + SETTLED:
            told = len(session.presses)
            if told < presses:
                say(f"{told}. Wait a moment, then press {key} again.")
        if told == presses and now > session.presses[-1] + 2 * SETTLED:  # pictures of the last value too
            say("Done. Thank you.")
            return
        time.sleep(0.01)


def value_at(data: bytes | None, offset: int) -> int | None:
    return None if data is None or offset >= len(data) else data[offset]


def states(session: Session, index: int, offset: int) -> list[tuple[int, int]] | None:
    """The byte's value before the first press and after each press, with the presses before it, if it stayed still
    between presses. A press too soon after the one before leaves no still moment: that one is skipped."""
    bounds = [*session.presses, float("inf")]
    result: list[tuple[int, int]] = []
    start = session.pictures[0].when
    for pressed, end in enumerate(bounds):
        values = {value_at(p.data[index], offset) for p in session.pictures if start <= p.when < end}
        if len(values) > 1 or None in values:
            return None
        if values:
            result.append((values.pop() or 0, pressed))
        start = end + SETTLED
    return result


def toggles(values: list[tuple[int, int]]) -> bool:
    """Two values in turn: a new one after an odd number of presses, the same after an even one."""
    if len(values) < 3 or len({value for value, _ in values}) != 2:
        return False
    pairs = zip(values, values[1:], strict=False)
    return all((a != b) == ((after - before) % 2 == 1) for (a, before), (b, after) in pairs)


def candidates(session: Session) -> list[tuple[str, int, list[tuple[int, int]]]]:
    first = session.pictures[0]
    after = [p for p in session.pictures if p.when >= session.presses[0] + SETTLED]
    if not after:
        return []
    found: list[tuple[str, int, list[tuple[int, int]]]] = []
    for index, region in enumerate(session.regions):
        before, later = first.data[index], after[0].data[index]
        if before is None or later is None or before == later:
            continue
        for offset in (i for i in range(len(before)) if before[i] != later[i]):
            values = states(session, index, offset)
            if values is not None and toggles(values):
                found.append((region.name, offset, values))
    return found


def report(session: Session, found: list[tuple[str, int, list[tuple[int, int]]]], log: pathlib.Path) -> None:
    lines = [f"{len(session.presses)} presses, {len(session.pictures)} pictures, {len(session.regions)} objects"]
    lines += [
        f"{name}{offset:#x} at {r.address + offset:#x}: {values}"
        for name, offset, values in found
        for r in session.regions
        if r.name == name
    ]
    out = log.with_name("memory_watch.txt")
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    for line in lines[: MOST_SHOWN + 1]:
        print(line)
    print(f"memory_watch: {len(found)} candidate(s), written to {out}")


def wait_in_machine(log: pathlib.Path) -> tuple[str, int, int]:
    """Silent until the player walks in a map, as the menus and the loading take a while; then asks for a machine."""
    said = False
    while True:
        now = player(log)
        if now is not None and now[0] != "walker":
            return now
        if now is not None and not said:
            say("Get in a machine, and sit still.")
            said = True
        time.sleep(0.5)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--key", default="C", help="the key that changes what is looked for (a letter)")
    parser.add_argument("--presses", type=int, default=6, help="how many times the player presses it")
    parser.add_argument("--log", type=pathlib.Path, default=LOG, help="the mod's log")
    args = parser.parse_args()
    pid = game_pid()
    if pid is None:
        print("memory_watch: the game is not running")
        return 1
    process = Process(pid)
    name, machine, world = wait_in_machine(args.log)
    session = Session(regions(process, world, machine))
    print(f"memory_watch: {name} at {machine:#x}, world at {world:#x}, {len(session.regions)} objects watched")
    say(f"Ready. Sit still, and press {args.key} {args.presses} times, waiting a moment after each.")
    watch(process, session, args.key, args.presses)
    with args.log.with_name("memory_watch.pickle").open("wb") as kept:  # to look again without the game
        pickle.dump(session, kept)
    report(session, candidates(session), args.log)
    return 0


if __name__ == "__main__":
    sys.exit(main())
