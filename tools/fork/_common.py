"""Shared paths for the fork helper scripts.

Every script runs from any directory: the repository root is found from this
file's location, and the original executable comes from reccmp-user.yml via
tools/originals.py (either supported release works).
"""
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "LEGO Racers 2", "src")
RECCMP = os.path.join(ROOT, "reccmp")
REPORT = os.path.join(ROOT, "build", "msvc", "reports", "LEGORACERS2.json")
REBUILT_EXE = os.path.join(ROOT, "build", "msvc", "LEGO Racers 2.exe")
PROGRESS = os.path.join(ROOT, "docs", "progress.md")
NAME_MAP = os.path.join(ROOT, "research", "ps2-symbols", "ps2-name-map.csv")

sys.path.insert(0, os.path.join(ROOT, "tools"))


def original_exe():
    import originals

    return str(originals.configured_original())


def report():
    """Functions from the last tools/compare.py run, keyed by address."""
    with open(REPORT) as f:
        return {int(e["address"], 16): e for e in json.load(f)["data"]}
