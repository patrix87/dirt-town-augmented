"""Smoke test of the built mod, without the game: calls DirtTownVR.dll's SDL_DYNAPI_entry the way the game's SDL does
and checks the result and the log. Windows only; run by CI after the build.

  python tools/smoke_test.py build/Release/mod

Checks that the mod has the real SDL fill an SDL function table, and that it refuses (so the game runs without it)
when the game's SDL asks for an API version the real SDL does not have.
"""

import argparse
import ctypes
import pathlib
import sys

SDL_DYNAPI_VERSION = 2  # SDL_dynapi.c: the dynamic API version of SDL 3
TABLE_SLOTS = 16  # a short function table: SDL fills the first slots of the game's table


def call_entry(dll: ctypes.CDLL, api_version: int) -> tuple[int, bool]:
    """SDL_DYNAPI_entry's result, and whether it filled the first slot of the table."""
    entry = dll.SDL_DYNAPI_entry
    entry.restype = ctypes.c_int32
    entry.argtypes = [ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32]
    table = (ctypes.c_void_p * TABLE_SLOTS)()
    result = entry(api_version, ctypes.cast(table, ctypes.c_void_p), ctypes.sizeof(table))
    return result, table[0] is not None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("mod_folder", type=pathlib.Path, help="the folder of DirtTownVR.dll and SDL3.dll")
    folder = parser.parse_args().mod_folder.resolve()
    dll = ctypes.CDLL(str(folder / "DirtTownVR.dll"))
    log = folder / "DirtTownVR.log"
    failures = []

    result, filled = call_entry(dll, SDL_DYNAPI_VERSION)
    text = log.read_text(encoding="utf-8")
    if result != 0 or not filled or "handles the game's SDL calls" not in text:
        failures.append(f"loading: result {result}, table filled {filled}, log:\n{text}")

    result, _ = call_entry(dll, SDL_DYNAPI_VERSION + 1)
    text = log.read_text(encoding="utf-8")
    if result >= 0 or "refused the game's function table" not in text:
        failures.append(f"refusing: result {result}, log:\n{text}")

    for failure in failures:
        print(f"smoke_test: FAILED {failure}")
    print("smoke_test: ok" if not failures else f"smoke_test: {len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
