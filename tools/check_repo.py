"""Repository checks the compiler and clang-tidy cannot do: CMake source lists, file headers, documentation drift,
complete translations and text hygiene. Run from anywhere: python tools/check_repo.py. Exit code 1 when a check fails.
"""

import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCE_SUFFIXES = {".cpp", ".h", ".asm"}
TEXT_SUFFIXES = SOURCE_SUFFIXES | {".py", ".yml", ".json", ".md", ".toml", ".txt", ".iss"}
TEXT_NAMES = {
    "CMakeLists.txt",
    ".clang-format",
    ".clang-tidy",
    ".gitignore",
    ".gitattributes",
    ".editorconfig",
    "LICENSE",
    "pre-commit",
}
DOCS_WITH_PATHS = (
    "AGENTS.md",
    "CONTRIBUTING.md",
    "README.md",
    "docs/architecture.md",
    "docs/performance.md",
    "docs/product.md",
    "docs/upstream.md",
)
LANGUAGES = ROOT / "lang"  # the launcher's text, one file per language; en.txt is the model
PLACEHOLDER = re.compile(r"\{[a-z_]+\}")  # words the launcher fills in, such as {key}
# An inline code span that names a repository path.
REPO_PATH = re.compile(r"^(src|tools|tests|docs|installer|\.github)/")
LINK_TARGET = re.compile(r"\]\(([^)\s]+)\)")  # a Markdown link's or picture's target, such as docs/images/x.png

errors = []


def fail(path, msg):
    errors.append(f"{path}: {msg}")


def repo_files():
    command = ["git", "ls-files", "--cached", "--others", "--exclude-standard"]
    out = subprocess.check_output(command, cwd=ROOT, text=True)
    return sorted({ROOT / f for f in out.splitlines() if f and (ROOT / f).is_file()})


def rel(path):
    return path.relative_to(ROOT).as_posix()


def is_source(path):
    return path.suffix in SOURCE_SUFFIXES and rel(path).startswith("src/")


def check_text(files):
    """UTF-8, LF line endings, no tabs, no trailing spaces (except Markdown line breaks), a final newline."""
    for path in files:
        if path.suffix not in TEXT_SUFFIXES and path.name not in TEXT_NAMES:
            continue
        data = path.read_bytes()
        try:
            data.decode("utf-8")
        except UnicodeDecodeError:
            fail(rel(path), "not UTF-8")
            continue
        if b"\r" in data:
            fail(rel(path), "CRLF line endings (use LF)")
        if data and not data.endswith(b"\n"):
            fail(rel(path), "no newline at the end of the file")
        for number, line in enumerate(data.split(b"\n"), 1):
            if b"\t" in line:
                fail(f"{rel(path)}:{number}", "tab character (indent with spaces)")
            if path.suffix != ".md" and line != line.rstrip():
                fail(f"{rel(path)}:{number}", "trailing whitespace")


def check_headers(files):
    """Every source file in src starts with '// <file name> - <what it is>.' (assembly with ';' for '//')."""
    for path in filter(is_source, files):
        first = path.read_text(encoding="utf-8").split("\n", 1)[0]
        comment = ";" if path.suffix == ".asm" else "//"
        if not first.startswith(f"{comment} {path.name} - "):
            fail(rel(path), f"first line should be '{comment} {path.name} - <what this file is>.'")


def check_cmake_lists(files):
    """Every source file in src is listed in CMakeLists.txt (tests are globbed)."""
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    for path in filter(is_source, files):
        if '"${SRC}/' + rel(path)[len("src/") :] + '"' not in cmake:
            fail(rel(path), "not listed in CMakeLists.txt")


def inline_code(text):
    """The `inline code` spans of a Markdown text, outside fenced code blocks."""
    return re.findall(r"`([^`]+)`", re.sub(r"```.*?```", "", text, flags=re.S))


def local_links(text):
    """The targets of a Markdown text's links and pictures that are files of the repository, outside fenced code
    blocks: not web addresses, nor anchors in the same page."""
    targets = LINK_TARGET.findall(re.sub(r"```.*?```", "", text, flags=re.S))
    return [t.split("#", 1)[0] for t in targets if "://" not in t and not t.startswith(("#", "mailto:"))]


def check_docs(files):
    """Documentation drift: every source file is described in docs/architecture.md, and every repository path the
    documents name in backticks, link to or show as a picture exists."""
    quoted = " ".join(inline_code((ROOT / "docs/architecture.md").read_text(encoding="utf-8")))
    for path in filter(is_source, files):
        if not re.search(rf"(?<![\w]){re.escape(path.name)}(?![\w])", quoted):
            fail(rel(path), "not described in docs/architecture.md (add it to the source map)")
    for doc in DOCS_WITH_PATHS:
        for ref in inline_code((ROOT / doc).read_text(encoding="utf-8")):
            if " " in ref or any(c in ref for c in "*<>{}$%") or not REPO_PATH.match(ref):
                continue
            if not (ROOT / ref.rstrip("/")).exists():
                fail(doc, f"names {ref}, which does not exist")
        for target in local_links((ROOT / doc).read_text(encoding="utf-8")):
            if not ((ROOT / doc).parent / target).exists():
                fail(doc, f"links to {target}, which does not exist")


def language_texts(path):
    """A language file's texts: name -> words, as the launcher reads them (notes and lines without '=' skipped)."""
    texts = {}
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        name, equals, words = line.partition("=")
        if not line.startswith("#") and equals:
            texts[name.strip()] = words.strip()
    return texts


def check_languages():
    """Every translation gives every text of lang/en.txt, names no other, and keeps the same words in braces: a
    missing line would show in English, a lost {key} would leave the key out."""
    english = language_texts(LANGUAGES / "en.txt")
    for path in sorted(LANGUAGES.glob("*.txt")):
        if path.name == "en.txt":
            continue
        texts = language_texts(path)
        for name in english.keys() - texts.keys():
            fail(rel(path), f"no text for {name}")
        for name in texts.keys() - english.keys():
            fail(rel(path), f"{name} is not a text of en.txt")
        for name in english.keys() & texts.keys():
            if not texts[name]:
                fail(rel(path), f"{name} has no words")
            elif sorted(PLACEHOLDER.findall(texts[name])) != sorted(PLACEHOLDER.findall(english[name])):
                fail(rel(path), f"{name} does not keep the words in braces of en.txt")


def main():
    errors.clear()
    files = repo_files()
    check_text(files)
    check_headers(files)
    check_cmake_lists(files)
    check_docs(files)
    check_languages()
    for error in errors:
        print(error)
    print(f"check_repo: {len(errors)} problem(s)" if errors else "check_repo: ok")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
