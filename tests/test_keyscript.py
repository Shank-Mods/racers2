from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "fork"))
import keyscript


class KeyScriptTests(unittest.TestCase):
    def test_hold_and_tap(self):
        events = keyscript.parse("5:hold UP 20; 8:tap space")
        self.assertEqual(events, [(5.0, 0xC8, True), (8.0, 0x39, True),
                                  (8.0 + keyscript.DEFAULT_TAP, 0x39, False), (25.0, 0xC8, False)])

    def test_press_release_and_newlines(self):
        events = keyscript.parse("1.5:press Left\n3:release LEFT;;")
        self.assertEqual(events, [(1.5, 0xCB, True), (3.0, 0xCB, False)])

    def test_tap_with_duration_and_codes(self):
        self.assertEqual(keyscript.parse("2:tap 0x1c 0.5"), [(2.0, 0x1C, True), (2.5, 0x1C, False)])
        self.assertEqual(keyscript.key_code("1"), 0x02)
        self.assertEqual(keyscript.key_code("a"), 0x1E)
        self.assertEqual(keyscript.key_code("esc"), 0x01)

    def test_equal_times_keep_script_order(self):
        events = keyscript.parse("4:release UP; 4:press DOWN")
        self.assertEqual(events, [(4.0, 0xC8, False), (4.0, 0xD0, True)])

    def test_errors(self):
        for bad in ("5 hold UP 2", "5:hold UP", "5:press UP 2", "5:tap NOPE", "x:tap UP"):
            with self.assertRaises(ValueError):
                keyscript.parse(bad)

    def test_empty(self):
        self.assertEqual(keyscript.parse(""), [])
        self.assertEqual(keyscript.parse(None), [])


if __name__ == "__main__":
    unittest.main()
