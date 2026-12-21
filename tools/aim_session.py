"""A guided session that checks aiming in first person on foot (aim_from_eye): with it, the game's tools aim along
the player's line of sight, from the dominant eye, instead of from the game's camera behind the walker. The script
speaks the steps, notes where the mod's log is at each one, then sums up what the mod's "aim:" lines say for each
step: whether the game asks for its aim once a frame, from which camera, and how far the player's ray is from it.
What only the player can tell, where the paint and the sticks landed, it asks at the end.

  python tools/aim_session.py                 # the guided session, with the game running with the mod
  python tools/aim_session.py --analyze       # the sums again, from the files of the last session

With the game running with the mod of build/Release/mod, and aim_from_eye = on and debug = on in its DirtTownVR.ini.
On foot, in first person (F7), with the spray can at hand, some metres of flat ground ahead. It only reads the mod's
log. The steps go to aim_steps.csv and the sums to aim_session.txt, beside the log.
"""

import argparse
import csv
import pathlib
import re
import statistics
import sys
import time
from dataclasses import dataclass

import memory_watch

STEPS = (
    (
        "ahead",
        "Take the spray can. Look at a spot on the ground three metres ahead, and spray it. Keep your head still.",
    ),
    ("left", "Do not touch the mouse. Turn your head to a spot on the ground far to the left, and spray it."),
    ("right", "Still without the mouse, turn your head to a spot far to the right, and spray it."),
    ("leaning", "Lean your head a hand's width to the side, look at the first spot again, and spray it."),
    ("near", "Look down at a spot one metre in front of your feet, and spray it."),
    ("sticks", "Take the grade sticks. Look at a spot, plant a stick. Look at another spot, plant another."),
)
STEP_SECONDS = 12.0
LINES_EVERY_SECONDS = 2.0  # the mod writes its lines on the aim that often
HOOKED = "the tools aim where the player looks"
SAME_CAMERA_M = 0.05  # the game's ray starts at its renderer's camera when it is this near: a frame's walk at most

CALLS = re.compile(r"aim: (\d+) calls of the game's aim in (\d+) frames, (\d+) given the player's sight, on (\w+)")
GAME_RAY = re.compile(r"aim: the game's ray from .* pitch (-?[\d.]+) degrees, ([\d.]+) m from the camera")
PLAYER_RAY = re.compile(r"aim: the player's ray from .* pitch (-?[\d.]+) degrees, ([\d.]+) m from .* ([\d.]+) degrees")


@dataclass
class Step:
    name: str
    begins: int  # bytes of the log before the step
    ends: int


@dataclass
class Aim:
    """What the mod's lines of one step say."""

    calls: int = 0
    frames: int = 0
    sights: int = 0
    other_thread: bool = False
    from_camera: tuple[float, ...] = ()  # metres from the game's ray to its renderer's camera
    game_pitch: tuple[float, ...] = ()  # degrees
    player_pitch: tuple[float, ...] = ()
    apart: tuple[float, ...] = ()  # metres from the game's ray to the player's
    off: tuple[float, ...] = ()  # degrees between them


def read_aim(text: str) -> Aim:
    aim = Aim()
    for calls, frames, sights, thread in CALLS.findall(text):
        aim.calls += int(calls)
        aim.frames += int(frames)
        aim.sights += int(sights)
        aim.other_thread = aim.other_thread or thread == "another"
    game = GAME_RAY.findall(text)
    player = PLAYER_RAY.findall(text)
    aim.game_pitch = tuple(float(pitch) for pitch, _ in game)
    aim.from_camera = tuple(float(distance) for _, distance in game)
    aim.player_pitch = tuple(float(pitch) for pitch, _, _ in player)
    aim.apart = tuple(float(distance) for _, distance, _ in player)
    aim.off = tuple(float(angle) for _, _, angle in player)
    return aim


def summary(name: str, aim: Aim) -> str:
    if aim.calls == 0:
        return f"{name:8}  the game did not ask for its aim: not on foot, or the hook is not there"
    mean = statistics.fmean
    lines = [
        f"{name:8}  {aim.calls} calls of the game's aim in {aim.frames} frames, {aim.sights} given the player's "
        f"sight, on {'another' if aim.other_thread else 'the render'} thread"
    ]
    if aim.from_camera:
        lines.append(
            f"          the game's ray: pitch {mean(aim.game_pitch):6.1f} degrees, up to {max(aim.from_camera):.3f} m "
            f"from its renderer's camera"
        )
    if aim.off:
        lines.append(
            f"          the player's ray: pitch {mean(aim.player_pitch):6.1f} degrees, {mean(aim.apart):.2f} m from "
            f"the game's, {min(aim.off):.1f} to {max(aim.off):.1f} degrees off it"
        )
    return "\n".join(lines)


def verdict(aims: list[Aim]) -> str:
    """What the whole session says about the reading of the game's code (docs/game-memory.md, "The aim on foot")."""
    calls = sum(aim.calls for aim in aims)
    frames = sum(aim.frames for aim in aims)
    sights = sum(aim.sights for aim in aims)
    if calls == 0:
        return "No call of the game's aim was seen: is aim_from_eye on, debug on, and the walk in first person?"
    distances = [distance for aim in aims for distance in aim.from_camera]
    lines = [
        f"The game asks for its aim {calls / max(frames, 1):.2f} times a frame (1.00 expected), "
        f"{100.0 * sights / calls:.0f} % of them given the player's sight (100 expected).",
        "It asks on another thread than the renderer's: fine, the hook shares the sight through a lock."
        if any(aim.other_thread for aim in aims)
        else "It asks on the render thread.",
    ]
    if distances:
        same = max(distances) <= SAME_CAMERA_M
        lines.append(
            f"The game's own ray starts {'at' if same else 'away from'} the camera its renderer gets "
            f"(up to {max(distances):.3f} m): {'as read in its code' if same else 'NOT as read in its code'}."
        )
    return "\n".join(lines)


def analyze(log: pathlib.Path, steps: list[Step]) -> str:
    data = log.read_bytes()
    aims = [read_aim(data[step.begins : step.ends].decode("utf-8", "replace")) for step in steps]
    lines = [summary(step.name, aim) for step, aim in zip(steps, aims, strict=True)]
    lines.append(verdict(aims))
    lines.append(
        "For the product owner to say: did the paint land on the spot looked at, in each step (ahead, left, right, "
        "leaning, near)? Did each stick stand where you looked? And with aim_from_eye = off, for comparison?"
    )
    return "\n".join(lines)


def run_steps(log: pathlib.Path) -> list[Step]:
    steps: list[Step] = []
    for name, words in STEPS:
        memory_watch.say(words)
        time.sleep(6.0)  # time to hear it and start
        begins = log.stat().st_size
        time.sleep(STEP_SECONDS)
        steps.append(Step(name, begins, log.stat().st_size))
        print(f"aim_session: {name} done")
    memory_watch.say("Done. Thank you. Remember where the paint and the sticks landed.")
    time.sleep(LINES_EVERY_SECONDS)
    return steps


def save_steps(steps: list[Step], file: pathlib.Path) -> None:
    with file.open("w", newline="", encoding="utf-8") as out:
        writer = csv.writer(out)
        writer.writerow(["step", "begins", "ends"])
        for step in steps:
            writer.writerow([step.name, step.begins, step.ends])


def load_steps(file: pathlib.Path) -> list[Step]:
    with file.open(encoding="utf-8") as source:
        return [Step(row["step"], int(row["begins"]), int(row["ends"])) for row in csv.DictReader(source)]


def wait_on_foot(log: pathlib.Path) -> None:
    """Silent until the player is in a map; then asks for a walk, if the player sits in a machine."""
    said = False
    while True:
        now = memory_watch.player(log)
        if now is not None and now[0] == "walker":
            return
        if now is not None and not said:
            memory_watch.say("Get out of the machine, and stand on flat ground.")
            said = True
        time.sleep(0.5)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--analyze", action="store_true", help="only sum up the last session's files")
    parser.add_argument("--log", type=pathlib.Path, default=memory_watch.LOG, help="the mod's log")
    args = parser.parse_args()
    folder = args.log.parent
    if not args.analyze:
        if memory_watch.game_pid() is None:
            print("aim_session: the game is not running")
            return 1
        text = args.log.read_text("utf-8")
        if HOOKED not in text:
            print("aim_session: the aim is not hooked: set aim_from_eye = on in DirtTownVR.ini, then start the game")
            print("             (or the log says why: 'the game's function that aims its tools on foot ...')")
            return 1
        if "each frame's times go to" not in text:
            print("aim_session: no lines on the aim: set debug = on in DirtTownVR.ini, then start the game")
            return 1
        wait_on_foot(args.log)
        save_steps(run_steps(args.log), folder / "aim_steps.csv")
    text = analyze(args.log, load_steps(folder / "aim_steps.csv"))
    (folder / "aim_session.txt").write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
