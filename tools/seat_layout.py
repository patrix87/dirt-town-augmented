"""Checking, in the running game, where the exe says the seat and the walker are (docs/game-memory.md, "The seat's
frame"): the frame each machine's own function gives for its seat, against the driver the mod reads today after
searching for it. A spoken session of about three minutes; it only reads the game's memory.

  python tools/seat_layout.py

With the game running with the mod of build/Release/mod (debug = on). The voice asks for a large loader, then a walk,
then a dozer: in each, drive or walk a circle for a while, then stand still. The mod's log gives the machine's object,
the world, and where the mod reads the seat ("the seat is read from the game's memory, at ...") and the walker. For
each machine the script works the seat's frame out as the game's function does, from the places found in the exe, and
writes where the mod's driver is in that frame: the same place all along, moving and still, means the frame is right
and the place is the driver's own offset from the eye. It also writes what settles a layout that is wrong or not known:
every frame and place in the machine's object near the driver, the physics bodies near the seat, and the start of the
machine's own function. Results go to seat_layout.txt beside the log.

The places are those of build 27535554 (2026-12-20). After a game update the class tables have moved: the script then
says the class is not known, and still writes the frames and places it finds.
"""

import argparse
import ctypes
import math
import pathlib
import struct
import sys
import time
from collections.abc import Callable
from dataclasses import dataclass
from typing import Any

import memory_watch
import pointer_path

# The world, build 27535554 (docs/game-memory.md).
CONTROLS = 0x15B60  # int32: 2 is a machine
INDEX = 0x15B5C  # int32: the player's machine in the list
MACHINES = 0x15760  # the list: a pointer, its count 8 after
PLAYER = 0x15C14  # int32: the player; with WALKERS, the player's own walker in the list (0xe89667)
WALKERS = 0x15690  # int64: where the walkers start in the list
PHYSICS = 0x4A40  # the physics the F8 dump asks a body's frame from (0x1172db5)

# A machine.
NAME = 8  # a pointer to letters, their count 8 after
FRAME_SLOT = 0x148  # in the machine's table of functions: the seat's frame (0xe89645)
PLACE_SLOT = 0xF0  # the machine's place, as the F8 dump prints it (0x116dacc)
RIG_SLOT = 0x158  # the cab's rig, which begins with a frame (0xe76660)

# A frame, 0x60 bytes: the three axes, 16 bytes each (three floats and one more), 16 bytes more, then the place.
PLACE_AT = 0x40  # three doubles (and one more), metres in the world
FRAME_BYTES = 0x60

# The walker (0x1164395 to 0x1164444, 0x1bcd287).
WALKER_PLACE = 0x1140  # three doubles
WALKER_YAW = 0x1190  # float, radians: the F8 dump's facing is pi less this
WALKER_RIDES = 0x1200  # int32: the machine the walker rides, -1 on foot

# A machine made from a file, a mod's (0x1bcfa20), and the seat in its definition (0x24ce40).
DEFINED = 0x1F3F870
DEFINITION = 0x1D70  # a pointer
BODY_FRAMES = 0x1D80  # a pointer: 0x100 bytes for each body, its frame 0x20 in
BODY_STRIDE = 0x100
BODY_FRAME_AT = 0x20
SEAT_SPRING = 0x1148  # float, metres: how far the seat's spring is in, added to the eye's height
HAS_SEAT = 0x510  # in the definition: a byte
SEAT_BODY = 0x400  # int32: which body
SEAT_EYE = 0x410  # three floats, metres in that body's frame
FACE_BETWEEN = 0x4E0  # int32: the other body the seat faces halfway to, or -1

# The physics bodies (0x16feac0): the body's centre of mass as doubles, its turn 0x20 in as four floats (x, y, z, w),
# its number 0x80 in.
BODY_TURN = 0x20
BODY_NUMBER = 0x80
BODY_BYTES = 0x90
MOST_BODIES = 50_000

SAMPLE_EVERY = 0.05  # seconds
MOVING = 0.3  # metres a second: slower counts as still
STEADY_METRES = 0.05  # the seat's spring travels 0.03 m
STEADY_DEGREES = 3.0
OBJECT_BYTES = 0x2400  # of a machine searched for frames and places
NEAR_METRES = 3.0
MOST_SHOWN = 30
FUNCTION_BYTES = 0x100

Vec = tuple[float, float, float]
Axes = tuple[Vec, Vec, Vec]
Turn = tuple[float, float, float, float]  # x, y, z, w


@dataclass(frozen=True)
class Frame:
    axes: Axes  # the body's x, y and z in the world
    place: Vec  # metres in the world


@dataclass(frozen=True)
class Seat:
    """Where one class of machine keeps what its seat's frame is made of: the frame of the seat's body in the
    machine, and in the object `settings` points to the eye, in that body's frame."""

    rows: int
    settings: int | None = None
    eye: int = 0
    spring: int | None = None  # float in the machine, metres, added to the eye's height
    other: int | None = None  # a second body's frame: the seat faces halfway between the two


# By the address of the class's table of functions, with the function decoded. Which machine each is, is a guess
# until this script has run: the excavator by its joints in the F8 dump, the dozer and the loader by their sizes.
SEATS: dict[int, Seat] = {
    0x1F3EE90: Seat(0x10C0),  # 0x1bcce60
    0x1F40140: Seat(0x10C0),  # 0x1bd2e40
    0x1F40650: Seat(0x1080),  # 0x1bd3d00
    0x1F40990: Seat(0x1400),  # 0x1bda650
    0x1F40CD0: Seat(0x1B80, 0x1090, 0x470, 0x1D14),  # 0x1bdeec0, the dozer?
    0x1F41330: Seat(0x10C0, 0x1090, 0x3C0),  # 0x1be0980
    0x1F41930: Seat(0x1300, 0x11B8, 0x7C0, 0x10A4),  # 0x1be2d80
    0x1F41C30: Seat(0x12A0, 0x1210, 0x8C0, 0x14A4, 0x1240),  # 0x1be3600, the large loader?
    0x1F42590: Seat(0x1420),  # 0x1be6eb0
    0x1F42A00: Seat(0x10C0, 0x1090, 0x420),  # 0x1be79e0
    0x1F43060: Seat(0x1520),  # 0x1be8a30
    0x1F43720: Seat(0x1120, 0x1090, 0x3D0),  # 0x1beadc0
    0x1F43A20: Seat(0x17A0, 0x1620, 0x4E0),  # 0x1beb920, the excavator
}


@dataclass(frozen=True)
class Sample:
    when: float  # seconds
    place: Vec  # of the seat or the walker, to tell moving from still
    offset: Vec  # the mod's figure in the seat's frame, or the walker's place in the figure's frame
    angles: tuple[float, ...]  # degrees


def unpack(process: memory_watch.Process, address: int, layout: str) -> tuple[Any, ...] | None:
    data = process.read(address, struct.calcsize(layout))
    return None if data is None else struct.unpack(layout, data)


def pointer(process: memory_watch.Process, address: int) -> int:
    value = unpack(process, address, "<Q")
    return 0 if value is None else value[0]


def number(process: memory_watch.Process, address: int, layout: str) -> float:
    value = unpack(process, address, layout)
    return math.nan if value is None else value[0]


def dot(a: Vec, b: Vec) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def minus(a: Vec, b: Vec) -> Vec:
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def frame_of(data: bytes, offset: int = 0) -> Frame | None:
    """The frame at these bytes, if they hold one: three axes of length one at right angles, and a place."""
    x: Vec = struct.unpack_from("<3f", data, offset)
    y: Vec = struct.unpack_from("<3f", data, offset + 0x10)
    z: Vec = struct.unpack_from("<3f", data, offset + 0x20)
    place: Vec = struct.unpack_from("<3d", data, offset + PLACE_AT)
    if not all(math.isfinite(n) for n in (*x, *y, *z, *place)):
        return None
    lengths = all(abs(dot(a, a) - 1.0) < 0.02 for a in (x, y, z))
    square = all(abs(dot(a, b)) < 0.02 for a, b in ((x, y), (y, z), (z, x)))
    return Frame((x, y, z), place) if lengths and square else None


def frame_at(process: memory_watch.Process, address: int) -> Frame | None:
    data = process.read(address, FRAME_BYTES)
    return None if data is None else frame_of(data)


def within(frame: Frame, point: Vec) -> Vec:
    """A point of the world in the frame: along its x, y and z, metres."""
    from_place = minus(point, frame.place)
    return (dot(frame.axes[0], from_place), dot(frame.axes[1], from_place), dot(frame.axes[2], from_place))


def out_of(frame: Frame, point: Vec) -> Vec:
    """A point of the frame in the world."""
    x, y, z = frame.axes
    return (
        frame.place[0] + point[0] * x[0] + point[1] * y[0] + point[2] * z[0],
        frame.place[1] + point[0] * x[1] + point[1] * y[1] + point[2] * z[1],
        frame.place[2] + point[0] * x[2] + point[1] * y[2] + point[2] * z[2],
    )


def angle_between(a: Axes, b: Axes) -> float:
    """The turn from one set of axes to the other, degrees."""
    trace = dot(a[0], b[0]) + dot(a[1], b[1]) + dot(a[2], b[2])
    return math.degrees(math.acos(max(-1.0, min(1.0, (trace - 1.0) / 2.0))))


def turn_of(axes: Axes) -> Turn:
    x, y, z = axes
    w = math.sqrt(max(0.0, 1.0 + x[0] + y[1] + z[2])) / 2.0
    return (
        math.copysign(math.sqrt(max(0.0, 1.0 + x[0] - y[1] - z[2])) / 2.0, y[2] - z[1]),
        math.copysign(math.sqrt(max(0.0, 1.0 - x[0] + y[1] - z[2])) / 2.0, z[0] - x[2]),
        math.copysign(math.sqrt(max(0.0, 1.0 - x[0] - y[1] + z[2])) / 2.0, x[1] - y[0]),
        w,
    )


def axes_of(turn: Turn) -> Axes:
    x, y, z, w = turn
    return (
        (1.0 - 2.0 * (y * y + z * z), 2.0 * (x * y + z * w), 2.0 * (x * z - y * w)),
        (2.0 * (x * y - z * w), 1.0 - 2.0 * (x * x + z * z), 2.0 * (y * z + x * w)),
        (2.0 * (x * z + y * w), 2.0 * (y * z - x * w), 1.0 - 2.0 * (x * x + y * y)),
    )


def halfway(a: Axes, b: Axes) -> Axes:
    """The turn halfway between two, as the game's function at 0x19e2040 makes the loader's seat face."""
    first = turn_of(a)
    second = turn_of(b)
    sign = 1.0 if sum(p * q for p, q in zip(first, second, strict=True)) >= 0.0 else -1.0
    mixed = [p + sign * q for p, q in zip(first, second, strict=True)]
    length = math.sqrt(sum(n * n for n in mixed)) or 1.0
    return axes_of((mixed[0] / length, mixed[1] / length, mixed[2] / length, mixed[3] / length))


def seated(body: Frame, eye: Vec, other: Frame | None) -> Frame:
    return Frame(body.axes if other is None else halfway(body.axes, other.axes), out_of(body, eye))


def defined_seat(process: memory_watch.Process, machine: int) -> Frame | None:
    """The seat of a machine made from a file, as the game's function at 0x1bcfa20 works it out."""
    definition = pointer(process, machine + DEFINITION)
    frames = pointer(process, machine + BODY_FRAMES)
    seat = unpack(process, definition + SEAT_BODY, "<i")
    if seat is None or unpack(process, definition + HAS_SEAT, "<B") in (None, (0,)):
        return frame_at(process, frames + BODY_FRAME_AT)
    body = frame_at(process, frames + seat[0] * BODY_STRIDE + BODY_FRAME_AT)
    eye = unpack(process, definition + SEAT_EYE, "<3f")
    spring = unpack(process, machine + SEAT_SPRING, "<f")
    between = unpack(process, definition + FACE_BETWEEN, "<i")
    if body is None or eye is None or spring is None or between is None:
        return None
    other = frame_at(process, frames + between[0] * BODY_STRIDE + BODY_FRAME_AT) if between[0] >= 0 else None
    return seated(body, (eye[0], eye[1] + spring[0], eye[2]), other)


def seat_of(process: memory_watch.Process, machine: int, table: int) -> Frame | None:
    """The seat's frame as the machine's own function would give it, for a class whose function is decoded."""
    if table == DEFINED:
        return defined_seat(process, machine)
    seat = SEATS.get(table)
    if seat is None:
        return None
    body = frame_at(process, machine + seat.rows)
    if body is None or seat.settings is None:
        return body
    eye = unpack(process, pointer(process, machine + seat.settings) + seat.eye, "<3f")
    spring = (0.0,) if seat.spring is None else unpack(process, machine + seat.spring, "<f")
    if eye is None or spring is None:
        return None
    other = None if seat.other is None else frame_at(process, machine + seat.other)
    return seated(body, (eye[0], eye[1] + spring[0], eye[2]), other)


def exe_base(process: memory_watch.Process) -> int:
    """Where the game's exe starts in its memory: the first of its modules."""
    psapi = ctypes.WinDLL("psapi")
    psapi.EnumProcessModules.argtypes = [
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_ulong,
        ctypes.POINTER(ctypes.c_ulong),
    ]
    modules = (ctypes.c_void_p * 1)()
    needed = ctypes.c_ulong(0)
    ok = psapi.EnumProcessModules(process.handle, modules, ctypes.sizeof(modules), ctypes.byref(needed))
    return (modules[0] or 0) if ok else 0


def name_of(process: memory_watch.Process, machine: int) -> str:
    letters = unpack(process, machine + NAME, "<QQ")
    if letters is None or not 0 < letters[1] < 64:
        return "?"
    return (process.read(letters[0], letters[1]) or b"?").decode("ascii", "replace")


def describe(process: memory_watch.Process, base: int, machine: int) -> list[str]:
    """The machine's class and its functions, and the start of its seat function when it is not decoded."""
    table = pointer(process, machine)
    slots = [pointer(process, table + slot) - base for slot in (FRAME_SLOT, PLACE_SLOT, RIG_SLOT)]
    known = "a file's machine" if table - base == DEFINED else "decoded" if table - base in SEATS else "not decoded"
    lines = [
        f"  {name_of(process, machine)} at {machine:#x}: class table {table - base:#x} ({known}), "
        f"seat function {slots[0]:#x}, place function {slots[1]:#x}, rig function {slots[2]:#x}"
    ]
    if known == "not decoded":
        code = process.read(base + slots[0], FUNCTION_BYTES) or b""
        lines.append(f"  seat function's bytes: {code.hex(' ')}")
    return lines


def world_lines(process: memory_watch.Process, world: int, machine: int) -> list[str]:
    """What the world says of the player: the machine, and the player's own walker and what it rides."""
    controls = number(process, world + CONTROLS, "<i")
    index = number(process, world + INDEX, "<i")
    machines = pointer(process, world + MACHINES)
    count = pointer(process, world + MACHINES + 8)
    listed = pointer(process, machines + int(index) * 8) if 0 <= index < count else 0
    own = number(process, world + PLAYER, "<i") + number(process, world + WALKERS, "<q")
    walker = pointer(process, machines + int(own) * 8) if 0 <= own < count else 0
    rides = number(process, walker + WALKER_RIDES, "<i")
    return [
        f"  world: controls {controls}, index {index} of {count}, the list's machine "
        f"{'is' if listed == machine else 'IS NOT'} the log's",
        f"  player's walker: list entry {own}, {name_of(process, walker)} at {walker:#x}, rides {rides}",
    ]


def player_walker(process: memory_watch.Process, world: int) -> int:
    machines = pointer(process, world + MACHINES)
    own = number(process, world + PLAYER, "<i") + number(process, world + WALKERS, "<q")
    return pointer(process, machines + int(own) * 8) if own >= 0 else 0


def wrapped(degrees: float) -> float:
    return (degrees + 180.0) % 360.0 - 180.0


def seat_sample(process: memory_watch.Process, machine: int, table: int, figure: Frame) -> Sample | None:
    seat = seat_of(process, machine, table)
    if seat is None:
        return None
    return Sample(time.monotonic(), seat.place, within(seat, figure.place), (angle_between(seat.axes, figure.axes),))


def walker_sample(process: memory_watch.Process, walker: int, figure: Frame) -> Sample | None:
    place = unpack(process, walker + WALKER_PLACE, "<3d")
    yaw = unpack(process, walker + WALKER_YAW, "<f")
    if place is None or yaw is None:
        return None
    heading = math.degrees(math.atan2(figure.axes[2][0], figure.axes[2][2]))
    turned = math.degrees(yaw[0])
    spot: Vec = (place[0], place[1], place[2])
    return Sample(time.monotonic(), spot, within(figure, spot), (wrapped(heading + turned), wrapped(heading - turned)))


def watch(
    process: memory_watch.Process,
    log: pathlib.Path,
    what: str,
    seconds: float,
    read: Callable[[Frame], Sample | None],
) -> tuple[list[Sample], Frame | None]:
    """Samples for a while, with the figure where the mod's log last said it reads it; and the last figure."""
    samples: list[Sample] = []
    figure: Frame | None = None
    address = 0
    asked = 0.0
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if time.monotonic() >= asked:
            found = pointer_path.latest(log, what)
            address = found[3] - PLACE_AT if found else 0
            asked = time.monotonic() + 1.0
        now = frame_at(process, address) if address else None
        sample = read(now) if now else None
        if now and sample:
            figure = now
            samples.append(sample)
        time.sleep(SAMPLE_EVERY)
    return samples, figure


def spread(values: list[float]) -> str:
    return f"{min(values):+.3f} to {max(values):+.3f}" if values else "none"


def is_steady(samples: list[Sample]) -> bool:
    metres = all(
        max(s.offset[i] for s in samples) - min(s.offset[i] for s in samples) <= STEADY_METRES for i in range(3)
    )
    first = samples[0].angles[0]
    turns = [wrapped(s.angles[0] - first) for s in samples]
    return metres and max(turns) - min(turns) <= STEADY_DEGREES


def summary(samples: list[Sample], names: tuple[str, ...]) -> list[str]:
    """The figure's offset and angles, for the samples taken moving and for those taken still."""
    if len(samples) < 2:
        return ["  no samples: the class is not decoded, or the mod did not read the figure from memory"]
    travelled = 0.0
    moving: list[Sample] = []
    still: list[Sample] = []
    for before, after in zip(samples, samples[1:], strict=False):
        step = math.sqrt(dot(minus(after.place, before.place), minus(after.place, before.place)))
        travelled += step
        fast = step / max(after.when - before.when, 1e-3) > MOVING
        (moving if fast else still).append(after)
    lines = [f"  {len(samples)} samples, {travelled:.1f} m travelled"]
    for label, group in (("moving", moving), ("still", still)):
        if not group:
            continue
        axes = ", ".join(f"{axis} {spread([s.offset[i] for s in group])}" for i, axis in enumerate("xyz"))
        angles = ", ".join(f"{name} {spread([s.angles[i] for s in group])}" for i, name in enumerate(names))
        lines.append(f"  {label} ({len(group)}): {axes} m; {angles} degrees")
    lines.append(f"  verdict: {'steady: the layout holds' if is_steady(samples) else 'NOT steady: see the search'}")
    return lines


def search(process: memory_watch.Process, name: str, start: int, figure: Frame) -> list[str]:
    """Every place and frame in an object near the mod's figure: what settles a layout that is wrong."""
    data = process.read(start, OBJECT_BYTES) or b""
    lines: list[str] = []
    for offset in range(0, len(data) - 23, 8):
        place: Vec = struct.unpack_from("<3d", data, offset)
        if not all(math.isfinite(n) for n in place):
            continue
        apart = within(figure, place)
        if math.sqrt(dot(apart, apart)) > NEAR_METRES:
            continue
        line = f"  {name}+{offset:#x}: a place, in the figure's frame {apart[0]:+.3f} {apart[1]:+.3f} {apart[2]:+.3f}"
        frame = frame_of(data, offset - PLACE_AT) if PLACE_AT <= offset <= len(data) - 32 else None
        if frame:
            line += f"; a frame from {name}+{offset - PLACE_AT:#x}, {angle_between(frame.axes, figure.axes):.1f} deg"
        lines.append(line)
    return lines[:MOST_SHOWN]


def bodies_near(process: memory_watch.Process, world: int, figure: Frame) -> list[str]:
    """The physics bodies near the figure, by the path the F8 dump takes to a body's frame (0x4b4180, 0x16feac0)."""
    system = pointer(process, pointer(process, world + PHYSICS + 0x28) + 0x38)
    manager = pointer(process, pointer(process, system + 0xF8) + 8)
    count = min(pointer(process, manager), MOST_BODIES)
    array = process.read(pointer(process, manager + 0x10), count * 8) or b""
    lines = [f"  physics: system {system:#x}, bodies {manager:#x}, {count} bodies"]
    for index in range(len(array) // 8):
        body = int.from_bytes(array[index * 8 : index * 8 + 8], "little")
        data = process.read(body, BODY_BYTES) if body and not body & 1 else None
        if data is None:
            continue
        centre: Vec = struct.unpack_from("<3d", data, 0)
        apart = within(figure, centre)
        if not all(math.isfinite(n) for n in apart) or math.sqrt(dot(apart, apart)) > NEAR_METRES:
            continue
        turn: Turn = struct.unpack_from("<4f", data, BODY_TURN)
        lines.append(
            f"  body {index} (number {struct.unpack_from('<I', data, BODY_NUMBER)[0]:#x}) at {body:#x}: centre in the "
            f"figure's frame {apart[0]:+.3f} {apart[1]:+.3f} {apart[2]:+.3f}, "
            f"{angle_between(axes_of(turn), figure.axes):.1f} deg"
        )
    return lines[: MOST_SHOWN + 1]


def machine_part(
    process: memory_watch.Process, base: int, log: pathlib.Path, found: tuple[str, int, int, int]
) -> list[str]:
    """One machine: what it is, then the mod's driver in the seat's frame while the player drives and stops."""
    name, machine, world, _ = found
    table = pointer(process, machine) - base
    lines = [f"== {name}", *describe(process, base, machine), *world_lines(process, world, machine)]
    memory_watch.say("Drive a full circle, then stop and sit still.")
    samples, figure = watch(process, log, "seat", 25.0, lambda now: seat_sample(process, machine, table, now))
    if figure is None:  # a class not decoded: the figure alone, for the search
        _, figure = watch(process, log, "seat", 2.0, lambda now: Sample(0.0, now.place, now.place, (0.0,)))
    lines += summary(samples, ("seat to driver",))
    if figure:
        lines += search(process, "machine", machine, figure) + bodies_near(process, world, figure)
    return lines


def walker_part(
    process: memory_watch.Process, base: int, log: pathlib.Path, found: tuple[str, int, int, int]
) -> list[str]:
    _, machine, world, _ = found
    walker = player_walker(process, world)
    lines = ["== on foot", *describe(process, base, machine), *world_lines(process, world, machine)]
    memory_watch.say("Walk a full circle, then stand still.")
    samples, figure = watch(process, log, "walker", 20.0, lambda now: walker_sample(process, walker, now))
    lines += summary(samples, ("heading plus yaw", "heading minus yaw"))
    if figure:
        lines += search(process, "walker", walker, figure)
    return lines


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--log", type=pathlib.Path, default=memory_watch.LOG, help="the mod's log")
    args = parser.parse_args()
    pid = memory_watch.game_pid()
    if pid is None:
        print("seat_layout: the game is not running")
        return 1
    process = memory_watch.Process(pid)
    base = exe_base(process)
    lines = [f"the game's exe at {base:#x}"]

    memory_watch.say("Get in the large loader, in the cab view.")
    first = pointer_path.wait_for(args.log, "seat", walking=False, other_than=None)
    lines += machine_part(process, base, args.log, first)

    memory_watch.say("Thank you. Now get out.")
    walking = pointer_path.wait_for(args.log, "walker", walking=True, other_than=None)
    lines += walker_part(process, base, args.log, walking)

    memory_watch.say("Thank you. Now get in the dozer, in the cab view.")
    second = pointer_path.wait_for(args.log, "seat", walking=False, other_than=first[0])
    lines += machine_part(process, base, args.log, second)

    text = "\n".join(lines)
    (args.log.parent / "seat_layout.txt").write_text(text + "\n", encoding="utf-8")
    print(text)
    memory_watch.say("Done. Thank you.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
