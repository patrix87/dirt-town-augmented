"""Decides whether a push to main is released, with which version and notes, for .github/workflows/release.yml.

  python tools/release_plan.py --pulls pulls.json --notes notes.md

pulls.json is GitHub's list of the pull requests of the pushed commit (GET /repos/{repo}/commits/{sha}/pulls). The
release tags are read from git (the workflow checks out with every tag). Prints "release=true|false" and
"version=X.Y.Z" lines for $GITHUB_OUTPUT, and writes the notes when there is a release.

Every merged pull request is an increment and a release: by default a minor version bump. Its labels change that:
release:major, release:patch, or release:skip (no release). A push to main without a merged pull request is not
released.
"""

import argparse
import json
import pathlib
import re
import subprocess
import sys
from typing import Any

ROOT = pathlib.Path(__file__).resolve().parent.parent
RELEASE_TAG = re.compile(r"^v(\d+)\.(\d+)\.(\d+)$")
Version = tuple[int, int, int]


def latest_version(tags: list[str]) -> Version:
    """The highest vX.Y.Z tag; 0.0.0 before the first release."""
    versions = [(int(m[1]), int(m[2]), int(m[3])) for m in map(RELEASE_TAG.match, tags) if m]
    return max(versions, default=(0, 0, 0))


def next_version(latest: Version, labels: set[str]) -> Version | None:
    """The version of the next release, by the pull request's labels; None for release:skip."""
    major, minor, patch = latest
    if "release:skip" in labels:
        return None
    if "release:major" in labels:
        return (major + 1, 0, 0)
    if "release:patch" in labels:
        return (major, minor, patch + 1)
    return (major, minor + 1, 0)


def merged_pull(pulls: list[dict[str, Any]]) -> dict[str, Any] | None:
    """The pull request merged into main that brought the pushed commit, if any."""
    for pull in pulls:
        if pull.get("merged_at") and (pull.get("base") or {}).get("ref") == "main":
            return pull
    return None


def notes_for(pull: dict[str, Any]) -> str:
    """Release notes: the pull request's title and description, which are written for players."""
    body = (pull.get("body") or "").strip()
    return f"## {pull['title']}\n\n{body}\n\nPull request: #{pull['number']}\n" if body else f"## {pull['title']}\n"


def plan(pulls: list[dict[str, Any]], tags: list[str]) -> tuple[str | None, str]:
    """The version to release (None: no release) and the notes, or the reason there is no release."""
    pull = merged_pull(pulls)
    if pull is None:
        return None, "not the merge of a pull request into main"
    labels = {label["name"] for label in pull.get("labels") or []}
    version = next_version(latest_version(tags), labels)
    if version is None:
        return None, f"pull request #{pull['number']} has the release:skip label"
    return ".".join(map(str, version)), notes_for(pull)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--pulls", type=pathlib.Path, required=True)
    parser.add_argument("--notes", type=pathlib.Path, required=True)
    args = parser.parse_args()
    pulls = json.loads(args.pulls.read_text(encoding="utf-8"))
    tags = subprocess.check_output(["git", "tag", "--list", "v*"], cwd=ROOT, text=True).split()
    version, text = plan(pulls, tags)
    if version is None:
        print(f"release_plan: no release: {text}", file=sys.stderr)
        print("release=false")
        return 0
    args.notes.write_text(text, encoding="utf-8")
    print(f"release_plan: releasing v{version}", file=sys.stderr)
    print("release=true")
    print(f"version={version}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
