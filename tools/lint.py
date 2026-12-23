"""Lint and validate the project. Exit code 1 when anything fails; any finding fails (the repository has no lint debt).

  python tools/lint.py         repository checks, formatting, Markdown, Python, CI workflows, clang-tidy
  python tools/lint.py --fix   format every C++ and Python file first
  python tools/lint.py --only checks,format,docs,python,ci,tidy

  checks  tools/check_repo.py: CMake source lists, file headers, documentation drift, text hygiene.
  format  clang-format (.clang-format) on every C++ file in src and tests, ruff format on the Python: any difference
          fails.
  python  ruff check (lint rules, likely bugs, unused code) and pyright (types), set up in pyproject.toml, and the
          unit tests of the tools (tools/test_*.py).
  ci      actionlint on the GitHub Actions workflows in .github/workflows.
  docs    pymarkdown (.pymarkdown.json) on every Markdown file.
  tidy    clang-tidy (.clang-tidy) on every source file, through the compile commands of a Ninja build in build-lint/
          (configured on the first run, whenever a source file is missing from it and whenever CMakeLists.txt changed;
          needs Visual Studio on Windows).

Tools: python -m pip install -r tools/requirements-lint.txt
"""

import argparse
import concurrent.futures
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import sysconfig
from typing import NoReturn

ROOT = pathlib.Path(__file__).resolve().parent.parent
LINT_BUILD = ROOT / "build-lint"
LLVM_DIRS = [r"C:\Program Files\LLVM\bin"]  # an LLVM installed on its own, for clang-format and clang-tidy
CPP_SUFFIXES = {".cpp", ".h"}
sys.path.insert(0, str(ROOT / "tools"))
import check_repo  # noqa: E402  (tools/ is not a package)

# GitHub keeps at most 10 error annotations per step; the full list is in the log.
MAX_ANNOTATIONS = 10
FINDING = re.compile(r"^(.+?):(\d+):(\d+): (?:warning|error): (.+?) \[([\w\-.,]+)\]$", re.M)
problems = []


def problem(msg):
    """Report one lint failure: printed now, and repeated as an annotation at the end in GitHub Actions."""
    print("  " + msg)
    problems.append(msg)


def annotate():
    """In GitHub Actions, repeat the problems as error annotations: they show on the run page and on pull requests, and
    the checks API serves them without the sign-in the logs need."""
    if os.environ.get("GITHUB_ACTIONS") != "true":
        return
    shown = problems[:MAX_ANNOTATIONS]
    if len(problems) > len(shown):
        shown[-1] = f"{len(problems) - len(shown) + 1} more problem(s): see the log of the lint step"
    for msg in shown:
        text = msg.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")
        print(f"::error title=lint::{text}")


def fatal(msg: str) -> NoReturn:
    problems.append(msg)
    annotate()
    sys.exit(msg)


def tool(name: str) -> str:
    """A command-line tool of tools/requirements-lint.txt: on PATH, else in the Python scripts folders (pip --user puts
    them in one that is often not on PATH), else, for clang-format and clang-tidy, in LLVM's own folder."""
    found = shutil.which(name)
    if found:
        return found
    for folder in (sysconfig.get_path("scripts"), sysconfig.get_path("scripts", f"{os.name}_user"), *LLVM_DIRS):
        found = shutil.which(name, path=folder)
        if found:
            return found
    fatal(f"lint: {name} not found: python -m pip install -r tools/requirements-lint.txt")


def cpp_files():
    return [
        p
        for p in check_repo.repo_files()
        if p.suffix in CPP_SUFFIXES and check_repo.rel(p).startswith(("src/", "tests/"))
    ]


def run_checks():
    print("== repo checks")
    ok = check_repo.main() == 0
    problems.extend(check_repo.errors)
    return ok


def run_format(fix):
    print("== clang-format")
    files = [str(p) for p in cpp_files()]
    clang_format = tool("clang-format")
    if fix:
        subprocess.run([clang_format, "-i", "--style=file", *files], cwd=ROOT, check=True)
    result = subprocess.run(
        [clang_format, "--dry-run", "--Werror", "--style=file", *files], cwd=ROOT, capture_output=True, text=True
    )
    bad = sorted(
        {check_repo.rel(pathlib.Path(m).resolve()) for m in re.findall(r"^(.+?):\d+:\d+: error:", result.stderr, re.M)}
    )
    for path in bad:
        problem(f"{path}: not formatted")
    if fix:
        subprocess.run([sys.executable, "-m", "ruff", "format", "--quiet"], cwd=ROOT, check=True)
    ruff = subprocess.run(
        [sys.executable, "-m", "ruff", "format", "--check", "--quiet"], cwd=ROOT, capture_output=True, text=True
    )
    for line in (ruff.stdout + ruff.stderr).splitlines():
        problem(line)
    ok = not bad and ruff.returncode == 0
    print("formatting ok" if ok else "  (python tools/lint.py --fix formats them)")
    return ok


def run_python():
    print("== ruff, pyright, Python unit tests")
    ok = True
    for name, command in (
        ("ruff", ["ruff", "check", "--output-format", "concise", "--quiet"]),
        # The packages the lint itself runs with, not those of whichever Python is first on the PATH.
        ("pyright", ["pyright", "--pythonpath", sys.executable]),
        ("unittest", ["unittest", "discover", "--start-directory", "tools", "--pattern", "test_*.py", "--quiet"]),
    ):
        result = subprocess.run([sys.executable, "-m", *command], cwd=ROOT, capture_output=True, text=True)
        if f"No module named {name}" in result.stderr:
            fatal(f"lint: {name} not found: python -m pip install -r tools/requirements-lint.txt")
        if result.returncode != 0:
            ok = False
            for line in (result.stdout + result.stderr).splitlines():
                if line.strip():
                    problem(line.strip())
    print("python ok" if ok else "  (the rules are in pyproject.toml)")
    return ok


def run_docs():
    print("== pymarkdown")
    docs = [str(p) for p in check_repo.repo_files() if p.suffix == ".md"]
    result = subprocess.run(
        [sys.executable, "-m", "pymarkdown", "--config", ".pymarkdown.json", "scan", *docs],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    if "No module named pymarkdown" in result.stderr:
        fatal("lint: pymarkdown not found: python -m pip install -r tools/requirements-lint.txt")
    for line in (result.stdout + result.stderr).splitlines():
        line = line.replace(str(ROOT) + "\\", "").replace(str(ROOT) + "/", "")
        if result.returncode != 0:
            problem(line)
    print("markdown ok" if result.returncode == 0 else "  (the rules are in .pymarkdown.json)")
    return result.returncode == 0


def run_workflows():
    print("== actionlint")
    result = subprocess.run([tool("actionlint"), "-oneline"], cwd=ROOT, capture_output=True, text=True)
    for line in (result.stdout + result.stderr).splitlines():
        problem(line)
    print("workflows ok" if result.returncode == 0 else "  (see https://github.com/rhysd/actionlint)")
    return result.returncode == 0


def vcvars():
    vswhere = (
        pathlib.Path(os.environ.get("PROGRAMFILES(X86)", r"C:\Program Files (x86)"))
        / "Microsoft Visual Studio/Installer/vswhere.exe"
    )
    install = subprocess.check_output(
        [str(vswhere), "-latest", "-products", "*", "-property", "installationPath"], text=True
    ).strip()
    return pathlib.Path(install) / "VC/Auxiliary/Build/vcvars64.bat"


def configure_lint_build():
    """Configure build-lint, again whenever a source file is missing from its compile commands, or CMakeLists.txt
    changed since: CMake globs tests/*.cpp and writes the generated headers at configure time, so a new file would
    otherwise never be linted here, and a new definition never seen (CI configures from scratch and would)."""
    database = LINT_BUILD / "compile_commands.json"
    sources = {p.resolve() for p in cpp_files() if p.suffix == ".cpp"}
    generated = [LINT_BUILD / "generated" / name for name in ("dtvr_version.h", "dtvr_english.h")]  # by CMake
    cmake_lists = ROOT / "CMakeLists.txt"
    if (
        database.exists()
        and all(p.exists() for p in generated)
        and cmake_lists.stat().st_mtime <= database.stat().st_mtime
    ):
        compiled = {pathlib.Path(e["file"]).resolve() for e in json.loads(database.read_text(encoding="utf-8"))}
        if sources <= compiled:
            return database
    print("configuring build-lint (Ninja, compile commands for clang-tidy)...")
    args = f'-S "{ROOT}" -B "{LINT_BUILD}" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON'
    if os.name != "nt" or shutil.which("cl"):
        result = subprocess.run(f"cmake {args}", shell=True, cwd=ROOT, capture_output=True, text=True)
    else:
        # One string, not a list: subprocess would escape the inner quotes as \" for the C runtime, which cmd does not
        # understand. /s makes cmd drop only the outer pair of quotes.
        command = f'call "{vcvars()}" >nul && cmake {args}'
        result = subprocess.run(f'cmd /d /s /c "{command}"', cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0 or not database.exists():
        print(result.stdout[-3000:], result.stderr[-3000:])
        fatal("lint: configuring build-lint failed")
    database.touch()  # CMake leaves a file that has not changed as it was: this configure saw CMakeLists.txt as it is
    return database


def run_tidy(jobs):
    print("== clang-tidy")
    configure_lint_build()  # compile commands for every source file, in build-lint
    clang_tidy = tool("clang-tidy")
    # The repository's own .cpp files, not the compile commands' list: that can still name a deleted file, which
    # clang-tidy would fail on without a finding. configure_lint_build made sure every one of them is compiled there.
    units = sorted(p.resolve() for p in cpp_files() if p.suffix == ".cpp")

    def one(unit):
        result = subprocess.run(
            [clang_tidy, "-p", str(LINT_BUILD), "--quiet", str(unit)],
            cwd=ROOT,
            capture_output=True,
            text=True,
            errors="replace",
        )
        return unit, result.returncode, result.stdout + result.stderr

    findings = {}
    failed = False
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for unit, returncode, out in pool.map(one, units):
            if returncode != 0 and not FINDING.search(out):  # clang-tidy itself failed: never a silent pass
                problem(f"{check_repo.rel(unit)}: clang-tidy failed (exit {returncode}): {out.strip()[-500:]}")
                failed = True
            for match in FINDING.finditer(out):
                path = pathlib.Path(match.group(1)).resolve()
                if "_deps" in path.parts or ROOT not in path.parents:
                    continue
                key = (check_repo.rel(path), int(match.group(2)), int(match.group(3)), match.group(5))
                findings[key] = match.group(4)
    for (path, line, column, checks), msg in sorted(findings.items()):
        problem(f"{path}:{line}:{column}: {msg} [{checks}]")
    print(f"{len(units)} files checked, {len(findings)} finding(s)")
    return not findings and not failed


def main():
    if isinstance(sys.stdout, io.TextIOWrapper):  # print each step as it runs, also when piped (CI)
        sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--fix", action="store_true", help="format every C++ and Python file first")
    parser.add_argument(
        "--only", default="checks,format,docs,python,ci,tidy", help="checks, format, docs, python, ci, tidy"
    )
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    args = parser.parse_args()
    steps = set(args.only.split(","))
    ok = True
    if "format" in steps:
        ok &= run_format(args.fix)
    if "docs" in steps:
        ok &= run_docs()
    if "checks" in steps:
        ok &= run_checks()
    if "python" in steps:
        ok &= run_python()
    if "ci" in steps:
        ok &= run_workflows()
    if "tidy" in steps:
        ok &= run_tidy(args.jobs)
    annotate()
    print("lint: ok" if ok else "lint: FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
