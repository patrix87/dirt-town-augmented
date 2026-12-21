"""A guided session that measures the mod frame by frame, step by step: sitting still in a machine, turning the cab,
digging, walking. With debug = on, the mod writes each frame's times to DirtTownVR-frames.csv beside its log; this
script speaks the steps, notes when each one runs, then sums each step up: to see in which one frames come late, and
whether the time is the game's, the mod's or the graphics card's.

  python tools/profile_session.py                 # the guided session, with the game running with the mod
  python tools/profile_session.py --analyze       # the sums again, from the files of the last session

With the game running with the mod of build/Release/mod and debug = on in its DirtTownVR.ini. The steps go to
profile_steps.csv and the sums to profile_session.txt, beside the log.
"""

import argparse
import csv
import pathlib
import statistics
import sys
import time
from dataclasses import dataclass

import memory_watch

STEPS = (
    ("sitting", "Sit still in the machine, and look ahead."),
    ("turning", "Turn the cab, or drive in circles, left and right."),
    ("digging", "Dig, and dump the load."),
    ("walking", "Get out, and walk around."),
)
STEP_SECONDS = 20.0
ROWS_EVERY_SECONDS = 10.0  # the mod writes its rows with the log's timing line
LATE = 1.25  # a frame later than this times the session's usual one counts as late


@dataclass
class Step:
    name: str
    begins_ms: float
    ends_ms: float


def day_ms() -> float:
    return time.time() * 1000.0


def run_steps() -> list[Step]:
    steps: list[Step] = []
    for name, words in STEPS:
        memory_watch.say(words)
        time.sleep(3.0)  # time to start doing it
        begins = day_ms()
        time.sleep(STEP_SECONDS)
        steps.append(Step(name, begins, day_ms()))
        print(f"profile_session: {name} done")
    memory_watch.say("Done. Thank you. Keep the game running for ten seconds.")
    time.sleep(ROWS_EVERY_SECONDS + 2.0)
    return steps


def save_steps(steps: list[Step], file: pathlib.Path) -> None:
    with file.open("w", newline="", encoding="utf-8") as out:
        writer = csv.writer(out)
        writer.writerow(["step", "begins_ms", "ends_ms"])
        for step in steps:
            writer.writerow([step.name, f"{step.begins_ms:.0f}", f"{step.ends_ms:.0f}"])


def load_steps(file: pathlib.Path) -> list[Step]:
    with file.open(encoding="utf-8") as source:
        return [Step(r["step"], float(r["begins_ms"]), float(r["ends_ms"])) for r in csv.DictReader(source)]


def load_frames(file: pathlib.Path) -> list[dict[str, float]]:
    with file.open(encoding="utf-8") as source:
        return [{key: float(value) for key, value in row.items()} for row in csv.DictReader(source)]


def most(values: list[float], share: float = 0.95) -> float:
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(share * len(ordered)))] if ordered else 0.0


def summary(name: str, frames: list[dict[str, float]], usual: float) -> str:
    if not frames:
        return f"{name:8}  no frames"
    times = [f["frame_ms"] for f in frames]
    late = [f for f in frames if f["frame_ms"] > LATE * usual]
    mean = statistics.fmean
    graphics = [f["graphics_ms"] for f in frames if f["graphics_ms"] > 0.0]
    return (
        f"{name:8}  {len(frames):5} frames, {1000.0 / mean(times):5.1f} a second; frame {mean(times):5.2f} ms, "
        f"95 % under {most(times):5.2f}, worst {max(times):6.2f}; "
        f"late {len(late):4} ({100.0 * len(late) / len(frames):4.1f} %)"
        f"\n          processor {mean([f['processor_ms'] for f in frames]):5.2f} ms (95 % under "
        f"{most([f['processor_ms'] for f in frames]):5.2f}): drawing {mean([f['drawing_ms'] for f in frames]):5.2f}, "
        f"asking for the seat {mean([f['seat_ms'] for f in frames]):4.2f}; waiting for the headset "
        f"{mean([f['headset_ms'] for f in frames]):5.2f}, the window {mean([f['window_ms'] for f in frames]):4.2f}; "
        f"graphics card {mean(graphics) if graphics else 0.0:5.2f} ms"
        + (
            f"\n          in the late frames: processor {mean([f['processor_ms'] for f in late]):5.2f}, drawing "
            f"{mean([f['drawing_ms'] for f in late]):5.2f}, seat {mean([f['seat_ms'] for f in late]):4.2f}, "
            f"headset {mean([f['headset_ms'] for f in late]):5.2f}, window {mean([f['window_ms'] for f in late]):4.2f}"
            if late
            else ""
        )
    )


def analyze(folder: pathlib.Path) -> str:
    frames = load_frames(folder / "DirtTownVR-frames.csv")
    steps = load_steps(folder / "profile_steps.csv")
    usual = statistics.median(f["frame_ms"] for f in frames) if frames else 0.0
    lines = [f"usual frame {usual:.2f} ms; late is over {LATE * usual:.2f} ms"]
    for step in steps:
        lines.append(summary(step.name, [f for f in frames if step.begins_ms <= f["day_ms"] < step.ends_ms], usual))
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--analyze", action="store_true", help="only sum up the last session's files")
    parser.add_argument("--log", type=pathlib.Path, default=memory_watch.LOG, help="the mod's log")
    args = parser.parse_args()
    folder = args.log.parent
    if not args.analyze:
        if memory_watch.game_pid() is None:
            print("profile_session: the game is not running")
            return 1
        if "each frame's times go to" not in args.log.read_text("utf-8"):
            print("profile_session: no frame table: set debug = on in DirtTownVR.ini, then start the game")
            return 1
        memory_watch.wait_in_machine(args.log)
        save_steps(run_steps(), folder / "profile_steps.csv")
    text = analyze(folder)
    (folder / "profile_session.txt").write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
