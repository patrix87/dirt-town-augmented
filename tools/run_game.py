"""Starts Dirt Town with the mod from a build folder, for development and testing (players use the launcher).

  python tools/run_game.py [--mod build/Release/mod] [--game "C:/.../steamapps/common/Dirt Town"]

Steam must be running. The game is started with SDL3_DYNAMIC_API naming the mod, and with the Steam app id set as Steam
does, so it stays in this process (with the mod) instead of restarting through Steam. The mod writes
DirtTownAugmented.log in its folder.
"""

import argparse
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
STEAM_APP_ID = "5275590"  # Dirt Town (steamapps/appmanifest_5275590.acf)
DEFAULT_GAME = pathlib.Path(r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument(
        "--mod", type=pathlib.Path, default=ROOT / "build/Release/mod", help="folder of DirtTownAugmented.dll"
    )
    parser.add_argument("--game", type=pathlib.Path, default=DEFAULT_GAME, help="folder of dirttown.exe")
    args = parser.parse_args()
    dll = args.mod.resolve() / "DirtTownAugmented.dll"
    exe = args.game / "dirttown.exe"
    for path in (dll, exe):
        if not path.is_file():
            print(f"run_game: {path} not found", file=sys.stderr)
            return 1
    env = dict(os.environ, SDL3_DYNAMIC_API=str(dll), SteamAppId=STEAM_APP_ID, SteamGameId=STEAM_APP_ID)
    subprocess.Popen([str(exe)], cwd=args.game, env=env)
    print(f"run_game: started {exe} with {dll}; log: {dll.parent / 'DirtTownAugmented.log'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
