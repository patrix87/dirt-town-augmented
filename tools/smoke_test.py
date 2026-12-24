"""Smoke test of the built mod, without the game: calls DirtTownAugmented.dll's SDL_DYNAPI_entry the way the game's SDL
does and checks the result and the log. Windows only; run by CI after the build.

  python tools/smoke_test.py build/Release/mod

Checks that the mod has the real SDL fill an SDL function table, and that it refuses (so the game runs without it)
when the game's SDL asks for an API version the real SDL does not have.

The mod writes its log beside its DLL, so the test runs a copy of the two DLLs in a temporary folder: the log of the
player's last game in the mod folder stays as it was, for the launcher's report. The copy is loaded by a child Python,
because a loaded DLL stays locked until its process exits and the folder could not be deleted.
"""

import argparse
import ctypes
import pathlib
import shutil
import subprocess
import sys
import tempfile

SDL_DYNAPI_VERSION = 2  # SDL_dynapi.c: the dynamic API version of SDL 3
TABLE_SLOTS = 1270  # the SDL functions in the game's table (SDL 3.4)
MOD_FILES = ("DirtTownAugmented.dll", "SDL3.dll")  # what the mod needs to start: itself and the real SDL beside it


def call_entry(dll: ctypes.CDLL, api_version: int) -> tuple[int, bool]:
    """SDL_DYNAPI_entry's result, and whether it filled the first slot of the table."""
    entry = dll.SDL_DYNAPI_entry
    entry.restype = ctypes.c_int32
    entry.argtypes = [ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32]
    table = (ctypes.c_void_p * TABLE_SLOTS)()
    result = entry(api_version, ctypes.cast(table, ctypes.c_void_p), ctypes.sizeof(table))
    return result, table[0] is not None


def check(folder: pathlib.Path) -> list[str]:
    """Loads the mod from folder, calls its entry point twice and returns what went wrong."""
    dll = ctypes.CDLL(str(folder / "DirtTownAugmented.dll"))
    log = folder / "DirtTownAugmented.log"
    failures = []

    result, filled = call_entry(dll, SDL_DYNAPI_VERSION)
    text = log.read_text(encoding="utf-8")
    if result != 0 or not filled or "handles the game's SDL calls" not in text:
        failures.append(f"loading: result {result}, table filled {filled}, log:\n{text}")

    result, _ = call_entry(dll, SDL_DYNAPI_VERSION + 1)
    text = log.read_text(encoding="utf-8")
    if result >= 0 or "refused the game's function table" not in text:
        failures.append(f"refusing: result {result}, log:\n{text}")
    return failures


def run_here(folder: pathlib.Path) -> int:
    """The check itself, in the process that loads the mod; the folder's log is overwritten."""
    failures = check(folder)
    for failure in failures:
        print(f"smoke_test: FAILED {failure}")
    print("smoke_test: ok" if not failures else f"smoke_test: {len(failures)} failure(s)")
    return 1 if failures else 0


def run_on_copy(folder: pathlib.Path) -> int:
    """Copies the mod to a temporary folder and runs the check there in a child Python, then deletes the folder."""
    with tempfile.TemporaryDirectory(prefix="dtvr-smoke-") as temporary:
        copy = pathlib.Path(temporary)
        for name in MOD_FILES:
            shutil.copy2(folder / name, copy / name)
        return subprocess.run([sys.executable, __file__, "--here", str(copy)], check=False).returncode


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("mod_folder", type=pathlib.Path, help="the folder of DirtTownAugmented.dll and SDL3.dll")
    parser.add_argument("--here", action="store_true", help="load the mod from mod_folder itself, not from a copy")
    arguments = parser.parse_args()
    folder = arguments.mod_folder.resolve()
    return run_here(folder) if arguments.here else run_on_copy(folder)


if __name__ == "__main__":
    sys.exit(main())
