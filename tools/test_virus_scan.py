"""Unit tests of tools/virus_scan.py, run by tools/lint.py (python -m unittest discover -s tools). No network."""

import datetime
import pathlib
import tempfile
import time
import unittest
from typing import Any

from virus_scan import (
    Scan,
    ScannedFile,
    VirusTotalError,
    badge,
    multipart,
    notes,
    plain,
    read_scan,
    scan_files,
    summary,
    upload_address,
)

DATE = 1798588800  # 2026-12-30, 00:00 UTC
DAY = datetime.date(2026, 12, 30)


def analysis(**categories: str) -> dict[str, Any]:
    results = {name: {"category": category, "result": f"{name}.Gen"} for name, category in categories.items()}
    return {"status": "completed", "date": DATE, "results": results}


class FakeClient:
    """Answers with what it is given, in turn; an error among them is raised."""

    def __init__(self, uploads: list[Any], analyses: list[Any]) -> None:
        self.uploads = uploads
        self.analyses = analyses

    def upload(self, name: str, content: bytes) -> str:
        return self._next(self.uploads)

    def analysis(self, analysis_id: str) -> Any:
        return self._next(self.analyses)

    @staticmethod
    def _next(answers: list[Any]) -> Any:
        answer = answers.pop(0)
        if isinstance(answer, Exception):
            raise answer
        return answer


class VirusScanTest(unittest.TestCase):
    def scan(self, client: FakeClient | None, count: int = 1, seconds: float = 60.0) -> list[ScannedFile]:
        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder) / "a.dll"
            path.write_bytes(b"abc")
            return scan_files(client, [("Mod", path)] * count, time.monotonic() + seconds)

    def test_only_opinions_count(self) -> None:
        scan = read_scan(
            analysis(B="malicious", A="suspicious", C="undetected", D="harmless", E="timeout", F="failure")
        )
        self.assertEqual(scan, Scan(DAY, 4, (("A", "A.Gen"), ("B", "B.Gen"))))

    def test_an_analysis_that_goes_on_is_no_result(self) -> None:
        self.assertIsNone(read_scan({"status": "queued"}))
        self.assertIsNone(read_scan({**analysis(A="undetected"), "status": "in-progress"}))

    def test_no_opinion_is_never_zero_detections(self) -> None:
        for wrong in (None, [], {"status": "completed"}, analysis(), analysis(A="timeout")):
            with self.assertRaises(VirusTotalError):
                read_scan(wrong)

    def test_the_key_goes_to_virustotal_only(self) -> None:
        self.assertEqual(upload_address("http://www.virustotal.com/_ah/x?a=1"), "https://www.virustotal.com/_ah/x?a=1")
        for wrong in (None, "", "https://virustotal.com.example.org/", "https://notvirustotal.com/", "file:///x"):
            with self.assertRaises(VirusTotalError):
                upload_address(wrong)

    def test_a_scanners_words_are_only_words(self) -> None:
        self.assertEqual(plain("Trojan.Win64/A!ml\n::error::<b>`@x`"), "Trojan.Win64/A!ml::error::bx")
        self.assertEqual(plain(None), "no name given")

    def test_the_form_holds_the_file(self) -> None:
        body = multipart('a"b.exe', b"\x00\r\n", "xyz")
        self.assertIn(b'name="file"; filename="a_b.exe"\r\n', body)
        self.assertTrue(body.endswith(b"\r\n\r\n\x00\r\n\r\n--xyz--\r\n"))

    def test_waits_and_tries_again(self) -> None:
        busy = VirusTotalError("HTTP 429", passing=True)
        [file] = self.scan(FakeClient([busy, "id"], [{"status": "queued"}, busy, analysis(A="undetected")]))
        self.assertEqual(file.scan, Scan(DAY, 1, ()))

    def test_one_failure_leaves_the_others(self) -> None:
        files = self.scan(FakeClient([VirusTotalError("HTTP 401"), "id"], [analysis(A="undetected")]), count=2)
        self.assertEqual([file.scan is None for file in files], [True, False])
        self.assertEqual(badge(files), "partly scanned")

    def test_without_a_key_or_time_nothing_is_scanned(self) -> None:
        for files in (self.scan(None), self.scan(FakeClient([], []), seconds=-1.0)):
            self.assertIsNone(files[0].scan)
            self.assertEqual(badge(files), "not scanned")
            self.assertIn("did not scan", notes(files))
            self.assertIn("`a.dll`: not scanned\n", notes(files))
            self.assertNotIn("report", notes(files))

    def test_the_worst_file_is_shown(self) -> None:
        files = [
            ScannedFile("Installer", "setup.exe", "aa", Scan(DAY, 70, ())),
            ScannedFile("Launcher", "launcher.exe", "bb", Scan(DAY, 71, (("SecureAge", "Malicious"),))),
        ]
        self.assertEqual(badge(files), "1 of 71 flagged")
        self.assertEqual(summary(files)["files"][1]["flagged"], {"SecureAge": "Malicious"})
        text = notes(files)
        self.assertIn("on 2026-12-30, before", text)
        self.assertIn("flagged by 0 of 70 scanners ([report](https://www.virustotal.com/gui/file/aa))", text)
        self.assertIn("flagged by 1 of 71 scanners: SecureAge (Malicious) ([report]", text)
        for claim in ("clean", "safe", "certified", "virus free"):
            self.assertNotIn(claim, text.lower())


if __name__ == "__main__":
    unittest.main()
