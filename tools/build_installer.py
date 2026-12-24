"""Builds the Windows installer, dirt-town-augmented-setup-vX.Y.Z.exe, with Inno Setup 6 from the release layout.

  python tools/build_installer.py                                        from build/, into dist/
  python tools/build_installer.py --build build-alt --output dist
  python tools/build_installer.py --layout dist/dirt-town-augmented      from a layout cmake --install made already (CI)

The installer's script is installer/setup.iss. It takes the release layout, what cmake --install gives (the one
install definition, in CMakeLists.txt): without --layout it is installed afresh from the build into
<build>/installer/layout. The product's name, version, publisher and address come from the build's
generated/dtvr_product.iss, which CMake writes when it configures. Inno Setup's compiler, ISCC.exe, is found on PATH,
where Inno Setup's own installer puts it (for the user or for everyone), or given with --iscc. Windows only.
"""

import argparse
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "installer" / "setup.iss"
INNO_FOLDER = "Inno Setup 6"


def iscc_candidates() -> list[pathlib.Path]:
    """Where Inno Setup 6's installer puts its compiler: for the user alone, or for everyone."""
    bases = [os.environ.get(name) for name in ("LOCALAPPDATA", "ProgramFiles(x86)", "ProgramFiles")]
    folders = [
        pathlib.Path(base, "Programs", INNO_FOLDER) if i == 0 else pathlib.Path(base, INNO_FOLDER)
        for i, base in enumerate(bases)
        if base
    ]
    return [folder / "ISCC.exe" for folder in folders]


def find_iscc(given: pathlib.Path | None) -> pathlib.Path | None:
    if given is not None:
        return given if given.is_file() else None
    on_path = shutil.which("ISCC")
    if on_path:
        return pathlib.Path(on_path)
    return next((candidate for candidate in iscc_candidates() if candidate.is_file()), None)


def install_layout(build: pathlib.Path, config: str) -> pathlib.Path | None:
    """The release layout, installed afresh from the build into <build>/installer/layout."""
    layout = build / "installer" / "layout"
    shutil.rmtree(layout, ignore_errors=True)
    command = ["cmake", "--install", str(build), "--config", config, "--prefix", str(layout)]
    if subprocess.run(command, cwd=ROOT, stdout=subprocess.DEVNULL).returncode != 0:
        return None
    return layout


def compile_installer(iscc: pathlib.Path, product: pathlib.Path, layout: pathlib.Path, output: pathlib.Path) -> bool:
    """Has Inno Setup build installer/setup.iss from that layout into output; tools/installer_test.py uses it too."""
    output.mkdir(parents=True, exist_ok=True)
    command = [str(iscc), "/Q", f"/J{product}", f"/DLayout={layout}", f"/O{output.resolve()}", str(SCRIPT)]
    return subprocess.run(command, cwd=ROOT).returncode == 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=pathlib.Path, default=ROOT / "build", help="the build folder (build)")
    parser.add_argument("--config", default="Release", help="the build's configuration (Release)")
    parser.add_argument("--layout", type=pathlib.Path, help="a release layout cmake --install made already")
    parser.add_argument("--output", type=pathlib.Path, default=ROOT / "dist", help="where the installer goes (dist)")
    parser.add_argument("--iscc", type=pathlib.Path, help="Inno Setup's ISCC.exe, if it is not found by itself")
    args = parser.parse_args()

    product = (args.build / "generated" / "dtvr_product.iss").resolve()
    if not product.is_file():
        print(f"build_installer: {product} not found: configure the build first (CONTRIBUTING.md)", file=sys.stderr)
        return 1
    iscc = find_iscc(args.iscc)
    if iscc is None:
        print("build_installer: Inno Setup 6 not found: winget install --id JRSoftware.InnoSetup -e", file=sys.stderr)
        return 1
    layout = args.layout.resolve() if args.layout else install_layout(args.build.resolve(), args.config)
    if layout is None or not layout.is_dir():
        print(f"build_installer: no release layout in {layout}: build the {args.config} build first", file=sys.stderr)
        return 1
    if not compile_installer(iscc, product, layout, args.output):
        print("build_installer: Inno Setup failed (its message is above)", file=sys.stderr)
        return 1
    built = max(args.output.glob("*-setup-v*.exe"), key=lambda path: path.stat().st_mtime)
    print(f"build_installer: {built}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
