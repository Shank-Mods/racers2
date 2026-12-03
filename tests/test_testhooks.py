from pathlib import Path
import os
import re
import shutil
import struct
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "fork"))
import keyscript
import parallel_regression as pr
import testhooks

HOOKS_CPP = ROOT / "LEGO Racers 2" / "src" / "core" / "debug" / "forktesthooks.cpp"

SAMPLE_LOG = """t=0.00 event=start pid=4242 exitafter=65.00 capture="C:\\t\\shots" captures=3 every=0.00
t=0.00 event=inputscript events=4 bad=0
t=1.40 real=1.40 fps=0.0 loops=0.7 sim=0 simrate=30 paused=0 gc=0 req=-1 window=background scenes=0/0 storage=0 device=ok
t=5.00 event=key at=5.00 code=0x1c down=1
t=5.01 event=capture file="C:\\t\\shots\\shot-0005.00s.bmp" size=630x447
t=6.00 real=6.00 fps=80.0 sim=29 gc=4 req=-1 window=background scenes=80/80 storage=1 device=lost menu=1 race=1 racetime=0.97 lap=0 laps=2 place=1
t=7.00 real=7.00 fps=70.0 sim=59 gc=4 req=-1 window=background scenes=70/70 storage=1 device=ok menu=1 race=2 racetime=1.97 lap=1 laps=2 place=2
t=7.50 event=capture file="C:\\t\\shots\\shot-0007.00s.bmp" size=630x447
t=7.50 event=capture file="C:\\t\\shots\\end.bmp" size=630x447
t=7.50 event=exit reason=exitafter
"""


def write_bmp(path, pixel, width=40, height=30, bits=24, top_down=False):
    step = bits // 8
    stride = (width * step + 3) & ~3
    rows = []
    for y in range(height):
        row = b"".join(bytes(pixel(x, y)) + (b"\0" if step == 4 else b"") for x in range(width))
        rows.append(row + b"\0" * (stride - len(row)))
    if not top_down:
        rows.reverse()
    data = b"".join(rows)
    header = struct.pack("<2sIHHI", b"BM", 54 + len(data), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, width, -height if top_down else height, 1, bits, 0, 0, 0, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(header + info + data)


class LogTests(unittest.TestCase):
    def test_hook_arguments(self):
        self.assertEqual(testhooks.hook_arguments([10, 30.5, 60], exit_after=65),
                         "/testlog test.log /capture shots 10,30.5,60 /exitafter 65")
        self.assertEqual(testhooks.hook_arguments(every=5, script=True),
                         "/testlog test.log /capture shots every:5 /inputscript keys.txt")
        self.assertEqual(testhooks.hook_arguments(), "/testlog test.log")
        # The end frame needs a capture folder even without timed shots.
        self.assertEqual(testhooks.hook_arguments(exit_after=20),
                         "/testlog test.log /capture shots every:0 /exitafter 20")

    def test_parse_line(self):
        entry = testhooks.parse_line('t=5.01 event=capture file="C:\\a b\\x.bmp" size=630x447')
        self.assertEqual(entry, {"t": "5.01", "event": "capture", "file": "C:\\a b\\x.bmp", "size": "630x447"})

    def test_summarize(self):
        summary = testhooks.summarize([testhooks.parse_line(l) for l in SAMPLE_LOG.splitlines()])
        self.assertEqual(summary["pid"], 4242)
        self.assertEqual(summary["exit"], "exitafter")
        self.assertEqual(summary["keys"], 1)
        self.assertEqual(summary["states"], 3)
        self.assertEqual(summary["race_states"], ["1", "2"])
        self.assertEqual(summary["max_lap"], 1)
        self.assertEqual(summary["drawn_frames"], 150)
        self.assertTrue(summary["device_lost"])
        self.assertAlmostEqual(summary["last_time"], 7.5)
        self.assertEqual(summary["last"]["place"], "2")
        self.assertEqual(len(summary["captures"]), 3)
        self.assertIsNone(summary["guard"])
        self.assertIsNone(summary["crash"])

    def test_distinct_frames(self):
        summary = testhooks.summarize([testhooks.parse_line(l) for l in SAMPLE_LOG.splitlines()])
        self.assertEqual(testhooks.distinct_frames(summary["captures"]),
                         ["C:\\t\\shots\\shot-0005.00s.bmp", "C:\\t\\shots\\shot-0007.00s.bmp"])

    def test_read_log_missing_file(self):
        self.assertEqual(testhooks.read_log(os.path.join(tempfile.gettempdir(), "no-such-lr2-log.txt")), [])

    def test_crash_and_guard(self):
        entries = [testhooks.parse_line(l) for l in (
            "t=3.00 event=guard addr=0x0040e8e0",
            "t=4.00 event=crash code=0xc0000005 addr=0x00412345 access=write target=0x00000010 "
            "stack=00412345,00401000,00402000")]
        summary = testhooks.summarize(entries)
        self.assertEqual(summary["guard"], "0x0040e8e0")
        text = testhooks.crash_log_text(summary["crash"])
        self.assertIn("stack: 00412345 00401000 00402000", text)
        self.assertIn("0xc0000005", text)

    def test_describe_state(self):
        self.assertEqual(testhooks.describe_state({"gc": "4", "race": "2", "lap": "1", "t": "3"}),
                         "gc 4, race 2, lap 1")


class BitmapTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix="lr2-testhooks-")

    def tearDown(self):
        shutil.rmtree(self.folder, ignore_errors=True)

    def path(self, name):
        return os.path.join(self.folder, name)

    def test_read_bmp_orientation_and_depth(self):
        for bits, top_down in ((24, False), (32, False), (24, True)):
            path = self.path("p%d%d.bmp" % (bits, top_down))
            write_bmp(path, lambda x, y: (x, y, 7), width=5, height=3, bits=bits, top_down=top_down)
            width, height, rows = testhooks.read_bmp(path)
            self.assertEqual((width, height), (5, 3))
            self.assertEqual(rows[0][:6], bytes([0, 0, 7, 1, 0, 7]), (bits, top_down))  # top row, B G R
            self.assertEqual(rows[2][:3], bytes([0, 2, 7]))

    def test_blank_and_changed(self):
        black = self.path("black.bmp")
        write_bmp(black, lambda x, y: (0, 0, 0))
        red = self.path("red.bmp")
        write_bmp(red, lambda x, y: (0, 0, 200) if x < 20 else (0, 200, 0))
        red_again = self.path("red2.bmp")
        write_bmp(red_again, lambda x, y: (0, 0, 200) if x < 20 else (0, 200, 0))
        blue = self.path("blue.bmp")
        write_bmp(blue, lambda x, y: (200, 0, 0) if y < 15 else (0, 0, 90))
        self.assertTrue(testhooks.is_blank(black))
        self.assertFalse(testhooks.is_blank(red))
        self.assertEqual(testhooks.picture_changed([red, red_again]), "no")
        self.assertEqual(testhooks.picture_changed([red, black, blue]), "yes")  # blank shots are skipped
        self.assertEqual(testhooks.picture_changed([red, black]), "unknown")
        self.assertEqual(testhooks.picture_changed([self.path("missing.bmp"), red]), "unknown")

    def test_png(self):
        source = self.path("s.bmp")
        write_bmp(source, lambda x, y: (10, 20, 30), width=3, height=2)
        target = self.path("s.png")
        testhooks.bmp_to_png(source, target)
        with open(target, "rb") as f:
            data = f.read()
        self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
        self.assertEqual(struct.unpack(">II", data[16:24]), (3, 2))
        idat = data.index(b"IDAT")
        length = struct.unpack(">I", data[idat - 4:idat])[0]
        raw = zlib.decompress(data[idat + 4:idat + 4 + length])
        self.assertEqual(raw[:4], bytes([0, 30, 20, 10]))  # filter byte, then R G B

    def test_shot_files_order(self):
        os.makedirs(self.path("shots"))
        for name in ("end.bmp", "shot-0030.00s.bmp", "shot-0005.00s.bmp", "notes.txt"):
            open(os.path.join(self.path("shots"), name), "w").close()
        names = [os.path.basename(p) for p in testhooks.shot_files(self.folder)]
        self.assertEqual(names, ["shot-0005.00s.bmp", "shot-0030.00s.bmp", "end.bmp"])

    def test_exe_supports_hooks(self):
        exe = self.path("game.exe")
        with open(exe, "wb") as f:
            f.write(b"MZ...\0/testlog\0.../inputscript\0")
        self.assertTrue(testhooks.exe_supports_hooks(exe))
        with open(exe, "wb") as f:
            f.write(b"MZ...\0/renderinactive\0")
        self.assertFalse(testhooks.exe_supports_hooks(exe))
        self.assertFalse(testhooks.exe_supports_hooks(self.path("missing.exe")))


class GameSideTests(unittest.TestCase):
    def test_key_names_match_keyscript(self):
        """The game's /inputscript key table (forktesthooks.cpp) names the
        same codes as keyscript.py."""
        text = HOOKS_CPP.read_text(encoding="utf-8")
        table = dict((name, int(code, 16)) for name, code in re.findall(r'\{"(\w+)", (0x[0-9a-f]+)\}', text))
        self.assertGreater(len(table), 30)
        for name, code in table.items():
            self.assertEqual(keyscript.KEYS.get(name), code, name)
        named = {name for name in keyscript.KEYS if len(name) > 1 and not re.match(r"F\d+$", name)}
        self.assertEqual(named - set(table), set())

    def test_comments_and_numpad(self):
        events = keyscript.parse("# player 2\n2:tap NUMPAD8 1; # not a step\n3:press 0x48")
        self.assertEqual(events, [(2.0, 0x48, True), (3.0, 0x48, False), (3.0, 0x48, True)])


class ParallelHookTests(unittest.TestCase):
    def test_split_input_script(self):
        self.assertEqual(pr.split_input_script("/demo 1"), ("/demo 1", None))
        self.assertEqual(pr.split_input_script("/InputScript keys/a.keys /race 1"), ("/race 1", "keys/a.keys"))
        self.assertEqual(pr.split_input_script("/race 1 /inputscript"), ("/race 1", ""))

    def test_check_case_with_scripts(self):
        self.assertIn("test hooks", pr.check_case("/inputscript a.keys"))
        self.assertIsNone(pr.check_case("/inputscript a.keys", hooks=True))
        self.assertIsNone(pr.check_case("/race 1 /inputscript a.keys", hooks=True))  # no /autodrive needed
        self.assertIn("file name", pr.check_case("/inputscript", hooks=True))
        self.assertIn("/foyer", pr.check_case("/foyer /inputscript a.keys", hooks=True))
        for option in ("/testlog x", "/capture d 5", "/exitafter 3"):
            self.assertIn("runner", pr.check_case("/demo 1 " + option, hooks=True))
        self.assertIn("autodrive", pr.check_case("/race 2", hooks=True))

    def test_game_arguments_with_hooks(self):
        hooks = {"shot_times": [10.0, 30.0, 60.0], "seconds": 65.0}
        line = pr.game_arguments("/race 4 /track 5 /autodrive", (1, 1, 424, 318), "/nomusic", hooks)
        self.assertTrue(line.startswith("/race 4 /track 5 /autodrive /nomusic /allowmultiple"))
        self.assertTrue(line.endswith("/testlog test.log /capture shots 10,30,60 /exitafter 65"))
        self.assertLessEqual(len(line), pr.HOOKED_LINE_LIMIT)
        line = pr.game_arguments("/inputscript tools/fork/keys/x.keys", (1, 1, 424, 318), "", hooks)
        self.assertNotIn("tools/fork", line)
        self.assertTrue(line.endswith("/inputscript keys.txt /exitafter 65"))
        self.assertEqual(pr.game_arguments("/demo 1", (1, 1, 424, 318)),
                         "/demo 1 /allowmultiple /renderinactive /nomovies /windowed /width 424 /height 318 "
                         "/windowx 1 /windowy 1")

    def test_hooked_progress(self):
        summary = testhooks.summarize([testhooks.parse_line(l) for l in SAMPLE_LOG.splitlines()])
        self.assertEqual(pr.hooked_progress(summary), "race states 1-2, lap 1, place 2, 1 key events, 8 test s")
        menu = testhooks.summarize([testhooks.parse_line("t=9.00 gc=0 menu=27 menudepth=3")])
        self.assertEqual(pr.hooked_progress(menu), "menu 27, 9 test s")

    def test_progress_in_report(self):
        result = {"name": "a", "arguments": "/demo 1", "outcome": "ok", "seconds": 66.0, "picture": "yes",
                  "progress": "race states 1-3, lap 1", "warnings": ["w"], "screenshots": []}
        text, _, status = pr.build_report([result], 1, 70.0, 65.0)
        self.assertIn("race states 1-3, lap 1; w", text)
        self.assertEqual(status, 0)


class FatalExceptionTests(unittest.TestCase):
    """The runners stop on any fatal exception in the game's code, not only
    on access violations (a rare divide by zero while a race loads)."""

    def test_is_fatal(self):
        import quick_test as qt
        self.assertTrue(qt.is_fatal(0xC0000094, 0x00414312, 1))
        self.assertTrue(qt.is_fatal(0xC0000005, 0x00414312, 1))
        self.assertTrue(qt.is_fatal(0xC00000FD, 0x7FFE0000, 0))  # second chance anywhere
        self.assertFalse(qt.is_fatal(0xC0000094, 0x7FFE0000, 1))  # first chance in a DLL
        self.assertFalse(qt.is_fatal(0x80000003, 0x00414312, 1))  # breakpoint
        self.assertEqual(qt.exception_name(0xC0000094), "integer divide by zero")


class SaveDirTests(unittest.TestCase):
    """The private user folder (/savedir) must stay short: the game keeps the
    save and settings paths in 128-character buffers (a long --out folder
    overflowed one)."""

    def test_name_is_short_and_stable(self):
        deep = os.path.join(tempfile.gettempdir(), "x" * 150, "run-temp")
        name = testhooks.savedir_name(deep)
        self.assertEqual(name, testhooks.savedir_name(deep))
        self.assertNotEqual(name, testhooks.savedir_name(deep + "2"))
        self.assertRegex(name, r"^u[0-9a-f]{8}$")
        root = testhooks.savedir_root(name)
        self.assertLessEqual(len(root), testhooks.SAVEDIR_ROOT_LIMIT)
        save_path = os.path.join(root, "Games", "LEGO Racers 2", "Saved Games", "GameSave")
        self.assertLess(len(save_path), 128)

    def test_game_arguments_carry_the_name(self):
        hooks = {"shot_times": [10.0], "seconds": 65.0, "savedir": "u0123abcd"}
        line = pr.game_arguments("/demo 1", (1, 1, 424, 318), "", hooks)
        self.assertTrue(line.endswith("/exitafter 65 /savedir u0123abcd"))

    def test_hook_refuses_long_roots(self):
        source = (ROOT / "LEGO Racers 2" / "src" / "core" / "debug" / "forktesthooks.cpp").read_text()
        match = re.search(r"#define FORK_SAVEDIR_ROOT_LIMIT (\d+)", source)
        self.assertIsNotNone(match)
        self.assertEqual(int(match.group(1)), testhooks.SAVEDIR_ROOT_LIMIT)


if __name__ == "__main__":
    unittest.main()
