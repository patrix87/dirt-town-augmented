"""Claude Code hook (PostToolUse on Edit / Write, see .claude/settings.json): formats the file an agent just changed,
C++ with clang-format and Python with ruff, so its edits always follow the project's formatting. Reads the hook's JSON
from stdin; never blocks the edit."""

import json
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
MISSING = "format_edited: {} not found (python -m pip install -r tools/requirements-lint.txt)"


def format_cpp(path: pathlib.Path) -> None:
    clang_format = shutil.which("clang-format") or r"C:\Program Files\LLVM\bin\clang-format.exe"
    if not pathlib.Path(clang_format).exists() and not shutil.which("clang-format"):
        print(MISSING.format("clang-format"), file=sys.stderr)
        return
    subprocess.run([clang_format, "-i", "--style=file", str(path)], cwd=ROOT)


def format_python(path: pathlib.Path) -> None:
    result = subprocess.run([sys.executable, "-m", "ruff", "format", "--quiet", str(path)], cwd=ROOT)
    if result.returncode != 0:
        print(MISSING.format("ruff"), file=sys.stderr)


def main() -> int:
    try:
        event = json.load(sys.stdin)
    except ValueError:
        return 0
    edited = (event.get("tool_input") or {}).get("file_path")
    if not edited:
        return 0
    path = pathlib.Path(edited).resolve()
    if not path.exists() or ROOT not in path.parents:
        return 0
    if path.suffix in {".cpp", ".h"}:
        format_cpp(path)
    elif path.suffix == ".py":
        format_python(path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
