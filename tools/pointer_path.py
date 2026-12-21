"""Finding the path in the game's memory from the player's machine, or from the game's world, to where the game keeps
the seat and the walker: the mod reads them there today after searching for them, and with a path it would never
search, nor ask the game's renderer. A spoken session; it only reads the game's memory.

  python tools/pointer_path.py

With the game running with the mod of build/Release/mod. The mod's log gives the machine's object, the world, and where
it reads the seat ("the seat is read from the game's memory, at ...") and the walker. The script follows the pointers
in the machine (three steps deep) and in the world (two) to those places, in two machines and on foot; a path found in
both machines is one the mod can follow. Results go to pointer_path.txt beside the log.
"""

import argparse
import pathlib
import re
import sys
import time
from collections.abc import Iterator
from dataclasses import dataclass

import memory_watch

POINTER_LOW = 0x10000
POINTER_HIGH = 0x7FFF_FFFF_FFFF
WORLD_BYTES = 0x40000  # the places found so far are below 0x35000 (build 27366926)
MACHINE_BYTES = 0x2000
OBJECT_BYTES = 0x800  # of each object a pointer leads to
MOST_READS = 400_000  # objects read in one search


@dataclass(frozen=True)
class Path:
    root: str  # "machine" or "world"
    steps: tuple[int, ...]  # offsets: each but the last is a pointer read at it; the last is where the place is

    def text(self) -> str:
        reads = "".join(f" -> [+{step:#x}]" for step in self.steps[:-1])
        return f"{self.root}{reads} + {self.steps[-1]:#x}"


def pointers(data: bytes) -> Iterator[tuple[int, int]]:
    for offset in range(0, len(data) - 7, 8):
        value = int.from_bytes(data[offset : offset + 8], "little")
        if POINTER_LOW < value < POINTER_HIGH:
            yield offset, value


def search(process: memory_watch.Process, root: str, start: int, size: int, depth: int, target: int) -> list[Path]:
    """Every path of pointers from start to the object that holds target, at most depth reads deep."""
    found: list[Path] = []
    level: list[tuple[int, int, tuple[int, ...]]] = [(start, size, ())]
    seen = {start}
    reads = 0
    for _ in range(depth + 1):
        following: list[tuple[int, int, tuple[int, ...]]] = []
        for base, span, steps in level:
            if base <= target < base + span:
                found.append(Path(root, (*steps, target - base)))
            if len(steps) == depth or reads >= MOST_READS:
                continue
            data = process.read(base, span) or b""
            reads += 1
            for offset, value in pointers(data):
                if value not in seen and process.read(value, 8) is not None:
                    seen.add(value)
                    following.append((value, OBJECT_BYTES, (*steps, offset)))
        level = following
    return found


def latest(log: pathlib.Path, what: str) -> tuple[str, int, int, int] | None:
    """The machine, its object, the world, and the last place of the seat or walker read after the machine was named."""
    text = log.read_text("utf-8")
    machines = list(re.finditer(r"the player controls (\S+), at (0x[0-9a-f]+) in a world at (0x[0-9a-f]+)", text))
    if not machines:
        return None
    last = machines[-1]
    places = re.findall(rf"stereo: the {what} is read from the game's memory, at (0x[0-9a-f]+)", text[last.end() :])
    if not places:
        return None
    return last[1], int(last[2], 16), int(last[3], 16), int(places[-1], 16)


def wait_for(log: pathlib.Path, what: str, walking: bool, other_than: str | None) -> tuple[str, int, int, int]:
    while True:
        found = latest(log, what)
        if found and (found[0] == "walker") == walking and found[0] != other_than:
            return found
        time.sleep(0.5)


def paths_to(process: memory_watch.Process, found: tuple[str, int, int, int]) -> set[Path]:
    _, machine, world, target = found
    return set(search(process, "machine", machine, MACHINE_BYTES, 3, target)) | set(
        search(process, "world", world, WORLD_BYTES, 2, target)
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--log", type=pathlib.Path, default=memory_watch.LOG, help="the mod's log")
    args = parser.parse_args()
    pid = memory_watch.game_pid()
    if pid is None:
        print("pointer_path: the game is not running")
        return 1
    process = memory_watch.Process(pid)
    lines: list[str] = []

    memory_watch.say("Get in a machine with a cab, and sit still.")
    first = wait_for(args.log, "seat", walking=False, other_than=None)
    memory_watch.say("Thank you. Looking.")
    seat_first = paths_to(process, first)
    lines.append(f"seat in {first[0]} at {first[3]:#x}: {len(seat_first)} path(s)")

    memory_watch.say("Now get out, and walk a few steps.")
    walker = wait_for(args.log, "walker", walking=True, other_than=None)
    memory_watch.say("Thank you. Looking.")
    walker_paths = paths_to(process, walker)
    lines.append(f"walker at {walker[3]:#x}: {len(walker_paths)} path(s)")
    lines += [f"  walker: {path.text()}" for path in sorted(walker_paths, key=lambda p: len(p.steps))[:40]]

    memory_watch.say("Now get in another kind of machine, and sit still.")
    second = wait_for(args.log, "seat", walking=False, other_than=first[0])
    memory_watch.say("Thank you. Looking. Then you are done.")
    seat_second = paths_to(process, second)
    both = sorted(seat_first & seat_second, key=lambda p: len(p.steps))
    lines.append(f"seat in {second[0]} at {second[3]:#x}: {len(seat_second)} path(s), {len(both)} in both machines")
    lines += [f"  seat, both machines: {path.text()}" for path in both[:40]]

    text = "\n".join(lines)
    (args.log.parent / "pointer_path.txt").write_text(text + "\n", encoding="utf-8")
    print(text)
    memory_watch.say("Done. Thank you.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
