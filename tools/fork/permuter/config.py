"""Paths and constants shared by the permuter modules."""
import json
import os
import shutil

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
SRC_ROOT = os.path.join(ROOT, "LEGO Racers 2")
BUILD_DIR = os.path.join(ROOT, "build", "msvc")
REPORT = os.path.join(BUILD_DIR, "reports", "LEGORACERS2.json")
MAP = os.path.join(BUILD_DIR, "legoracers2.map")

# The main checkout holds the (git-ignored) toolchain and DirectX configuration;
# a worktree references them read-only, as docs/wip/matching.md describes.
MAIN = os.environ.get("LR2_MAIN_CHECKOUT", r"C:\Users\lab2\Documents\Claude\LR2 Decomp\racers2")
TOOLCHAIN = os.environ.get("MSVC6_ROOT", os.path.join(MAIN, ".tools", "msvc6-sp5"))
DX_CONFIG = os.path.join(MAIN, "build", "config", "directx8", "directx8-config.json")

WORK = os.environ.get("LR2_PERMUTER_WORK", r"D:\lr2-work\permuter")
# A second run can keep its results and its list of finished functions apart from
# an earlier one (permuter.py --results/--state set these for the workers too).
RESULTS = os.environ.get("LR2_PERMUTER_RESULTS") or os.path.join(WORK, "results")
STATE = os.environ.get("LR2_PERMUTER_STATE") or os.path.join(WORK, "state.json")
CAP_BYTES = int(float(os.environ.get("LR2_PERMUTER_CAP_GB", "5")) * (1 << 30))
MIN_FREE_BYTES = int(float(os.environ.get("LR2_PERMUTER_MIN_FREE_GB", "5")) * (1 << 30))


def flags_file():
    """incremental-flags.txt of this checkout's build, else of the main checkout."""
    for base in (BUILD_DIR, os.path.join(MAIN, "build", "msvc")):
        path = os.path.join(base, "incremental-flags.txt")
        if os.path.exists(path):
            return path, os.path.abspath(os.path.join(base, "..", ".."))
    raise FileNotFoundError("no build/msvc/incremental-flags.txt; run tools/build.py first")


def compile_flags():
    """The project's exact VC6 flags, include paths pointed at this checkout."""
    path, owner = flags_file()
    flags = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line.startswith("/") or line.startswith("/Fo"):
                continue
            if line.startswith("/I") and line[2:].lower().startswith(owner.lower()):
                line = "/I" + ROOT + line[2 + len(owner):]
            flags.append(line)
    return flags


def compile_env(tmp_dir):
    with open(DX_CONFIG, encoding="utf-8") as f:
        config = json.load(f)
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([os.path.join(TOOLCHAIN, "VC98", "Bin"),
                                   os.path.join(TOOLCHAIN, "Common", "MSDev98", "Bin"), env["PATH"]])
    env["INCLUDE"] = ";".join(config["include_dirs"] + [os.path.join(TOOLCHAIN, "VC98", "Include")])
    env["TMP"] = env["TEMP"] = tmp_dir
    for name in ("CL", "_CL_"):
        env.pop(name, None)
    return env


def cl_exe():
    return os.path.join(TOOLCHAIN, "VC98", "Bin", "cl.exe")


def folder_size(path):
    total = 0
    for dp, _, files in os.walk(path):
        for fn in files:
            try:
                total += os.path.getsize(os.path.join(dp, fn))
            except OSError:
                pass
    return total


def disk_ok(path=WORK):
    """False when the work folder is over its cap or its drive is nearly full."""
    try:
        free = shutil.disk_usage(path).free
    except OSError:
        return True
    return free >= MIN_FREE_BYTES and folder_size(path) <= CAP_BYTES
