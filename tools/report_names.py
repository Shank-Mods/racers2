"""Keep the source names of static initialisers in the reccmp report.

reccmp pairs the functions of the two C++ initialiser tables (between the
___xc_a and ___xc_z labels) by the matched variables they use, and names every
one of them "$CRT_CPP_Initializer". Rows that a source marker annotates get the
marker's name back: the function name of a line marker, or the comment after a
name marker (the convention for a static initialiser, which has no function of
its own in the source).
"""

import json
import re

MARKER = re.compile(r"^\s*//\s*(?:FUNCTION|STUB):\s*LEGORACERS2\s+0x([0-9a-fA-F]+)")
COMMENT = re.compile(r"^\s*//\s*(.+?)\s*$")
FUNCTION_NAME = re.compile(r"([A-Za-z_][\w:~]*)\s*\(")


def marker_names(source_root):
    names = {}
    for path in source_root.rglob("*"):
        if path.suffix not in (".cpp", ".h"):
            continue
        lines = path.read_text(encoding="utf-8").splitlines()
        for index, line in enumerate(lines):
            match = MARKER.match(line)
            if not match:
                continue
            following = index + 1
            while following < len(lines) and MARKER.match(lines[following]):
                following += 1
            if following >= len(lines):
                continue
            text = lines[following]
            comment = COMMENT.match(text)
            if comment:
                names[int(match.group(1), 16)] = comment.group(1)
                continue
            function = FUNCTION_NAME.search(text)
            if function:
                names[int(match.group(1), 16)] = function.group(1)
    return names


def restore_initializer_names(source_root, report_path):
    report = json.loads(report_path.read_text())
    names = marker_names(source_root)
    restored = 0
    for row in report["data"]:
        if row.get("name", "").startswith("$CRT_"):
            name = names.get(int(row["address"], 16))
            if name:
                row["name"] = name
                restored += 1
    report_path.write_text(json.dumps(report, separators=(",", ":")))
    return restored
