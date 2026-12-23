"""Tests the Windows installer as a player uses it, silently, in a scratch folder. Windows only; run by CI.

  python tools/installer_test.py dist/dirt-town-augmented-setup-v0.0.0.exe --layout build/installer/layout

1. Installs it, without the desktop shortcut: every file of the release layout must be where the zip has it, with
   nothing else but the uninstaller, the Start menu shortcut there, and the program in Installed apps.
2. Runs the smoke test (tools/smoke_test.py) on the installed mod.
3. Writes what the mod and the launcher write at run time (settings, log, frame times, report, a player's
   translation), and the launcher and shortcuts of the product's name before 1.0.0, Dirt Town VR, and installs it
   again over them: what the mod and the launcher wrote must be kept as it was, the old launcher and shortcuts gone,
   the program's files as new.
4. Uninstalls it: the program's files, the shortcut and the entry in Installed apps must be gone, what the mod and the
   launcher wrote kept.
5. Installs it again, over what was kept, and uninstalls it with /REMOVESETTINGS: nothing must be left.

It refuses to run where the program is installed already, as that install's entry in Installed apps would be taken
over. It leaves nothing behind: the scratch folder, the shortcuts and the entry go, also when a step fails. An old
shortcut that is there already is left alone, and not tested.
"""

import argparse
import ctypes
import io
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time
import winreg

ROOT = pathlib.Path(__file__).resolve().parent.parent
APP_ID = re.compile(r"^AppId=\{\{([0-9A-Fa-f-]+)\}", re.M)  # installer/setup.iss
UNINSTALLER = re.compile(r"^unins\d{3}\.(exe|dat|msg)$")
CSIDL_PROGRAMS = 0x02  # the player's Start menu programs folder
CSIDL_DESKTOPDIRECTORY = 0x10  # the player's desktop
UNINSTALL_WAIT_S = 120  # the uninstaller runs a copy of itself and returns before it is done
RUN_TIME_FILES = {  # what the mod and the launcher write beside themselves, and a translation of the player's own
    "mod/DirtTownVR.ini": "first_person = off\n",
    "mod/DirtTownVR.log": "[    0.000] the last game's log\n",
    "mod/DirtTownVR-frames.csv": "frame,cpu_ms\n1,0.5\n",
    "mod/lang/xx.txt": "play = Play\n",
    "DirtTownVR-report.txt": "a report\n",
}
OLD_NAME = "Dirt Town VR"  # the product's name until 1.0.0, whose launcher and shortcuts the installer removes


def uninstall_key() -> str:
    """The program's entry in Installed apps, for the player alone (HKEY_CURRENT_USER), from setup.iss's AppId."""
    found = APP_ID.search((ROOT / "installer" / "setup.iss").read_text(encoding="utf-8"))
    if found is None:
        sys.exit("installer_test: no AppId in installer/setup.iss")
    return rf"Software\Microsoft\Windows\CurrentVersion\Uninstall\{{{found[1]}}}_is1"


def entry(key: str) -> dict[str, str] | None:
    """The values of the program's entry in Installed apps; None without one."""
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, key) as handle:
            names = ("DisplayName", "DisplayVersion", "Publisher", "InstallLocation")
            return {name: str(winreg.QueryValueEx(handle, name)[0]) for name in names}
    except OSError:
        return None


def shell_folder(csidl: int) -> pathlib.Path:
    buffer = ctypes.create_unicode_buffer(260)
    ctypes.windll.shell32.SHGetFolderPathW(None, csidl, None, 0, buffer)
    return pathlib.Path(buffer.value)


def files(folder: pathlib.Path) -> set[str]:
    return {p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()} if folder.exists() else set()


def install(setup: pathlib.Path, folder: pathlib.Path) -> None:
    command = [str(setup), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/SP-", f"/DIR={folder}"]
    subprocess.run([*command, "/MERGETASKS=!desktopicon"], check=True)


def uninstall(folder: pathlib.Path, key: str, *extra: str) -> None:
    uninstallers = sorted(folder.glob("unins*.exe"))
    if not uninstallers:
        raise RuntimeError(f"no uninstaller in {folder}")
    subprocess.run([str(uninstallers[-1]), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", *extra], check=True)
    deadline = time.monotonic() + UNINSTALL_WAIT_S
    while (entry(key) is not None or any(folder.glob("unins*.exe"))) and time.monotonic() < deadline:
        time.sleep(0.5)


class Checks:
    def __init__(self) -> None:
        self.failures: list[str] = []

    def check(self, ok: bool, what: str) -> None:
        print(f"installer_test: {'ok' if ok else 'FAILED'}: {what}")
        if not ok:
            self.failures.append(what)


def check_installed(checks: Checks, folder: pathlib.Path, layout: set[str], key: str, shortcut: pathlib.Path) -> None:
    installed = files(folder)
    extra = sorted(name for name in installed - layout if not UNINSTALLER.match(name))
    checks.check(layout <= installed, f"every file of the layout installed (missing: {sorted(layout - installed)})")
    checks.check(not extra, f"nothing else installed but the uninstaller (also: {extra})")
    values = entry(key)
    checks.check(values is not None, f"in Installed apps: {values}")
    checks.check(shortcut.exists(), f"the Start menu shortcut {shortcut}")
    desktop = shell_folder(CSIDL_DESKTOPDIRECTORY) / shortcut.name
    checks.check(not desktop.exists(), "no desktop shortcut when its box is unticked")


def write_run_time_files(folder: pathlib.Path) -> None:
    for name, text in RUN_TIME_FILES.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_bytes(text.encode("utf-8"))


def run_time_files_kept(folder: pathlib.Path) -> bool:
    return all(
        (folder / name).is_file() and (folder / name).read_text(encoding="utf-8") == text
        for name, text in RUN_TIME_FILES.items()
    )


def old_shortcuts() -> list[pathlib.Path]:
    """Where an installer of the product under its old name put its shortcuts."""
    return [shell_folder(csidl) / f"{OLD_NAME}.lnk" for csidl in (CSIDL_PROGRAMS, CSIDL_DESKTOPDIRECTORY)]


def write_old_files(folder: pathlib.Path) -> list[pathlib.Path]:
    """The old launcher in the folder, and the old shortcuts where the player has none: what was written."""
    written = [folder / f"{OLD_NAME}.exe"]
    written += [shortcut for shortcut in old_shortcuts() if not shortcut.exists()]
    for path in written:
        path.write_bytes(b"an old file")
    return written


def run(setup: pathlib.Path, layout: set[str], folder: pathlib.Path, key: str, old: list[pathlib.Path]) -> list[str]:
    checks = Checks()
    install(setup, folder)
    values = entry(key) or {}
    shortcut = shell_folder(CSIDL_PROGRAMS) / f"{values.get('DisplayName', '?')}.lnk"
    check_installed(checks, folder, layout, key, shortcut)
    smoke = subprocess.run([sys.executable, str(ROOT / "tools" / "smoke_test.py"), str(folder / "mod")])
    checks.check(smoke.returncode == 0, "the smoke test on the installed mod")

    write_run_time_files(folder)
    old += write_old_files(folder)
    install(setup, folder)
    checks.check(run_time_files_kept(folder), "installed over: what the mod and the launcher wrote is kept")
    left_over = [str(path) for path in old if path.exists()]
    checks.check(not left_over, f"installed over: the old launcher and shortcuts are gone (left: {left_over})")
    check_installed(checks, folder, layout | set(RUN_TIME_FILES), key, shortcut)

    uninstall(folder, key)
    left = files(folder)
    checks.check(left == set(RUN_TIME_FILES), f"uninstalled: only what the mod and the launcher wrote is left ({left})")
    checks.check(run_time_files_kept(folder), "uninstalled: what the mod and the launcher wrote is as it was")
    checks.check(entry(key) is None and not shortcut.exists(), "uninstalled: not in Installed apps, no shortcut")

    install(setup, folder)
    checks.check(run_time_files_kept(folder), "installed again: the settings kept are there")
    uninstall(folder, key, "/REMOVESETTINGS")
    checks.check(not folder.exists(), "uninstalled with /REMOVESETTINGS: the folder is gone")
    checks.check(entry(key) is None and not shortcut.exists(), "uninstalled again: not in Installed apps, no shortcut")
    return checks.failures


def main() -> int:
    if isinstance(sys.stdout, io.TextIOWrapper):  # each line as it comes, in order with the smoke test's
        sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("setup", type=pathlib.Path, help="the installer, dirt-town-augmented-setup-vX.Y.Z.exe")
    parser.add_argument("--layout", type=pathlib.Path, required=True, help="the release layout it was built from")
    args = parser.parse_args()
    key = uninstall_key()
    if entry(key) is not None:
        print(f"installer_test: the program is installed on this PC already ({entry(key)}): not tested")
        return 1
    layout = files(args.layout)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="dtvr-installer-test-"))
    folder = scratch / "installed"
    old: list[pathlib.Path] = []
    try:
        failures = run(args.setup.resolve(), layout, folder, key, old)
    finally:
        if entry(key) is not None and folder.exists():
            uninstall(folder, key, "/REMOVESETTINGS")
        for path in old:
            path.unlink(missing_ok=True)
        shutil.rmtree(scratch, ignore_errors=True)
    print("installer_test: ok" if not failures else f"installer_test: {len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
