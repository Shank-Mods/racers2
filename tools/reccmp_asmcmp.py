#!/usr/bin/env python3
"""reccmp's asmcmp with one extra pairing step for this repository.

Before reccmp pairs the static initialisers of the two initialiser tables, the
per-file copies of shared header constants listed in reccmp/shared-constants.csv
are paired (see tools/shared_constants.py). Everything else is reccmp's own
asmcmp, with the same arguments.
"""

from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))

import reccmp.compare.core as core  # noqa: E402
from reccmp.tools import asmcmp  # noqa: E402

import shared_constants  # noqa: E402

_match_crt_startup = core.match_crt_startup


def match_crt_startup(db, orig_bin, recomp_bin):
    shared_constants.match(db, recomp_bin, Path.cwd())
    _match_crt_startup(db, orig_bin, recomp_bin)


core.match_crt_startup = match_crt_startup

if __name__ == "__main__":
    sys.exit(asmcmp.main())
