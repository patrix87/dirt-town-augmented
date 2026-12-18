"""Unit tests of tools/release_plan.py, run by tools/lint.py (python -m unittest discover -s tools)."""

import unittest
from typing import Any

from release_plan import latest_version, next_version, plan, plan_by_hand


def pull(labels: tuple[str, ...] = (), merged: bool = True, base: str = "main", body: str = "- New thing.") -> Any:
    return {
        "number": 7,
        "title": "Stereo view",
        "body": body,
        "merged_at": "2026-12-15T00:00:00Z" if merged else None,
        "base": {"ref": base},
        "labels": [{"name": name} for name in labels],
    }


class ReleasePlanTest(unittest.TestCase):
    def test_versions_from_tags(self) -> None:
        self.assertEqual(latest_version([]), (0, 0, 0))
        self.assertEqual(latest_version(["v0.2.0", "v0.10.0", "v0.9.3", "v1.0.0-rc1", "other"]), (0, 10, 0))

    def test_bumps_by_label(self) -> None:
        self.assertEqual(next_version((1, 2, 3), set()), (1, 3, 0))
        self.assertEqual(next_version((1, 2, 3), {"release:patch"}), (1, 2, 4))
        self.assertEqual(next_version((1, 2, 3), {"release:major"}), (2, 0, 0))
        self.assertIsNone(next_version((1, 2, 3), {"release:skip"}))

    def test_first_release(self) -> None:
        version, notes = plan([pull()], [])
        self.assertEqual(version, "0.1.0")
        self.assertEqual(notes, "## Stereo view\n\n- New thing.\n\nPull request: #7\n")

    def test_no_release_without_a_merged_pull_request(self) -> None:
        self.assertIsNone(plan([], ["v0.1.0"])[0])
        self.assertIsNone(plan([pull(merged=False)], ["v0.1.0"])[0])
        self.assertIsNone(plan([pull(base="develop")], ["v0.1.0"])[0])
        self.assertIsNone(plan([pull(labels=("release:skip",))], ["v0.1.0"])[0])

    def test_notes_without_a_description(self) -> None:
        self.assertEqual(plan([pull(body="")], ["v0.1.0"]), ("0.2.0", "## Stereo view\n"))

    def test_release_by_hand(self) -> None:
        message = "First playable beta\n\n- The game in VR.\n"
        self.assertEqual(plan_by_hand(message, [], "minor"), ("0.1.0", "## First playable beta\n\n- The game in VR.\n"))
        self.assertEqual(plan_by_hand("Fix\n", ["v0.1.0"], "patch"), ("0.1.1", "## Fix\n"))
        self.assertEqual(plan_by_hand("Big\n", ["v0.1.0"], "major")[0], "1.0.0")


if __name__ == "__main__":
    unittest.main()
