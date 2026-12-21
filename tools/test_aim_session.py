"""Unit tests of tools/aim_session.py, run by tools/lint.py (python -m unittest discover -s tools)."""

import pathlib
import tempfile
import unittest

from aim_session import Step, analyze, read_aim, verdict

# As src/stereo/stereo_view.cpp writes them (StereoView::reportAim).
LINES = (
    "[   61.250] aim: 180 calls of the game's aim in 180 frames, 180 given the player's sight, on the render thread\n"
    "[   61.250] aim: the game's ray from (12.30, 4.50, -7.80) heading 12.0 pitch -14.5 degrees, 0.004 m from the "
    "camera its renderer got\n"
    "[   61.250] aim: the player's ray from (12.10, 3.20, -9.90) heading 25.0 pitch -30.2 degrees, 2.47 m from the "
    "game's and 20.3 degrees off it\n"
)


class AimSessionTest(unittest.TestCase):
    def test_reads_the_mods_lines(self) -> None:
        aim = read_aim(LINES + "[   61.300] stereo: something else\n" + LINES)
        self.assertEqual((aim.calls, aim.frames, aim.sights, aim.other_thread), (360, 360, 360, False))
        self.assertEqual(aim.from_camera, (0.004, 0.004))
        self.assertEqual(aim.game_pitch, (-14.5, -14.5))
        self.assertEqual((aim.player_pitch, aim.apart, aim.off), ((-30.2, -30.2), (2.47, 2.47), (20.3, 20.3)))

    def test_verdict_says_whether_the_code_was_read_right(self) -> None:
        good = verdict([read_aim(LINES)])
        self.assertIn("1.00 times a frame", good)
        self.assertIn("starts at the camera", good)
        self.assertIn("on the render thread", good)
        far = verdict([read_aim(LINES.replace("0.004 m", "3.210 m").replace("the render thread", "another thread"))])
        self.assertIn("NOT as read", far)
        self.assertIn("another thread", far)
        self.assertIn("No call", verdict([read_aim("")]))

    def test_each_step_has_its_part_of_the_log(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            log = pathlib.Path(folder) / "DirtTownVR.log"
            log.write_text(LINES + LINES, encoding="utf-8")
            text = analyze(log, [Step("ahead", 0, len(LINES)), Step("left", 2 * len(LINES), 2 * len(LINES))])
        self.assertIn("ahead     180 calls", text)
        self.assertIn("left      the game did not ask for its aim", text)


if __name__ == "__main__":
    unittest.main()
