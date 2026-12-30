"""Has VirusTotal scan the files of a release, for .github/workflows/release.yml, and writes down what it says.

  python tools/virus_scan.py --file Installer setup.exe --file Mod mod.dll --notes scan.md --json scan.json

--notes gets a section for the release notes: for each file, how many scanners flag it, which, and as what. --json gets
the same for the README's badge (its "badge" text is the worst file's count). Both say what the scanners said and
nothing more: no detection is no proof that a file is harmless, nor is a detection one that it is not.

The key of a VirusTotal account comes in the environment variable VT_API_KEY. VirusTotal keeps every file sent to it and
shares it with the makers of the scanners: only for files that are published. It never stops a release: a file it
cannot scan, without a key or within the time limit, is written down as not scanned, and a flagged one is a warning of
the workflow. Always ends with 0, but for wrong arguments.
"""

import argparse
import dataclasses
import datetime
import hashlib
import json
import os
import pathlib
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
from typing import Any, Protocol

API = "https://www.virustotal.com/api/v3"
REPORT = "https://www.virustotal.com/gui/file/"
SMALL_FILE = 32_000_000  # bytes: a larger one (32 MB) needs an address of its own to be sent to
REQUEST_EVERY_S = 15.5  # a free key has 4 requests a minute
REQUEST_PATIENCE_S = 300.0  # for one request: the largest file is some 70 MB
UPLOAD_TRIES = 3
TIME_LIMIT_MIN = 30.0  # for all the files

# What a scanner says of a file (docs.virustotal.com/reference/analyses-object). The other categories are no opinion:
# timeout, confirmed-timeout, failure and type-unsupported.
FLAGGED = ("malicious", "suspicious")
NOT_FLAGGED = ("harmless", "undetected")


class VirusTotalError(Exception):
    """A request that did not work. passing: whether the same request may work later."""

    def __init__(self, why: str, passing: bool = False) -> None:
        super().__init__(why)
        self.passing = passing


@dataclasses.dataclass(frozen=True)
class Scan:
    """What the scanners said of a file. flags: the name of each that flags it, and what it calls the file."""

    date: datetime.date
    scanners: int  # that gave an opinion
    flags: tuple[tuple[str, str], ...]


@dataclasses.dataclass(frozen=True)
class ScannedFile:
    label: str
    name: str
    sha256: str
    scan: Scan | None  # None: not scanned


class Client(Protocol):
    """VirusTotal, as scan_files needs it: each may raise VirusTotalError."""

    def upload(self, name: str, content: bytes) -> str: ...  # the analysis' id

    def analysis(self, analysis_id: str) -> Any: ...  # its attributes


def plain(text: Any, limit: int = 80) -> str:
    """A scanner's words, which come from outside, without anything that Markdown or a workflow command reads."""
    kept = re.sub(r"[^\w .,:;/!+()\-]", "", str(text or "")).strip()
    return kept[:limit] or "no name given"


def read_scan(attributes: Any) -> Scan | None:
    """A finished analysis; None while it goes on. Raises VirusTotalError when it is not one."""
    if not isinstance(attributes, dict):
        raise VirusTotalError("an answer that is no analysis")
    if attributes.get("status") != "completed":
        return None
    results = attributes.get("results")
    date = attributes.get("date")
    if not isinstance(results, dict) or not isinstance(date, int):
        raise VirusTotalError("an analysis without results or date")
    said = {str(name): result for name, result in results.items() if isinstance(result, dict)}
    flags = [(plain(name), plain(r.get("result"))) for name, r in said.items() if r.get("category") in FLAGGED]
    others = sum(result.get("category") in NOT_FLAGGED for result in said.values())
    if not flags and others == 0:
        raise VirusTotalError("an analysis without a scanner's opinion")
    day = datetime.datetime.fromtimestamp(date, datetime.UTC).date()
    return Scan(day, len(flags) + others, tuple(sorted(flags, key=lambda flag: flag[0].lower())))


def upload_address(answer: Any) -> str:
    """Where VirusTotal says to send a large file: over HTTPS and to VirusTotal only, as the key goes there too."""
    parts = urllib.parse.urlsplit(answer if isinstance(answer, str) else "")
    host = parts.hostname or ""
    if parts.scheme not in ("http", "https") or not (host == "virustotal.com" or host.endswith(".virustotal.com")):
        raise VirusTotalError("an upload address that is not VirusTotal's")
    return urllib.parse.urlunsplit(("https", host, parts.path, parts.query, ""))


def multipart(name: str, content: bytes, boundary: str) -> bytes:
    """A form with one field, the file."""
    safe = re.sub(r'["\r\n]', "_", name)
    head = f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="{safe}"\r\n'
    return (
        f"{head}Content-Type: application/octet-stream\r\n\r\n".encode() + content + f"\r\n--{boundary}--\r\n".encode()
    )


class NoRedirect(urllib.request.HTTPRedirectHandler):
    """The key must not follow a redirect to somewhere else: one counts as an error."""

    def redirect_request(self, *_args: Any, **_kwargs: Any) -> None:
        return None


class VirusTotal:
    """VirusTotal's API, no faster than a free key may ask."""

    def __init__(self, key: str) -> None:
        self._key = key
        self._next = 0.0
        self._opener = urllib.request.build_opener(NoRedirect)

    def _ask(self, url: str, body: bytes | None = None, kind: str = "") -> Any:
        """The "data" of the answer."""
        time.sleep(max(0.0, self._next - time.monotonic()))
        self._next = time.monotonic() + REQUEST_EVERY_S
        headers = {"x-apikey": self._key, "accept": "application/json"}
        if body is not None:
            headers["content-type"] = kind
        request = urllib.request.Request(url, data=body, headers=headers)
        try:
            with self._opener.open(request, timeout=REQUEST_PATIENCE_S) as answer:
                found = json.load(answer)
        except urllib.error.HTTPError as error:
            raise VirusTotalError(f"HTTP {error.code}", error.code == 429 or error.code >= 500) from None
        except (OSError, ValueError) as error:  # no network, a time-out, no JSON
            raise VirusTotalError(type(error).__name__, True) from None
        if not isinstance(found, dict) or "data" not in found:
            raise VirusTotalError("an answer without data")
        return found["data"]

    def upload(self, name: str, content: bytes) -> str:
        large = len(content) > SMALL_FILE
        url = upload_address(self._ask(f"{API}/files/upload_url")) if large else f"{API}/files"
        boundary = uuid.uuid4().hex
        data = self._ask(url, multipart(name, content, boundary), f"multipart/form-data; boundary={boundary}")
        analysis_id = data.get("id") if isinstance(data, dict) else None
        if not isinstance(analysis_id, str) or not analysis_id:
            raise VirusTotalError("an upload without an analysis")
        return analysis_id

    def analysis(self, analysis_id: str) -> Any:
        data = self._ask(f"{API}/analyses/{urllib.parse.quote(analysis_id, safe='')}")
        return data.get("attributes") if isinstance(data, dict) else None


def upload_file(client: Client, name: str, content: bytes, deadline: float) -> str:
    """The analysis' id, tried again after a failure that may pass."""
    for attempt in range(1, UPLOAD_TRIES + 1):
        if time.monotonic() >= deadline:
            raise VirusTotalError("no time left")
        try:
            return client.upload(name, content)
        except VirusTotalError as error:
            if not error.passing or attempt == UPLOAD_TRIES:
                raise
    raise AssertionError("not reached")


def scan_files(client: Client | None, files: list[tuple[str, pathlib.Path]], deadline: float) -> list[ScannedFile]:
    """Every file sent, then every analysis asked for in turn until it is finished or the deadline has come (by
    time.monotonic). Without a client nothing is scanned."""
    found: list[ScannedFile] = []
    waiting: dict[int, str] = {}  # a file's place in found, its analysis
    for label, path in files:
        content = path.read_bytes()
        found.append(ScannedFile(label, path.name, hashlib.sha256(content).hexdigest(), None))
        if client is None:
            continue
        try:
            waiting[len(found) - 1] = upload_file(client, path.name, content, deadline)
        except VirusTotalError as error:
            print(f"virus_scan: {label} not sent: {error}", file=sys.stderr)
    while client is not None and waiting and time.monotonic() < deadline:
        for place, analysis_id in list(waiting.items()):
            try:
                scan = read_scan(client.analysis(analysis_id))
            except VirusTotalError as error:
                if not error.passing:
                    print(f"virus_scan: {found[place].label} has no result: {error}", file=sys.stderr)
                    del waiting[place]
                continue
            if scan is not None:
                found[place] = dataclasses.replace(found[place], scan=scan)
                del waiting[place]
    for place in waiting:
        print(f"virus_scan: {found[place].label} was not finished in time", file=sys.stderr)
    return found


def verdict(scan: Scan | None) -> str:
    if scan is None:
        return "not scanned"
    text = f"flagged by {len(scan.flags)} of {scan.scanners} scanners"
    return text + (": " + ", ".join(f"{name} ({words})" for name, words in scan.flags) if scan.flags else "")


def notes(files: list[ScannedFile]) -> str:
    """The section for the release notes, in Markdown. Short, as the launcher shows the notes to players too: the
    files' SHA-256 are in the JSON."""
    dates = sorted({file.scan.date for file in files if file.scan})
    lines = ["## Virus scan", ""]
    if dates:
        lines += [f"VirusTotal's scanners, on {dates[-1].isoformat()}, before this release was published:", ""]
    else:
        lines += ["VirusTotal did not scan these files before this release was published.", ""]
    for file in files:
        report = f" ([report]({REPORT}{file.sha256}))" if file.scan else ""
        lines.append(f"- **{file.label}**, `{file.name}`: {verdict(file.scan)}{report}")
    return "\n".join(lines) + "\n"


def badge(files: list[ScannedFile]) -> str:
    """The worst file's count; no count unless every file was scanned."""
    scans = [file.scan for file in files if file.scan]
    if not scans or len(scans) < len(files):
        return "not scanned" if not scans else "partly scanned"
    worst = max(scans, key=lambda scan: len(scan.flags))
    return f"{len(worst.flags)} of {worst.scanners} flagged"


def summary(files: list[ScannedFile]) -> dict[str, Any]:
    """The JSON the README's badge reads its text from."""
    return {
        "badge": badge(files),
        "files": [
            {
                "label": file.label,
                "name": file.name,
                "sha256": file.sha256,
                "date": file.scan.date.isoformat() if file.scan else None,
                "scanners": file.scan.scanners if file.scan else None,
                "flagged": dict(file.scan.flags) if file.scan else None,
            }
            for file in files
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--file", nargs=2, action="append", required=True, metavar=("LABEL", "PATH"))
    parser.add_argument("--notes", type=pathlib.Path, required=True)
    parser.add_argument("--json", type=pathlib.Path, required=True)
    parser.add_argument("--minutes", type=float, default=TIME_LIMIT_MIN, help="the time limit for all the files")
    args = parser.parse_args()
    files = [(label, pathlib.Path(path)) for label, path in args.file]
    for _, path in files:
        if not path.is_file():
            parser.error(f"no file {path}")
    key = os.environ.get("VT_API_KEY", "").strip()
    if not key:
        print("::warning title=VirusTotal::No key in VT_API_KEY: nothing is scanned.")
    found = scan_files(VirusTotal(key) if key else None, files, time.monotonic() + args.minutes * 60.0)
    for file in found:
        if file.scan is None or file.scan.flags:
            print(f"::warning title=VirusTotal::{file.label}: {verdict(file.scan)}")
    args.notes.write_text(notes(found), encoding="utf-8", newline="\n")
    args.json.write_text(json.dumps(summary(found), indent=2) + "\n", encoding="utf-8", newline="\n")
    print(notes(found))
    return 0


if __name__ == "__main__":
    sys.exit(main())
