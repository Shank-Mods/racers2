"""Bring docs/progress.md and README.md in line with the last compare.py report.

    python tools/fork/sync_docs.py

Rewrites every row of the progress table from the report (name, score and
status), adds rows for newly annotated functions in address order, drops rows
whose annotation is gone, and updates the headline counts in both files. Run it
after tools/compare.py and before tools/fork/compare_progress.py.

A function counts as implemented when its annotation is FUNCTION (not a stub);
it is exact at 100% and a reviewed near match otherwise.
"""
import json
import re

import _common

TOTAL = 6612
ROW = re.compile(r"^\| `0x([0-9a-f]{8})` \| `([^`]*)` \| ([0-9.]+)% \| ([^|]+) \|$")


def main():
    with open(_common.REPORT) as f:
        report = {int(e["address"], 16): e for e in json.load(f)["data"]}

    def row(address):
        entry = report[address]
        score = entry["matching"] * 100
        if entry.get("stub"):
            status = "Work in progress"
        else:
            status = "Verified exact" if score == 100 else "Reviewed near match"
        return "| `0x%08x` | `%s` | %.2f%% | %s |" % (address, entry["name"], score, status)

    with open(_common.PROGRESS, newline="", encoding="utf-8") as f:
        lines = f.read().split("\n")
    kept = []
    seen = set()
    for line in lines:
        match = ROW.match(line)
        if match:
            address = int(match.group(1), 16)
            if address not in report:
                continue
            seen.add(address)
            line = row(address)
        kept.append(line)
    for address in sorted(a for a in report if a not in seen):
        for index, line in enumerate(kept):
            match = ROW.match(line)
            if match and int(match.group(1), 16) > address:
                kept.insert(index, row(address))
                break
    text = "\n".join(kept)

    stubs = sum(1 for e in report.values() if e.get("stub"))
    implemented = [e for e in report.values() if not e.get("stub")]
    exact = sum(1 for e in implemented if e["matching"] == 1.0)
    near = len(implemented) - exact
    count = len(implemented)
    percent = "%.2f" % (100.0 * count / TOTAL)

    def replace(text, pattern, replacement):
        text, found = re.subn(pattern, replacement, text)
        if found != 1:
            raise SystemExit("pattern not found exactly once: " + pattern)
        return text

    text = replace(text, r"\*\*[\d,]+ measured scores and statuses\*\*", "**{:,} measured scores and statuses**".format(len(report)))
    text = replace(
        text,
        r"\*\*\d+ exact functions, \d+ reviewed near matches and [\d,]+ STUB reconstructions\*\*",
        "**%d exact functions, %d reviewed near matches and %s STUB reconstructions**" % (exact, near, "{:,}".format(stubs)),
    )
    text = replace(text, r"Implemented:  [\d.]+%  \(\d+ / 6612\)", "Implemented:  %s%%  (%d / 6612)" % (percent, count))
    with open(_common.PROGRESS, "w", newline="", encoding="utf-8") as f:
        f.write(text)

    readme_path = _common.ROOT + "/README.md"
    with open(readme_path, newline="", encoding="utf-8") as f:
        readme = f.read()
    readme = replace(
        readme,
        r"\*\*\d+ implemented functions \(\d+ exact, \d+ reviewed near matches\)\*\*",
        "**%d implemented functions (%d exact, %d reviewed near matches)**" % (count, exact, near),
    )
    readme = replace(readme, r"\*\*\d+ / 6,612 implemented \([\d.]+%\)\*\*", "**%d / 6,612 implemented (%s%%)**" % (count, percent))
    with open(readme_path, "w", newline="", encoding="utf-8") as f:
        f.write(readme)
    print("%d implemented, %d exact, %d near, %d stubs, %d rows" % (count, exact, near, stubs, len(report)))
    print("The 'Progress' and 'accuracy' percentages are printed by compare.py; update them by hand if they changed.")


if __name__ == "__main__":
    main()
