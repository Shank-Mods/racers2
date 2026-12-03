from pathlib import Path
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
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
        self.assertIsNone(pr.check_case("/demo 2", "/nomusic"))
        self.assertIn("autodrive", pr.check_case("/race 2"))
        self.assertIn("autodrive", pr.check_case("/credits"))
        self.assertIn("needs /race", pr.check_case("/racers 4"))
        self.assertIn("needs /race", pr.check_case(""))
        self.assertIn("/options", pr.check_case("/demo 1 /options"))
        self.assertIn("/generateocclusion", pr.check_case("/demo 1", "/generateocclusion"))
        self.assertIn("runner", pr.check_case("/demo 1 /Windowed"))
        self.assertIn("runner", pr.check_case("/demo 1 /windowx 5"))
        self.assertIn("runner", pr.check_case("/demo 1 /allowmultiple"))
        self.assertIn("runner", pr.check_case("/demo 1 /RenderInactive"))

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

    def test_tiles_stay_inside_the_work_area(self):
        frame = (20, 43)
        for count in (1, 2, 3, 4, 9, 16, 30):
            for area in ((0, 0, 1024, 728), (0, 0, 1920, 1040), (0, 0, 800, 560)):
                tiles, _ = pr.tile_layout(count, area, frame)
                self.assertEqual(pr.tiles_off_screen(tiles, frame, [area]), [], (count, area))
        # The first parallel run put a 640 x 480 window at y 844 on this PC's
        # 1024 x 768 primary monitor: off every monitor.
        self.assertEqual(pr.tiles_off_screen([(1, 844, 640, 480)], frame, [(0, 0, 1024, 728)]), [0])

    def test_visible_fraction(self):
        monitors = [(0, 0, 1024, 768), (1024, 8, 2944, 1208)]
        self.assertEqual(pr.visible_fraction((10, 10, 110, 110), monitors), 1.0)
        self.assertEqual(pr.visible_fraction((1, 844, 661, 1367), monitors), 0.0)
        self.assertAlmostEqual(pr.visible_fraction((974, 100, 1074, 200), monitors), 1.0)
        self.assertAlmostEqual(pr.visible_fraction((-50, 0, 50, 100), monitors), 0.5)
        self.assertEqual(pr.visible_fraction((5, 5, 5, 50), monitors), 0.0)

    def test_game_arguments(self):
        self.assertEqual(pr.game_arguments("/demo 4", (1, 520, 640, 480)),
                         "/demo 4 /allowmultiple /renderinactive /nomovies /windowed /width 640 /height 480"
                         " /windowx 1 /windowy 520")
        self.assertEqual(pr.game_arguments("/demo 4", (5, 6, 320, 240), "/nomusic"),
                         "/demo 4 /nomusic /allowmultiple /renderinactive /nomovies /windowed /width 320 /height 240 /windowx 5 /windowy 6")

    def assert_no_overlap(self, tiles, frame):
        self.assert_boxes_apart([(x, y, x + w + frame[0], y + h + frame[1]) for x, y, w, h in tiles])

    def assert_boxes_apart(self, boxes):
        for i, a in enumerate(boxes):
            for b in boxes[i + 1:]:
                self.assertTrue(a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1], (a, b))


class DisplayScalingTests(unittest.TestCase):
    # The tester's PC: 3840 x 2160 at 125% (3072 x 1728 logical). A DPI-unaware
    # runner read a 640 x 480 window of the (system-aware) game as 512 x 384.
    WORK = (0, 0, 3840, 2110)
    assert_boxes_apart = LayoutTests.assert_boxes_apart

    def test_dpi_mode_from_layers(self):
        self.assertEqual(pr.dpi_mode_from_layers("HIGHDPIAWARE"), "system")
        self.assertEqual(pr.dpi_mode_from_layers("DWM8And16BitMitigation HIGHDPIAWARE "), "system")
        self.assertEqual(pr.dpi_mode_from_layers("~ DPIUNAWARE"), "unaware")
        self.assertEqual(pr.dpi_mode_from_layers("GDIDPISCALING DPIUNAWARE"), "unaware")
        self.assertIsNone(pr.dpi_mode_from_layers("$ DWM8And16BitMitigation"))
        self.assertIsNone(pr.dpi_mode_from_layers(None))

    def test_game_scale(self):
        self.assertEqual(pr.game_scale("unaware", 120, 120), 1.25)
        self.assertEqual(pr.game_scale("system", 120, 120), 1.0)
        self.assertEqual(pr.game_scale("system", 144, 120), 1.2)
        self.assertEqual(pr.game_scale("unaware", 96, 96), 1.0)
        self.assertEqual(pr.game_scale("permonitor", 144, 96), 1.0)

    def test_unit_conversion(self):
        self.assertEqual(pr.to_game_units((0, 0, 3840, 2110), 1.25), (0, 0, 3072, 1688))
        self.assertEqual(pr.to_game_units((1, 3, 1001, 1003), 1.25), (1, 3, 800, 802))
        self.assertEqual(pr.to_game_units((10, 20, 30, 40), 1.0), (10, 20, 30, 40))
        self.assertEqual(pr.to_physical((1, 1, 657, 520), 1.25), (1, 1, 821, 650))
        self.assertEqual(pr.to_physical((4, 8, 12, 16), 1.5), (6, 12, 18, 24))

    def test_unaware_game_at_125_percent(self):
        frame = (16, 39)  # an unaware game's frame, in its own (96 dpi) units
        tiles, fits, boxes = pr.plan_layout(4, self.WORK, frame, scale=1.25)
        self.assertTrue(fits)
        self.assertEqual(tiles[0][2:], (640, 480))
        self.assertEqual([t[:2] for t in tiles], [(1, 1), (1536, 1), (1, 844), (1536, 844)])
        # On the screen each window is 1.25 times its size, and the windows
        # still fit the physical work area without touching.
        self.assertEqual(boxes[0], (1, 1, 821, 650))
        self.assertEqual(pr.tiles_off_screen([(b[0], b[1], b[2] - b[0], b[3] - b[1]) for b in boxes], (0, 0),
                                             [self.WORK]), [])
        self.assert_boxes_apart(boxes)

    def test_aware_game_uses_physical_pixels(self):
        frame = (20, 48)  # AdjustWindowRectEx at 120 dpi
        tiles, fits, boxes = pr.plan_layout(4, self.WORK, frame, scale=1.0)
        self.assertTrue(fits)
        self.assertEqual(tiles[0][2:], (640, 480))
        self.assertEqual([t[:2] for t in tiles], [(1, 1), (1920, 1), (1, 1055), (1920, 1055)])
        self.assertEqual(boxes[1], (1920, 1, 2580, 529))

    def test_tiles_fit_at_every_scale(self):
        for scale in (1.0, 1.25, 1.5, 1.75, 2.0):
            for count in (1, 2, 4, 9):
                for area in ((0, 0, 1024, 728), (0, 0, 1920, 1040), (0, 0, 3840, 2110), (0, 0, 2560, 1400)):
                    tiles, fits, boxes = pr.plan_layout(count, area, (16, 39), scale=scale)
                    for box in boxes:
                        self.assertGreaterEqual(pr.visible_fraction(box, [area]), 0.999, (scale, count, area, box))
                    if fits:
                        self.assert_boxes_apart(boxes)

    def test_is_blank(self):
        def image(width, height, pixel):
            return bytes(pixel) * (width * height)

        self.assertTrue(pr.is_blank(image(64, 48, (0, 0, 0, 0)), 64, 48))
        self.assertTrue(pr.is_blank(image(64, 48, (10, 12, 8, 255)), 64, 48))  # near black
        self.assertTrue(pr.is_blank(image(64, 48, (200, 200, 200, 0)), 64, 48))  # one colour
        self.assertTrue(pr.is_blank(b"", 64, 48))
        mixed = bytearray(image(64, 48, (0, 0, 0, 0)))
        for index in range(0, len(mixed), 4 * 7):
            mixed[index:index + 3] = b"\x80\x90\xa0"
        self.assertFalse(pr.is_blank(bytes(mixed), 64, 48))
        # A single bright pixel in a black picture is still blank.
        one = bytearray(image(640, 480, (0, 0, 0, 0)))
        one[0:3] = b"\xff\xff\xff"
        self.assertTrue(pr.is_blank(bytes(one), 640, 480))

    @staticmethod
    def picture(width, height, colour_at):
        raw = bytearray(width * height * 4)
        for y in range(height):
            for x in range(width):
                offset = (y * width + x) * 4
                raw[offset:offset + 3] = bytes(colour_at(x, y))
        return bytes(raw)

    def test_border_lines_alone_are_blank(self):
        # What the window-DC copy of a game copy gave (2026-12-02): 640 x 480,
        # black, with white lines at x = 630 and y = 441 (the client area's
        # edges); and a picture with a light frame all round.
        white, black = (255, 255, 255), (0, 0, 0)
        edges = self.picture(640, 480, lambda x, y: white if x == 630 and y <= 441 or y == 441 and x <= 630
                             else black)
        self.assertTrue(pr.is_blank(edges, 640, 480))
        framed = self.picture(320, 240, lambda x, y: (200, 200, 200) if x in (0, 1, 318, 319) or y in (0, 1, 238, 239)
                              else black)
        self.assertTrue(pr.is_blank(framed, 320, 240))
        # A line inside the client area (not at the margin) is left out too.
        crossed = self.picture(320, 240, lambda x, y: white if x == 160 or y == 120 else black)
        self.assertTrue(pr.is_blank(crossed, 320, 240))

    def test_client_area_only(self):
        # Bright outside the client area (the frame), black inside: blank.
        outside = self.picture(200, 150, lambda x, y: (180, 90, 30) if x < 20 or y < 30 else (0, 0, 0))
        self.assertTrue(pr.is_blank(outside, 200, 150, client=(20, 30, 200, 150)))
        self.assertFalse(pr.is_blank(outside, 200, 150))

    def test_game_pictures_are_not_blank(self):
        scene = self.picture(320, 240, lambda x, y: ((x * 7 + y) % 256, (y * 3) % 256, (x ^ y) % 256))
        self.assertFalse(pr.is_blank(scene, 320, 240))
        self.assertFalse(pr.is_blank(scene, 320, 240, min_colours=16))
        # The same with a white border line along two edges.
        lined = self.picture(320, 240, lambda x, y: (255, 255, 255) if x == 315 or y == 230
                             else ((x * 7 + y) % 256, (y * 3) % 256, (x ^ y) % 256))
        self.assertFalse(pr.is_blank(lined, 320, 240, min_colours=16))
        # A sky: every row one colour (bands, not lines).
        sky = self.picture(320, 240, lambda x, y: (255 - y, 128, y))
        self.assertFalse(pr.is_blank(sky, 320, 240))
        # Dark, but with a lit object in the middle.
        dark = self.picture(320, 240, lambda x, y: (40 + x % 50, 60, 90) if 100 < x < 220 and 80 < y < 160
                            else (2, 2, 3))
        self.assertFalse(pr.is_blank(dark, 320, 240))

    def test_fallbacks_need_varied_pictures(self):
        two = self.picture(320, 240, lambda x, y: (200, 30, 30) if (x // 40 + y // 40) % 2 else (30, 30, 200))
        self.assertFalse(pr.is_blank(two, 320, 240))
        self.assertTrue(pr.is_blank(two, 320, 240, min_colours=16))

    def test_overlaps(self):
        self.assertTrue(pr.overlaps((0, 0, 10, 10), [(5, 5, 20, 20)]))
        self.assertFalse(pr.overlaps((0, 0, 10, 10), [(10, 0, 20, 10), (0, 10, 10, 20)]))
        self.assertFalse(pr.overlaps((0, 0, 10, 10), []))

    def test_scaling_in_report(self):
        dpi = {"runner": "per-monitor aware v2", "monitor_dpi": 120, "system_dpi": 120, "game": "unaware",
               "game_source": "no DPI compatibility layer, no manifest", "scale": 1.25,
               "game_work_area": [0, 0, 3072, 1688]}
        layout = {"work_area": [0, 0, 3840, 2110], "frame": [16, 39], "fits": True, "dpi": dpi}
        text, data, _ = pr.build_report([], 4, 70.0, 65.0, layout=layout)
        self.assertIn("display scaling: runner per-monitor aware v2; primary monitor 120 dpi (125%)", text)
        self.assertIn("1.25 physical pixels per game pixel", text)
        self.assertEqual(data["layout"]["dpi"]["scale"], 1.25)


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

    def test_timeline_and_layout_in_report(self):
        timeline = pr.Timeline(origin=100.0)
        timeline.add("process found: pid 7", 101.5)
        timeline.add("launch", 100.0)
        self.assertEqual(timeline.items(), [(0.0, "launch"), (1.5, "process found: pid 7")])
        self.assertEqual(pr.format_timeline(timeline.items())[1], "    1.5 s  process found: pid 7")
        results = [self.result("demo-2", "no-window", timeline=[list(e) for e in timeline.items()])]
        layout = {"work_area": [0, 0, 1024, 728], "frame": [20, 43], "fits": True, "warnings": ["tile 3 off"]}
        text, data, status = pr.build_report(results, 4, 70.0, 65.0, layout=layout)
        self.assertEqual(status, 1)
        self.assertIn("work area [0, 0, 1024, 728]", text)
        self.assertIn("layout warning: tile 3 off", text)
        self.assertIn("    1.5 s  process found: pid 7", text)
        self.assertEqual(data["layout"]["work_area"], [0, 0, 1024, 728])

    def test_unfinished_run_and_runner_error_fail(self):
        text, data, status = pr.build_report([self.result("demo-0")], 4, 70.0, 65.0, complete=False,
                                             total_cases=29)
        self.assertEqual(status, 1)
        self.assertIn("RUN NOT FINISHED: 1 of 29", text)
        self.assertFalse(data["complete"])
        text, data, status = pr.build_report([self.result("demo-0")], 4, 70.0, 65.0, runner_error="Traceback\nboom")
        self.assertEqual(status, 1)
        self.assertIn("RUNNER ERROR", text)

    def test_save_change_fails_the_run(self):
        text, data, status = pr.build_report([self.result("demo-0")], 1, 70.0, 65.0,
                                             save_changes=["changed Saved Games\\GameSave"])
        self.assertEqual(status, 1)
        self.assertIn("SAVE FOLDER CHANGED", text)
        self.assertEqual(data["save_changes"], ["changed Saved Games\\GameSave"])


class OutcomeDecisionTests(unittest.TestCase):
    """How a copy's end is judged (no processes; see EndOfRunReplayTests for
    the runner itself)."""

    EXITAFTER = {"exit": "exitafter", "crash": None}

    def test_window_missing_only_before_any_window(self):
        self.assertFalse(pr.window_missing(False, 10.0, 45.0))
        self.assertTrue(pr.window_missing(False, 45.0, 45.0))
        # race-0-track-4: window found at 0.7 s, closed at 65.6 s while the
        # copy ended itself; that is not "stuck in start-up".
        self.assertFalse(pr.window_missing(True, 65.6, 45.0))

    def test_exit_outcome(self):
        self.assertEqual(pr.exit_outcome(0, self.EXITAFTER, True), ("ok", ""))
        # The runner's own TerminateProcess leaves code 1: never a pass.
        self.assertEqual(pr.exit_outcome(1, self.EXITAFTER, True)[0], "exit")
        # Without the hooks the log is not read.
        self.assertEqual(pr.exit_outcome(0, self.EXITAFTER, False)[0], "exit")
        self.assertEqual(pr.exit_outcome(0, {"exit": "process", "crash": None}, True)[0], "exit")
        self.assertEqual(pr.exit_outcome(0, None, True)[0], "exit")
        self.assertEqual(pr.exit_outcome(0xC0000005, {"exit": None, "crash": {"code": "0xc0000005"}}, True),
                         ("crash", None))
        outcome, detail = pr.exit_outcome(0xC0000005, None, False)
        self.assertEqual(outcome, "crash")
        self.assertIn("0xc0000005", detail)
        self.assertIn("code 3", pr.exit_outcome(3, None, False)[1])

    def test_settled_outcome(self):
        # Stopped as no-window or stalled, but the copy had ended itself.
        self.assertEqual(pr.settled_outcome("no-window", 0, self.EXITAFTER, True), "ok")
        self.assertEqual(pr.settled_outcome("stalled", 0, self.EXITAFTER, True), "ok")
        # Still running, killed by the runner (code 1), or no exit line: stays.
        self.assertEqual(pr.settled_outcome("no-window", None, self.EXITAFTER, True), "no-window")
        self.assertEqual(pr.settled_outcome("stalled", 1, self.EXITAFTER, True), "stalled")
        self.assertEqual(pr.settled_outcome("no-window", 0, {"exit": None, "crash": None}, True), "no-window")
        self.assertEqual(pr.settled_outcome("no-window", 0, self.EXITAFTER, False), "no-window")
        # Outcomes from the copy itself are never overruled.
        for outcome in ("guard", "dialog", "crash", "exit", "aborted"):
            self.assertEqual(pr.settled_outcome(outcome, 0, self.EXITAFTER, True), outcome)

    def test_describe_terminate(self):
        self.assertEqual(pr.describe_terminate(True, 0, False), "TerminateProcess called")
        self.assertIsNone(pr.describe_terminate(False, 5, True))
        text = pr.describe_terminate(False, pr.ERROR_ACCESS_DENIED, False)
        self.assertNotIn("failed", text)
        self.assertIn("already ending", text)
        self.assertIn("failed: error 6", pr.describe_terminate(False, 6, False))


class ReplayDesktop:
    """A Desktop whose process and window are set by the test."""

    def __init__(self):
        self.exited, self.code, self.window = False, 259, None

    def has_exited(self, process):
        return self.exited

    def exit_code(self, process):
        return self.code

    def terminate(self, process):
        return (False, 5) if self.exited or self.code != 259 else (True, 0)

    def close(self, process):
        pass

    def is_window(self, hwnd):
        return hwnd == self.window

    def main_window(self, hwnds):
        return hwnds[0] if hwnds else None

    def window_rect(self, hwnd):
        return (1, 1, 657, 520)

    def client_rect(self, hwnd):
        return (9, 32, 649, 512)

    def move_async(self, hwnd, x, y):
        return True

    def minimize_async(self, hwnd):
        return True

    def dialog_text(self, hwnds):
        return None


class EndOfRunReplayTests(unittest.TestCase):
    """The runner's steps for race-0-track-4 of the first hooked run: window
    found at 0.7 s, the race ran its 65 s, the copy closed its window and
    then ended itself; reported 'no-window' and 'TerminateProcess failed:
    error 5'."""

    def setUp(self):
        self.out = tempfile.mkdtemp(prefix="lr2-parallel-replay-")

    def tearDown(self):
        shutil.rmtree(self.out, ignore_errors=True)

    def replay(self, exit_line, code, exited_before_step):
        args = argparse.Namespace(out=self.out, extra_args="", shots="10,30,60", seconds=65.0, window_timeout=45.0,
                                  capture_timeout=5.0, no_debugger=True, map=None, allow_frozen=False, hooks=True)
        cases = [("race-0-track-4", "/race 0 /track 4 /autodrive")]
        args.case_order = cases
        desktop = ReplayDesktop()
        runner = pr.Runner(desktop, args, cases, [(1, 1, 640, 480)], launcher=None)
        instance = pr.Instance(cases[0][0], cases[0][1], 0, (1, 1, 640, 480), self.out, "", runner.hooks)
        instance.started = time.time() - 0.7
        instance.timeline = pr.Timeline(instance.started)
        instance.state, instance.pid, instance.process = "running", 4242, 1
        runner.active.append(instance)
        runner.free_slots.remove(0)
        with open(instance.test_log, "w") as log:
            log.write("t=0.00 event=start pid=4242 exitafter=65.00\n")
        desktop.window = 0x4E8406E
        runner.by_pid = {4242: [desktop.window]}
        runner.step(instance)
        self.assertTrue(instance.window_seen)
        # 65 s later: the window is gone before the process has ended.
        instance.started -= 65.0
        with open(instance.test_log, "a") as log:
            log.write("t=64.00 gc=4 race=2 lap=1 place=1\n")
            log.write(exit_line)
        desktop.window, runner.by_pid = None, {}
        if exited_before_step:
            desktop.exited, desktop.code = True, code
        runner.step(instance)
        if not exited_before_step:
            self.assertEqual(instance.state, "running")  # waits for the exit, no 'no-window'
            desktop.exited, desktop.code = True, code
            runner.step(instance)
        for _ in range(3):
            if instance.state != "done":
                runner.step(instance)
        self.assertEqual(instance.state, "done")
        return runner.results[0], "\n".join(text for _, text in instance.timeline.items())

    def test_window_closed_then_exitafter_is_ok(self):
        result, timeline = self.replay("t=65.00 event=exit reason=exitafter\n", 0, exited_before_step=False)
        self.assertEqual(result["outcome"], "ok", timeline)
        self.assertIn("window 0x4e8406e gone", timeline)
        self.assertNotIn("no-window", timeline)
        self.assertNotIn("TerminateProcess failed", timeline)

    def test_exit_in_the_same_step(self):
        result, timeline = self.replay("t=65.00 event=exit reason=exitafter\n", 0, exited_before_step=True)
        self.assertEqual(result["outcome"], "ok", timeline)

    def test_early_exit_still_fails(self):
        result, timeline = self.replay("t=64.50 event=exit reason=process device=1\n", 0, exited_before_step=False)
        self.assertEqual(result["outcome"], "exit", timeline)

    def test_no_window_ever_is_still_no_window(self):
        args = argparse.Namespace(out=self.out, extra_args="", shots="10", seconds=65.0, window_timeout=45.0,
                                  capture_timeout=5.0, no_debugger=True, map=None, allow_frozen=False, hooks=True)
        cases = [("demo-0", "/demo 0")]
        args.case_order = cases
        desktop = ReplayDesktop()
        runner = pr.Runner(desktop, args, cases, [(1, 1, 640, 480)], launcher=None)
        instance = pr.Instance("demo-0", "/demo 0", 0, (1, 1, 640, 480), self.out, "", runner.hooks)
        instance.started = time.time() - 46.0
        instance.timeline = pr.Timeline(instance.started)
        instance.state, instance.pid, instance.process = "running", 4243, 1
        runner.active.append(instance)
        runner.step(instance)
        self.assertEqual((instance.state, instance.outcome), ("stopping", "no-window"))


# ---------------------------------------------------------------------------
# Process handling, with stand-ins for the game (tests/parallel_standin.py)

STANDIN = str(Path(__file__).resolve().parent / "parallel_standin.py")
# A venv's python.exe starts the real interpreter as a child process, whose
# pid and window would not match; start the base interpreter directly.
BASE_PYTHON = getattr(sys, "_base_executable", sys.executable)
CREATE_SUSPENDED = 0x4


def png_size(path):
    with open(path, "rb") as f:
        return struct.unpack(">II", f.read(24)[16:24])


def can_run_standins():
    if sys.platform != "win32" or struct.calcsize("P") != 8:
        return False
    try:
        import tkinter  # noqa: F401
    except ImportError:
        return False
    return True


class StandinLauncher:
    """Starts parallel_standin.py per case instead of the game. Behaviour by
    case name: "suspended" is created suspended (stuck before any window,
    as the copies at 0 s CPU in the first run); "frozen" is suspended once
    its window is up (as a copy held by a debug event: calls that wait for
    its window thread never return); "crash" and "exit" end after 2 s."""

    def __init__(self, desktop):
        self.d = desktop
        self.processes = []

    def start(self, instance):
        kind = instance.name.split("-")[0]
        command = [BASE_PYTHON, STANDIN, "--x", str(instance.tile[0]), "--y", str(instance.tile[1]), "--active-only"]
        if kind == "crash":
            command += ["--crash-after", "2"]
        elif kind == "exit":
            command += ["--exit-after", "2"]
        process = subprocess.Popen(command, creationflags=CREATE_SUSPENDED if kind == "suspended" else 0)
        self.processes.append(process)
        instance.standin = process
        if kind == "frozen":
            threading.Thread(target=self.freeze_when_shown, args=(process.pid,), daemon=True).start()

    def freeze_when_shown(self, pid):
        ntdll = self.d.ctypes.WinDLL("ntdll")
        ntdll.NtSuspendProcess.argtypes = [self.d.wintypes.HANDLE]
        until = time.time() + 20
        while time.time() < until:
            by_pid, _ = self.d.windows()
            if by_pid.get(pid):
                time.sleep(0.5)
                process = self.d.open_process(pid)
                ntdll.NtSuspendProcess(process)
                self.d.close(process)
                return
            time.sleep(0.1)

    def poll(self, instance, claimed):
        return "pid", instance.standin.pid

    def abandon(self, instance, claimed):
        instance.standin.kill()

    def cleanup(self):
        for process in self.processes:
            if process.poll() is None:
                process.kill()


def blocking_capture_desktop():
    """A Desktop whose screenshots begin with a plain PrintWindow: that call
    sends WM_PRINT and waits for the window's thread, so it never returns
    for a frozen window (as SetWindowPos did for the frozen game copies;
    PW_RENDERFULLCONTENT fails at once for a suspended Tk window instead,
    which would not test the limit)."""

    class BlockingCaptureDesktop(pr.Desktop):
        def capture(self, hwnd, path, cancelled=lambda: False, scale=1.0, note=lambda text: None,
                    began=lambda: None):
            memory = self.gdi32.CreateCompatibleDC(None)
            self.user32.PrintWindow(hwnd, memory, 0)
            self.gdi32.DeleteDC(memory)
            return pr.Desktop.capture(self, hwnd, path, cancelled, scale, note, began)

    return BlockingCaptureDesktop()


@unittest.skipUnless(can_run_standins(), "needs Windows, 64-bit Python and tkinter")
class ProcessHandlingTests(unittest.TestCase):
    """The runner with stand-in copies on the real desktop. The limits are
    generous so that a loaded PC (a build, other copies of the game) does not
    fail them: a stand-in (python.exe + Tk) can take several seconds to show
    its window. What depends on the desktop itself (another program going
    fullscreen, a window covering a tile, Windows refusing to bring a copy to
    the front) is checked only when the run saw no such disturbance; the
    process handling is checked every time."""

    SECONDS = 16.0
    WINDOW_TIMEOUT = 10.0    # the 'suspended' copy's limit; the others show a window well before
    SHOTS = "4,8,12"         # at least two after WINDOW_TIMEOUT, one after a frozen copy froze
    CAPTURE_TIMEOUT = 3.0

    def setUp(self):
        self.out = tempfile.mkdtemp(prefix="lr2-parallel-test-")
        self.desktop = blocking_capture_desktop()
        self.launcher = StandinLauncher(self.desktop)

    def tearDown(self):
        self.launcher.cleanup()
        shutil.rmtree(self.out, ignore_errors=True)

    def run_cases(self, names, jobs, deadline_seconds=120.0, seconds=None):
        seconds = seconds or self.SECONDS
        args = argparse.Namespace(out=self.out, extra_args="", shots=self.SHOTS, seconds=seconds,
                                  window_timeout=self.WINDOW_TIMEOUT, capture_timeout=self.CAPTURE_TIMEOUT,
                                  no_debugger=False, map=None, allow_frozen=False)
        cases = [(name, "/demo 0") for name in names]
        args.case_order = cases
        monitors = self.desktop.monitors()
        frame = (16, 39)
        # The stand-ins (Tk in python.exe) are DPI-unaware, as the game without
        # a compatibility layer: Windows scales them by the monitor's scale.
        self.dpi_at_start = self.desktop.monitor_dpi()
        self.scale = pr.game_scale("unaware", *self.dpi_at_start)
        tiles, _, _ = pr.plan_layout(jobs, self.desktop.work_area(monitors), frame, (320, 240), self.scale)
        runner = pr.Runner(self.desktop, args, cases, tiles, self.launcher, monitors, frame, self.scale)
        self.runner = runner

        def write(results, complete, save_changes=()):
            text, data, status = pr.build_report(list(results), jobs, time.time() - started, seconds,
                                                 complete=complete, runner_error=runner.error,
                                                 total_cases=len(cases))
            with open(os.path.join(self.out, "report.json"), "w", encoding="utf-8") as f:
                json.dump(data, f)
            return text, status

        runner.on_result = write
        started = time.time()
        try:
            results = runner.run(started + deadline_seconds)
        finally:
            write(runner.results, True)
        elapsed = time.time() - started
        with open(os.path.join(self.out, "report.json"), encoding="utf-8") as f:
            report = json.load(f)
        self.assertIsNone(runner.error)
        return {result["name"]: result for result in results}, report, elapsed

    def assert_all_gone(self):
        for process in self.launcher.processes:
            self.assertIsNotNone(process.poll(), "stand-in pid %d still running" % process.pid)

    def timeline_text(self, result):
        return "\n".join(text for _, text in result["timeline"])

    def desktop_disturbance(self, result):
        """Why the desktop kept the runner from seeing a copy's picture, or
        '' when it did not: the monitors or their scale changed during the
        run, or a shot was not a plain screen-area copy (covered, blank
        because Windows did not let the copy become the active window, or a
        fallback method)."""
        if self.runner.display_changes:
            return self.runner.display_changes[0]
        if self.desktop.monitor_dpi() != self.dpi_at_start:
            return "the display scale changed during the run"
        method = result["capture_method"] or ""
        if not method or any(not part.startswith("screen area x") for part in method.split(", ")):
            return "capture methods %r" % method
        return ""

    def test_stuck_frozen_crashing_and_normal_copies(self):
        names = ["normal", "suspended", "frozen", "crash", "exit"]
        results, report, elapsed = self.run_cases(names, jobs=5)
        self.assert_all_gone()
        self.assertEqual(sorted(results), sorted(names))
        # Every case ended near its limit even with a frozen copy beside it.
        # A frozen copy's hung screenshot is given up LOCK_WAIT plus the
        # capture timeout after it was asked for; then END_WAIT at most.
        hung_limit = max(self.SECONDS, max(float(t) for t in self.SHOTS.split(","))
                         + pr.LOCK_WAIT + self.CAPTURE_TIMEOUT)
        self.assertLess(elapsed, hung_limit + pr.END_WAIT + 10)
        for result in results.values():
            self.assertLessEqual(result["seconds"], hung_limit + 10, result)
            self.assertTrue(os.path.exists(os.path.join(self.out, result["name"], "timeline.txt")))

        normal = results["normal"]
        self.assertEqual(normal["outcome"], "ok", normal)
        self.assertTrue(normal["killed"])
        self.assertIn("debugger attached", self.timeline_text(normal))
        self.assertIn("game window", self.timeline_text(normal))
        self.assertGreaterEqual(len(normal["screenshots"]), 3)
        self.assertGreater(normal["debug_events"].get("load-dll", 0), 0)
        self.assertIsNotNone(normal["measured_scale"])
        # A scale other than the planned one is always reported.
        if abs(normal["measured_scale"] - self.scale) > 0.03 * self.scale:
            self.assertTrue(any("layout assumed" in warning for warning in normal["warnings"]), normal)
        disturbed = self.desktop_disturbance(normal)
        if not disturbed:
            # Uncovered: quick_test's screen-area copy, in physical pixels.
            self.assertEqual(normal["picture"], "yes", normal)
            self.assertAlmostEqual(normal["measured_scale"], self.scale, delta=0.03)
            self.assertFalse(any("layout assumed" in warning for warning in normal["warnings"]),
                             normal["warnings"])
            width, height = png_size(normal["screenshots"][0])
            self.assertAlmostEqual(width, 320 * self.scale, delta=2)
            self.assertAlmostEqual(height, 240 * self.scale, delta=2)
        else:
            # The pictures are what the desktop allowed: they must still not
            # look frozen, and a run without a usable picture is reported.
            print("ProcessHandlingTests: picture checks relaxed: %s" % disturbed)
            self.assertIn(normal["picture"], ("yes", "unknown"), normal)
            if normal["picture"] == "unknown":
                self.assertTrue(normal["warnings"], normal)

        suspended = results["suspended"]
        self.assertIn(suspended["outcome"], ("no-window", "no-attach"), suspended)
        self.assertTrue(suspended["killed"])
        self.assertLess(suspended["seconds"], self.WINDOW_TIMEOUT + 6)

        frozen = results["frozen"]
        self.assertEqual(frozen["outcome"], "ok", frozen)
        self.assertTrue(frozen["killed"])
        self.assertTrue(any("did not return" in warning for warning in frozen["warnings"]), frozen)

        crash = results["crash"]
        self.assertEqual(crash["outcome"], "crash", crash)
        self.assertIn("access violation", crash["detail"])

        exit_case = results["exit"]
        self.assertEqual(exit_case["outcome"], "exit", exit_case)
        self.assertIn("code 3", exit_case["detail"])

        self.assertEqual(len(report["cases"]), 5)
        self.assertTrue(report["complete"])

    def test_queue_and_overall_deadline(self):
        # Two slots, frozen copies first: the queue still moves, and the
        # overall deadline ends whatever runs and writes the report.
        # The frozen pair ends after about `seconds` (their hung shots are
        # given up by then), so 'normal' starts then and runs `seconds`; the
        # deadline lies halfway, with room for a slow PC on both sides.
        seconds = 24.0
        frozen_end = max(seconds, max(float(t) for t in self.SHOTS.split(",")) + pr.LOCK_WAIT
                         + self.CAPTURE_TIMEOUT)
        deadline = frozen_end + 0.5 * seconds
        names = ["frozen", "frozen-b", "normal", "normal-b", "normal-c"]
        results, report, elapsed = self.run_cases(names, jobs=2, deadline_seconds=deadline, seconds=seconds)
        self.assert_all_gone()
        self.assertLess(elapsed, deadline + pr.END_WAIT + 5)
        self.assertEqual(results["frozen"]["outcome"], "ok", results["frozen"])
        self.assertEqual(results["frozen-b"]["outcome"], "ok", results["frozen-b"])
        self.assertEqual(results["normal"]["outcome"], "aborted", results["normal"])
        self.assertEqual(results["normal-c"]["outcome"], "not-run", results["normal-c"])
        self.assertEqual(len(report["cases"]), 5)


HOOKED_STANDIN = str(Path(__file__).resolve().parent / "hooked_standin.py")


class HookedStandinLauncher(pr.HookLauncher):
    """Starts hooked_standin.py (no window, a test log and BMP shots like the
    rebuild with the test hooks); found by the pid in its log, as the game."""

    def __init__(self, desktop, seconds, shots):
        self.d, self.seconds, self.shots = desktop, seconds, shots
        self.processes = []

    def start(self, instance):
        kind = instance.name.split("-")[0]
        process = subprocess.Popen([BASE_PYTHON, HOOKED_STANDIN, instance.temp, kind, str(self.seconds), self.shots])
        self.processes.append(process)

    def cleanup(self):
        for process in self.processes:
            if process.poll() is None:
                process.kill()


@unittest.skipUnless(sys.platform == "win32" and struct.calcsize("P") == 8, "needs Windows and 64-bit Python")
class HookedRunnerTests(unittest.TestCase):
    SECONDS = 4.0

    def setUp(self):
        self.out = tempfile.mkdtemp(prefix="lr2-parallel-hooked-")
        self.desktop = pr.Desktop()
        self.launcher = HookedStandinLauncher(self.desktop, self.SECONDS, "1,2")
        self.grace = pr.HOOK_GRACE
        pr.HOOK_GRACE = 4.0

    def tearDown(self):
        pr.HOOK_GRACE = self.grace
        self.launcher.cleanup()
        shutil.rmtree(self.out, ignore_errors=True)

    def test_outcomes_from_the_test_log(self):
        names = ["normal", "crash", "guard", "hang"]
        args = argparse.Namespace(out=self.out, extra_args="", shots="1,2", seconds=self.SECONDS,
                                  window_timeout=60.0, capture_timeout=2.0, no_debugger=False, map=None,
                                  allow_frozen=False, hooks=True)
        cases = [(name, "/demo 0") for name in names]
        args.case_order = cases
        tiles = [(1, 1, 320, 240)] * len(names)
        runner = pr.Runner(self.desktop, args, cases, tiles, self.launcher, [], (16, 39), 1.0)
        started = time.time()
        results = {result["name"]: result for result in runner.run(started + 60)}
        elapsed = time.time() - started
        self.assertLess(elapsed, self.SECONDS + pr.HOOK_GRACE + pr.END_WAIT + 10)
        normal = results["normal"]
        self.assertEqual(normal["outcome"], "ok", normal)
        self.assertEqual(normal["picture"], "yes")
        self.assertEqual(len(normal["screenshots"]), 3)
        self.assertTrue(all(path.endswith(".png") and os.path.exists(path) for path in normal["screenshots"]))
        self.assertIn("race states 2, lap 1, place 3", normal["progress"])
        self.assertEqual(normal["capture_method"], "in-game capture x3")
        self.assertEqual(results["crash"]["outcome"], "crash", results["crash"])
        self.assertIn("0xc0000005", results["crash"]["detail"])
        self.assertEqual(results["guard"]["outcome"], "guard", results["guard"])
        self.assertEqual(results["hang"]["outcome"], "stalled", results["hang"])
        for process in self.launcher.processes:
            self.assertIsNotNone(process.poll(), "stand-in pid %d still running" % process.pid)


if __name__ == "__main__":
    unittest.main()
