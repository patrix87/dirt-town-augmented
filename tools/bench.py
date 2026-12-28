"""A bench of the mod's cost, part by part, that gives the same numbers from run to run: the fake game
(tests/fake_game) runs with the mod as ctest runs it, at a real headset's size, once for each choice of the smoothing,
with the mod's debug setting, which measures each part of a frame on the processor and on the graphics card
(docs/performance.md). The graphics card's clock is held still for the run (Direct3D 12's stable power state, which
needs Windows' developer mode), and nothing holds the frames back, so the graphics card works on one frame after the
other.

  python tools/bench.py                            # every choice, three runs each, at 2848 x 3168 for each eye
  python tools/bench.py --only dlaa,off --runs 1   # some of them, once
  python tools/bench.py --eye 2468x2740            # another headset's size

It never starts the game, and does not run while the game does (--anyway does): the two would share the graphics
card, the bench's numbers would be of no use and the game would stutter. The table goes to bench.md beside the fake
game (build/tests/Release) and is printed: for each part the median and what 95 of 100 frames stay under,
milliseconds, as the median of the runs; then how far the runs' medians are apart, and what the measuring itself
costs, from the fake game's frame rate with and without it.

The medians are what repeats. Other programs that draw (SteamVR's compositor, the desktop) get the graphics card for a
fraction of a millisecond now and then, in the middle of whichever part is running: that is in what 95 of 100 frames
stay under, and in the median of a whole frame, which is long; so `gpu_parts_sum_ms` is the sum of the parts' medians.
"""

import argparse
import csv
import os
import pathlib
import re
import statistics
import subprocess
import sys
from dataclasses import dataclass, field

ROOT = pathlib.Path(__file__).resolve().parent.parent
USUAL_FRAMES = 400  # the fake game's own, in which the headset is put on and the mod finds the game's functions
SKIPPED = 77  # the fake game's exit code when its pictures are not checked, as with eyes of a size by hand
NOT_PARTS = (
    "day_ms",
    "gpu_idle_ms",  # the card with nothing to do
    "headset_hz",
    "display_ms",
    "game_heading_deg",
    "shown_heading_deg",
    "seat_heading_deg",
    "lead_ms",
    "ticks",
    "ticks_begun",
)
PARTS_SUM = "gpu_parts_sum_ms"  # the sum of the medians of the graphics card's parts
GAME = "dirttown.exe"
OTHERS = ("vrcompositor.exe", GAME)  # programs that draw on the same graphics card


@dataclass(frozen=True)
class Choice:
    """One way to run the fake game: its mode, and what the environment adds to the mod's settings."""

    name: str
    mode: str
    dlss: str = ""
    settings: str = ""
    menu_open: bool = False  # the mod's settings menu open in the frames that count (the vrmenu run's)


CHOICES = (
    Choice("off", "vr"),
    Choice("off_no_mask", "vr", settings="lens_mask = off"),
    Choice("smaa", "smooth"),
    Choice("taa", "taa"),
    Choice("dlaa", "dlaa"),
    Choice("dlaa_no_mask", "dlaa", settings="lens_mask = off"),
    Choice("dlss_ultra", "dlss", dlss="ultra"),
    Choice("dlss_quality", "dlss", dlss="quality"),
    Choice("dlss_balanced", "dlss", dlss="balanced"),
    Choice("dlss_performance", "dlss", dlss="performance"),
    Choice("fsr_native", "fsr"),
    Choice("fsr_quality", "fsr", settings="smoothing = fsr_quality"),
    Choice("fsr_balanced", "fsr", settings="smoothing = fsr_balanced"),
    Choice("fsr_performance", "fsr", settings="smoothing = fsr_performance"),
    Choice("menu_open", "vrmenu", menu_open=True),
    Choice("performance_view", "vr", settings="performance_view = on"),
    Choice("steady_clock", "vr", settings="steady_game_clock = on"),
    Choice("wait_at_end", "vr", settings="wait_at_frame_end = on"),
    Choice("same_camera", "vr", settings="eye_drawing = same_camera"),
    Choice("one_run", "vr", settings="eye_drawing = one_run"),
    Choice("streamer", "vr", settings="monitor_view = streamer"),
)


@dataclass
class Run:
    """What one run of the fake game gave: each column's median and what 95 of 100 frames stay under."""

    medians: dict[str, float] = field(default_factory=dict)
    most: dict[str, float] = field(default_factory=dict)
    frame_ms: float = 0.0  # as the fake game says it, also without the mod's measuring
    stable: bool = False  # the graphics card's clock was held still
    dlss: bool = True  # DLSS ran where the choice asks for it


def most(values: list[float], share: float = 0.95) -> float:
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(share * len(ordered)))] if ordered else 0.0


def play(args: argparse.Namespace, choice: Choice, measured: bool) -> Run:
    """Runs the fake game once, as ctest does, with the bench's sizes; measured: with the mod's debug setting."""
    folder = args.build / "tests" / args.config
    mod = folder / "mod"
    environment = dict(os.environ)
    environment.update(
        {
            "SDL3_DYNAMIC_API": str(mod / "DirtTownAugmented.dll"),
            "XR_RUNTIME_JSON": str(args.build / "tests" / f"fake_headset_{args.config}.json"),
            "DTVR_FAKE_EYE": args.eye,
            "DTVR_FAKE_WINDOW": args.window,
            "DTVR_FAKE_FRAMES": str(USUAL_FRAMES + args.warmup + args.frames),
            "DTVR_FAKE_SETTINGS": choice.settings,
        }
    )
    for name, value in (
        ("DTVR_FAKE_DLSS", choice.dlss),
        ("DTVR_FAKE_STABLE", "" if args.no_stable else "1"),
        ("DTVR_FAKE_MENU_OPEN", "1" if choice.menu_open else ""),
    ):
        environment.pop(name, None)
        if value:
            environment[name] = value
    environment.pop("DTVR_FAKE_DEBUG", None)
    if measured:
        environment["DTVR_FAKE_DEBUG"] = "1"
    table = mod / "DirtTownAugmented-frames.csv"
    table.unlink(missing_ok=True)
    command = [str(folder / "dtvr_fake_game.exe"), choice.mode, str(mod / "DirtTownAugmented.log")]
    done = subprocess.run(command, cwd=folder, env=environment, capture_output=True, text=True, check=False)
    if done.returncode != SKIPPED:
        raise SystemExit(f"bench: the fake game failed for {choice.name} (exit code {done.returncode}):\n{done.stdout}")
    run = Run(stable="clock is held still" in done.stdout)
    run.dlss = choice.mode not in ("dlaa", "dlss", "fsr") or "smoothed over frames with" in done.stdout
    if took := re.search(r"the last \d+ frames took ([\d.]+) ms each, by the median", done.stdout):
        run.frame_ms = float(took.group(1))
    if measured:
        with table.open(encoding="utf-8") as source:
            rows = [{name: float(value) for name, value in row.items()} for row in csv.DictReader(source)]
        # The frames after the warm-up, and of them those in which a frame's times came back from the graphics card.
        rows = [row for row in rows[-args.frames :] if row["graphics_ms"] > 0.0]
        if not rows:
            raise SystemExit(f"bench: no frames were measured for {choice.name}")
        for name in rows[0]:
            if name not in NOT_PARTS:
                values = [row[name] for row in rows]
                run.medians[name] = statistics.median(values)
                run.most[name] = most(values)
        run.medians[PARTS_SUM] = sum(value for name, value in run.medians.items() if name.startswith("gpu_"))
        run.most[PARTS_SUM] = sum(value for name, value in run.most.items() if name.startswith("gpu_"))
    return run


def others_running() -> list[str]:
    """The programs of OTHERS that run now, by Windows' list of tasks."""
    tasks = subprocess.run(["tasklist"], capture_output=True, text=True, check=False).stdout.lower()
    return [name for name in OTHERS if name in tasks]


def table_of(title: str, names: list[str], columns: dict[str, dict[str, str]]) -> list[str]:
    """A Markdown table: a row for each name, a column for each choice."""
    lines = [f"| {title} | " + " | ".join(columns) + " |", "| --- |" + " ---: |" * len(columns)]
    for name in names:
        lines.append(f"| `{name}` | " + " | ".join(cells.get(name, "") for cells in columns.values()) + " |")
    return lines


def report(args: argparse.Namespace, runs: dict[str, list[Run]], plain: dict[str, list[Run]]) -> str:
    names = [name for name in next(iter(runs.values()))[0].medians]
    held = all(run.stable for some in runs.values() for run in some)
    lines = [
        "# Bench of the mod's parts",
        "",
        f"The fake game at {args.eye} pixels for each eye and a window of {args.window}, {args.frames} frames after "
        f"{USUAL_FRAMES + args.warmup}, {args.runs} run(s) of each choice. The graphics card's clock was "
        + ("held still." if held else "not held still: the numbers are less steady.")
        + (f" Running beside it, on the same graphics card: {', '.join(args.others)}." if args.others else "")
        + " Milliseconds a frame; `gpu_` and `graphics_ms` are the graphics card's, the others the render thread's "
        "(docs/performance.md says what each part is). `frame_ms` is the time from one frame to the next with nothing "
        "holding the game back, and `queue_ms` is how far the graphics card is behind then: neither is a cost. "
        f"`{PARTS_SUM}` is the sum of the medians of the graphics card's parts, and of what 95 of 100 stay under: "
        "another program's work on the card lengthens some frames, and with them the median of `graphics_ms`.",
        "",
        "## Median, and what 95 of 100 frames stay under",
        "",
    ]
    middle = statistics.median
    cells = {
        choice: {n: f"{middle(r.medians[n] for r in some):.3f} / {middle(r.most[n] for r in some):.3f}" for n in names}
        for choice, some in runs.items()
    }
    lines += table_of("part", names, cells)
    lines += ["", "## How far the runs' medians are apart", ""]
    apart = {
        choice: {n: f"{max(r.medians[n] for r in some) - min(r.medians[n] for r in some):.3f}" for n in names}
        for choice, some in runs.items()
    }
    lines += table_of("part", names, apart)
    lines += ["", "## What the measuring costs", ""]
    lines += [
        "The fake game's time from one frame to the next, median of the runs, with the mod's debug setting and "
        "without it:",
        "",
        "| choice | with it | without it | difference |",
        "| --- | ---: | ---: | ---: |",
    ]
    for choice, some in plain.items():
        measured = middle(run.frame_ms for run in runs[choice])
        without = middle(run.frame_ms for run in some)
        lines.append(f"| `{choice}` | {measured:.4f} | {without:.4f} | {measured - without:+.4f} |")
    missing = [choice for choice, some in runs.items() if not all(run.dlss for run in some)]
    if missing:
        lines += ["", "DLSS did not run here for " + ", ".join(missing) + ": those columns are the game's own picture."]
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=pathlib.Path, default=ROOT / "build", help="the build folder")
    parser.add_argument("--config", default="Release", help="the build's configuration")
    parser.add_argument("--eye", default="2848x3168", help="each eye's size, pixels (a Valve Index at 100 %%)")
    parser.add_argument("--window", default="3840x2160", help="the game's window, pixels")
    parser.add_argument("--frames", type=int, default=1000, help="the frames that count")
    parser.add_argument("--warmup", type=int, default=200, help="frames before them, after the fake game's own 400")
    parser.add_argument("--runs", type=int, default=3, help="runs of each choice")
    parser.add_argument("--only", default="", help="some of the choices, with commas between them")
    parser.add_argument("--no-stable", action="store_true", help="leave the graphics card's clock as it is")
    parser.add_argument("--anyway", action="store_true", help="also while the game runs")
    args = parser.parse_args()
    args.build = args.build.resolve()
    args.others = others_running()
    wanted = [name for name in args.only.split(",") if name]
    choices = [choice for choice in CHOICES if not wanted or choice.name in wanted]
    if not choices or not (args.build / "tests" / args.config / "dtvr_fake_game.exe").exists():
        print("bench: no such choice, or no fake game in the build folder (build it first)")
        return 1
    runs: dict[str, list[Run]] = {}
    plain: dict[str, list[Run]] = {}
    for choice in choices:
        if GAME in others_running() and not args.anyway:  # asked before each choice: the game may start meanwhile
            print("bench: the game is running: it would stutter, and the numbers would not be the mod's. Close it.")
            return 1
        runs[choice.name] = [play(args, choice, measured=True) for _ in range(args.runs)]
        print(f"bench: {choice.name} done", flush=True)
        if choice.name in ("off", "dlaa"):
            plain[choice.name] = [play(args, choice, measured=False) for _ in range(args.runs)]
    text = report(args, runs, plain)
    (args.build / "tests" / args.config / "bench.md").write_text(text, encoding="utf-8", newline="\n")
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
