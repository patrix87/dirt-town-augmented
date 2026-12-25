"""Tests the Windows installer as a player uses it, silently, in a scratch folder. Windows only; run by CI.

  python tools/installer_test.py dist/dirt-town-augmented-setup-v0.0.0.exe --layout build/installer/layout

It also builds an older version to update from: the same layout with program files the newer one no longer ships (a
library, a licence, a language), with Inno Setup and the build's generated/dtvr_product.iss (--build, --iscc; as
tools/build_installer.py finds them).

1. Installs the older version, then writes what the mod and the launcher write at run time (settings, the last
   VR session's measurements, log, frame times, report, a player's own translation).
2. Updates it: installs the newer one over it, with the desktop shortcut. Every file of the newer layout must be where
   the zip has it, with nothing else but the uninstaller and the run-time files, which are kept as they were: the
   older version's dropped files are gone. The shortcuts and the entry in Installed apps are there; the smoke test
   (tools/smoke_test.py) runs on the installed mod.
3. Uninstalls it: only the run-time files are left; no shortcut in the Start menu or on the desktop, no entry in
   Installed apps.
4. Installs it again, over what was kept, and uninstalls it with /REMOVESETTINGS: the folder is gone.
5. Installs it into an empty folder and uninstalls it: with no run-time files, the folder is gone too.

It refuses to run where the program is installed already, as that install's entry in Installed apps would be taken
over. It leaves nothing behind: the scratch folder, the shortcuts and the entry go, also when a step fails.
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

import build_installer

ROOT = pathlib.Path(__file__).resolve().parent.parent
APP_ID = re.compile(r"^AppId=\{\{([0-9A-Fa-f-]+)\}", re.M)  # installer/setup.iss
UNINSTALLER = re.compile(r"^unins\d{3}\.(exe|dat|msg)$")
CSIDL_PROGRAMS = 0x02  # the player's Start menu programs folder
CSIDL_DESKTOPDIRECTORY = 0x10  # the player's desktop
UNINSTALL_WAIT_S = 120  # the uninstaller runs a copy of itself and returns before it is done
FOLDER_WAIT_S = 30  # then for the folder to go
RUN_TIME_FILES = {  # what the mod and the launcher write beside themselves, and a translation of the player's own
    "mod/DirtTownAugmented.ini": "first_person = off\n",
    "mod/DirtTownAugmented-performance.txt": "version = 1\n",
    "mod/DirtTownAugmented.log": "[    0.000] the last game's log\n",
    "mod/DirtTownAugmented-frames.csv": "frame,cpu_ms\n1,0.5\n",
    "mod/lang/xx.txt": "play = Play\n",
    "DirtTownAugmented-report.txt": "a report\n",
}
DROPPED_FILES = {  # program files of the older version that the newer one no longer ships
    "mod/dropped_library.dll": b"an older version's library",
    "mod/lang/zz.txt": b"play = Play\n",
    "licenses/Dropped-LICENSE.txt": b"an older version's licence",
}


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


def install(setup: pathlib.Path, folder: pathlib.Path, desktop: bool = False) -> None:
    command = [str(setup), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/SP-", f"/DIR={folder}"]
    subprocess.run([*command, f"/MERGETASKS={'' if desktop else '!'}desktopicon"], check=True)


def uninstall(folder: pathlib.Path, key: str, *extra: str) -> None:
    uninstallers = sorted(folder.glob("unins*.exe"))
    if not uninstallers:
        raise RuntimeError(f"no uninstaller in {folder}")
    subprocess.run([str(uninstallers[-1]), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", *extra], check=True)
    deadline = time.monotonic() + UNINSTALL_WAIT_S
    while (entry(key) is not None or any(folder.glob("unins*.exe"))) and time.monotonic() < deadline:
        time.sleep(0.5)


def is_gone(folder: pathlib.Path) -> bool:
    """Whether the folder goes: the uninstaller removes it last, a moment after its own files and its entry."""
    deadline = time.monotonic() + FOLDER_WAIT_S
    while folder.exists() and time.monotonic() < deadline:
        time.sleep(0.5)
    return not folder.exists()


class Checks:
    def __init__(self) -> None:
        self.failures: list[str] = []

    def check(self, ok: bool, what: str) -> None:
        print(f"installer_test: {'ok' if ok else 'FAILED'}: {what}")
        if not ok:
            self.failures.append(what)


def shortcuts(name: str) -> list[pathlib.Path]:
    """The program's shortcuts: in the Start menu, and on the desktop."""
    return [shell_folder(csidl) / f"{name}.lnk" for csidl in (CSIDL_PROGRAMS, CSIDL_DESKTOPDIRECTORY)]


def check_installed(
    checks: Checks, folder: pathlib.Path, expected: set[str], key: str, links: list[pathlib.Path]
) -> None:
    installed = files(folder)
    extra = sorted(name for name in installed - expected if not UNINSTALLER.match(name))
    checks.check(expected <= installed, f"every file of the layout installed (missing: {sorted(expected - installed)})")
    checks.check(not extra, f"nothing else installed but the uninstaller (also: {extra})")
    checks.check(entry(key) is not None, f"in Installed apps: {entry(key)}")
    checks.check(all(link.exists() for link in links), f"the shortcuts in the Start menu and on the desktop {links}")


def check_gone(checks: Checks, key: str, links: list[pathlib.Path], what: str) -> None:
    left = [str(link) for link in links if link.exists()]
    checks.check(entry(key) is None and not left, f"{what}: not in Installed apps, no shortcut ({left})")


def write_run_time_files(folder: pathlib.Path) -> None:
    for name, text in RUN_TIME_FILES.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_bytes(text.encode("utf-8"))


def run_time_files_kept(folder: pathlib.Path) -> bool:
    return all(
        (folder / name).is_file() and (folder / name).read_text(encoding="utf-8") == text
        for name, text in RUN_TIME_FILES.items()
    )


def build_older(args: argparse.Namespace, layout: pathlib.Path, scratch: pathlib.Path) -> pathlib.Path:
    """An older version's installer: the same layout with the files the newer one no longer ships."""
    older = scratch / "older-layout"
    shutil.copytree(layout, older)
    for name, content in DROPPED_FILES.items():
        (older / name).write_bytes(content)
    iscc = build_installer.find_iscc(args.iscc)
    product = (args.build / "generated" / "dtvr_product.iss").resolve()
    if iscc is None or not product.is_file():
        raise RuntimeError(f"Inno Setup ({iscc}) or {product} not found: give --iscc and --build")
    if not build_installer.compile_installer(iscc, product, older, scratch / "older-setup"):
        raise RuntimeError("Inno Setup could not build the older version")
    return next((scratch / "older-setup").glob("*-setup-v*.exe"))


def run(setup: pathlib.Path, older: pathlib.Path, layout: set[str], folder: pathlib.Path, key: str) -> list[str]:
    checks = Checks()
    install(older, folder)
    links = shortcuts((entry(key) or {}).get("DisplayName", "?"))
    checks.check(set(DROPPED_FILES) <= files(folder), "the older version installed, with the files it alone ships")
    write_run_time_files(folder)

    install(setup, folder, desktop=True)
    check_installed(checks, folder, layout | set(RUN_TIME_FILES), key, links)
    checks.check(run_time_files_kept(folder), "updated: what the mod and the launcher wrote is kept")
    dropped = sorted(set(DROPPED_FILES) & files(folder))
    checks.check(not dropped, f"updated: the older version's files the newer one dropped are gone ({dropped})")
    smoke = subprocess.run([sys.executable, str(ROOT / "tools" / "smoke_test.py"), str(folder / "mod")])
    checks.check(smoke.returncode == 0, "the smoke test on the installed mod")

    uninstall(folder, key)
    left = files(folder)
    checks.check(left == set(RUN_TIME_FILES), f"uninstalled: only what the mod and the launcher wrote is left ({left})")
    checks.check(run_time_files_kept(folder), "uninstalled: what the mod and the launcher wrote is as it was")
    check_gone(checks, key, links, "uninstalled")

    install(setup, folder)
    checks.check(run_time_files_kept(folder), "installed again: the settings kept are there")
    uninstall(folder, key, "/REMOVESETTINGS")
    checks.check(is_gone(folder), "uninstalled with /REMOVESETTINGS: the folder is gone")
    check_gone(checks, key, links, "uninstalled with /REMOVESETTINGS")

    install(setup, folder)
    uninstall(folder, key)
    checks.check(is_gone(folder), "installed and uninstalled with no run-time files: the folder is gone")
    check_gone(checks, key, links, "uninstalled again")
    return checks.failures


def main() -> int:
    if isinstance(sys.stdout, io.TextIOWrapper):  # each line as it comes, in order with the smoke test's
        sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("setup", type=pathlib.Path, help="the installer, dirt-town-augmented-setup-vX.Y.Z.exe")
    parser.add_argument("--layout", type=pathlib.Path, required=True, help="the release layout it was built from")
    parser.add_argument("--build", type=pathlib.Path, default=ROOT / "build", help="the build folder it came from")
    parser.add_argument("--iscc", type=pathlib.Path, help="Inno Setup's ISCC.exe, if it is not found by itself")
    args = parser.parse_args()
    key = uninstall_key()
    if entry(key) is not None:
        print(f"installer_test: the program is installed on this PC already ({entry(key)}): not tested")
        return 1
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="dtvr-installer-test-"))
    folder = scratch / "installed"
    try:
        older = build_older(args, args.layout.resolve(), scratch)
        failures = run(args.setup.resolve(), older, files(args.layout), folder, key)
    finally:
        if entry(key) is not None and folder.exists():
            uninstall(folder, key, "/REMOVESETTINGS")
        shutil.rmtree(scratch, ignore_errors=True)
    print("installer_test: ok" if not failures else f"installer_test: {len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
