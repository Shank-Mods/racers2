"""Compile and run the C++ harnesses of the render port tests (tests/render/).

Uses Visual C++ 6 (the project's compiler: MSVC6_ROOT, or .tools/msvc6-sp5
in the checkout) and, for the DirectX 8 SDK headers, the include folders of
the DirectX configuration (LR2_DIRECTX8_CONFIG, or
build/config/directx8/directx8-config.json). Tests skip themselves when
either is missing (in a worktree, point both at the main checkout).
"""
import json
import os
import subprocess
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INCLUDES = [os.path.join(ROOT, "LEGO Racers 2", "include"), os.path.join(ROOT, "util"),
            os.path.join(ROOT, "LEGO Racers 2", "src", "platform", "host"), os.path.join(ROOT, "tests", "render")]


def vc6_root():
    root = os.path.normpath(os.environ.get("MSVC6_ROOT") or os.path.join(ROOT, ".tools", "msvc6-sp5"))
    return root if os.path.isfile(os.path.join(root, "VC98", "Bin", "CL.EXE")) else None


def directx_include():
    path = os.environ.get("LR2_DIRECTX8_CONFIG") or os.path.join(ROOT, "build", "config", "directx8",
                                                                   "directx8-config.json")
    if not os.path.isfile(path):
        return None
    with open(path, encoding="utf-8") as f:
        for folder in json.load(f)["include_dirs"]:
            if os.path.isfile(os.path.join(folder, "d3d8.h")):
                return folder
    return None


def build_and_run(sources, defines=(), extra_includes=(), args=(), workdir=None):
    """Compiles sources (paths) into one program with VC6 and runs it; returns
    (exit code, stdout). Raises RuntimeError with the compiler output when the
    build fails."""
    root = vc6_root()
    workdir = workdir or tempfile.mkdtemp(prefix="lr2-render-test-")
    env = dict(os.environ)
    env["PATH"] = os.path.join(root, "VC98", "Bin") + os.pathsep + os.path.join(root, "Common", "MSDev98",
                                                                               "Bin") + os.pathsep + env["PATH"]
    env["INCLUDE"] = os.path.join(root, "VC98", "Include")
    env["LIB"] = os.path.join(root, "VC98", "Lib")
    env["TMP"] = env["TEMP"] = workdir
    exe = os.path.join(workdir, "harness.exe")
    command = ([os.path.join(root, "VC98", "Bin", "CL.EXE"), "/nologo", "/W3", "/O2", "/MT", "/DLR2_PORTABLE", "/DNDEBUG", "/DWIN32",
                "/Fe" + exe, "/Fo" + workdir + os.sep]
               + ["/D" + d for d in defines] + ["/I" + d for d in list(extra_includes) + INCLUDES] + list(sources))
    result = subprocess.run(command, cwd=workdir, env=env, capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        raise RuntimeError("compile failed:\n" + result.stdout + result.stderr)
    run = subprocess.run([exe] + list(args), cwd=workdir, capture_output=True, text=True, errors="replace")
    return run.returncode, run.stdout
