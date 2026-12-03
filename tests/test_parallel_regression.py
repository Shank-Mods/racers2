from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "fork"))
import parallel_regression as pr


class CaseListTests(unittest.TestCase):
    def test_default_cases(self):
        cases = pr.default_cases()
        self.assertEqual(len(cases), 29)
        races = [c for c in cases if c[0].startswith("race-")]
        self.assertEqual(len(races), 24)
        self.assertEqual(cases[0], ("race-0-track-1", "/race 0 /track 1 /autodrive"))
        self.assertIn(("race-0-track-4", "/race 0 /track 4 /autodrive"), cases)
        self.assertNotIn("race-0-track-5", [c[0] for c in cases])
        self.assertIn(("race-4-track-5", "/race 4 /track 5 /autodrive"), cases)
        self.assertEqual(cases[-5:], [("demo-%d" % n, "/demo %d" % n) for n in range(5)])
        for _, arguments in cases:
            self.assertIsNone(pr.check_case(arguments))

    def test_parse_case_file(self):
        text = "# extra cases\n\nboss | /race 4 /track 5   /autodrive\n/credits /autodrive  # roll\n"
        self.assertEqual(pr.parse_case_file(text), [("boss", "/race 4 /track 5 /autodrive"),
                                                    ("credits-autodrive", "/credits /autodrive")])

    def test_parse_case_file_errors(self):
        for bad in ("a | /demo 1 | 5:tap UP", "| /demo 1", "na me | /demo 1", "x |"):
            with self.assertRaises(ValueError, msg=bad):
                pr.parse_case_file(bad)

    def test_check_case(self):
        self.assertIsNone(pr.check_case("/demo 3"))
        self.assertIsNone(pr.check_case("/race 2 /track 5 /autodrive"))
        self.assertIsNone(pr.check_case("/demo 2", "_nomusic"))
        self.assertIn("autodrive", pr.check_case("/race 2"))
        self.assertIn("autodrive", pr.check_case("/credits"))
        self.assertIn("needs /race", pr.check_case("/racers 4"))
        self.assertIn("needs /race", pr.check_case(""))
        self.assertIn("/options", pr.check_case("/demo 1 /options"))
        self.assertIn("/generateocclusion", pr.check_case("/demo 1", "/generateocclusion"))
        self.assertIn("runner", pr.check_case("/demo 1 /Windowed"))
        self.assertIn("runner", pr.check_case("/demo 1 /windowx 5"))
        self.assertIn("runner", pr.check_case("/demo 1 /allowmultiple"))

    def test_select_and_unique(self):
        cases = pr.default_cases()
        self.assertEqual([c[0] for c in pr.select_cases(cases, ["demo-4", "RACE-3-TRACK-5"])],
                         ["race-3-track-5", "demo-4"])
        self.assertEqual(pr.select_cases(cases, []), cases)
        self.assertEqual(pr.unique_names([("a", "1"), ("a", "2"), ("b", "3"), ("a", "4")]),
                         [("a", "1"), ("a-2", "2"), ("b", "3"), ("a-3", "4")])


class LayoutTests(unittest.TestCase):
    def test_four_on_full_hd(self):
        tiles, fits = pr.tile_layout(4, (0, 0, 1920, 1040), (16, 39))
        self.assertTrue(fits)
        self.assertEqual([t[:2] for t in tiles], [(1, 1), (960, 1), (1, 520), (960, 520)])
        width, height = tiles[0][2:]
        self.assertEqual((width, height), (640, 480))
        self.assert_no_overlap(tiles, (16, 39))

    def test_small_screen_shrinks_windows(self):
        tiles, fits = pr.tile_layout(4, (0, 0, 1024, 728), (16, 39))
        self.assertTrue(fits)
        width, height = tiles[0][2:]
        self.assertEqual(width * 3, height * 4)
        self.assertLessEqual(height + 39, 364)
        self.assert_no_overlap(tiles, (16, 39))

    def test_too_many_windows(self):
        tiles, fits = pr.tile_layout(16, (0, 0, 1024, 728), (16, 39))
        self.assertFalse(fits)
        self.assertEqual(tiles[0][2:], (320, 240))

    def test_game_arguments(self):
        self.assertEqual(pr.game_arguments("/demo 4", (1, 520, 640, 480)),
                         "/demo 4 /allowmultiple /windowed /width 640 /height 480 /windowx 1 /windowy 520")
        self.assertEqual(pr.game_arguments("/demo 4", (5, 6, 320, 240), "_nomusic"),
                         "/demo 4 _nomusic /allowmultiple /windowed /width 320 /height 240 /windowx 5 /windowy 6")

    def assert_no_overlap(self, tiles, frame):
        boxes = [(x, y, x + w + frame[0], y + h + frame[1]) for x, y, w, h in tiles]
        for i, a in enumerate(boxes):
            for b in boxes[i + 1:]:
                self.assertTrue(a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1], (a, b))


class ReportTests(unittest.TestCase):
    def test_picture_changing(self):
        still = [50] * 256
        moved = [50] * 250 + [255] * 6
        black = [0] * 256
        self.assertEqual(pr.picture_changing([still, moved]), "yes")
        self.assertEqual(pr.picture_changing([still, still, still]), "no")
        self.assertEqual(pr.picture_changing([still, None, black]), "unknown")
        self.assertEqual(pr.picture_changing([black, still, None, moved]), "yes")

    def test_snapshot_difference(self):
        before = {"Saved Games\\GameSave": (100, 1), "Photos\\a.bmp": (5, 1)}
        after = {"Saved Games\\GameSave": (100, 2), "Photos\\b.bmp": (5, 3)}
        self.assertEqual(pr.snapshot_difference(before, after),
                         ["removed Photos\\a.bmp", "added Photos\\b.bmp", "changed Saved Games\\GameSave"])
        self.assertEqual(pr.snapshot_difference(before, dict(before)), [])

    def result(self, name, outcome="ok", picture="yes", **extra):
        result = {"name": name, "arguments": "/demo 0", "outcome": outcome, "detail": "", "seconds": 65.0,
                  "picture": picture, "screenshots": ["C:\\out\\%s-010s.png" % name], "stack": [], "warnings": []}
        result.update(extra)
        return result

    def test_all_passed(self):
        text, data, status = pr.build_report([self.result("demo-0"), self.result("demo-1", picture="unknown")],
                                             4, 140.0, 65.0)
        self.assertEqual(status, 0)
        self.assertEqual(data["failed"], 0)
        self.assertIn("failed: 0 of 2", text)
        self.assertIn("C:\\out\\demo-1-010s.png", text)

    def test_failures(self):
        results = [self.result("race-1-track-1", "guard", detail="Unfinished ... 0x004d7680",
                               stack=["0x004d7680 WeaponUpdate"]),
                   self.result("demo-2", picture="no"),
                   self.result("demo-3", warnings=["DebugBreak hit 1 time(s)"])]
        text, data, status = pr.build_report(results, 4, 200.0, 65.0)
        self.assertEqual(status, 1)
        self.assertEqual(data["failed"], 2)
        self.assertEqual(results[0]["failed"], ["guard"])
        self.assertEqual(results[1]["failed"], ["picture frozen"])
        self.assertEqual(results[2]["failed"], [])
        self.assertIn("FAILED race-1-track-1", text)
        self.assertIn("  0x004d7680 WeaponUpdate", text)
        self.assertIn("DebugBreak hit", text)
        _, data, status = pr.build_report([self.result("demo-2", picture="no")], 4, 70.0, 65.0, allow_frozen=True)
        self.assertEqual(status, 0)

    def test_save_change_fails_the_run(self):
        text, data, status = pr.build_report([self.result("demo-0")], 1, 70.0, 65.0,
                                             save_changes=["changed Saved Games\\GameSave"])
        self.assertEqual(status, 1)
        self.assertIn("SAVE FOLDER CHANGED", text)
        self.assertEqual(data["save_changes"], ["changed Saved Games\\GameSave"])


if __name__ == "__main__":
    unittest.main()
