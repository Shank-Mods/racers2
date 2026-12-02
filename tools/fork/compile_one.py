"""Compile one .cpp with the game's VC6 flags, from any checkout (worktree).

    python compile_one.py <checkout root> <path to .cpp> [more .cpp ...]

Uses the main checkout's toolchain and DirectX config. Objects go to a temp
folder; nothing is linked. Exit code 0 means every file compiled.
"""
import json
import os
import subprocess
import sys
import tempfile

MAIN = r"C:\Users\lab2\Documents\Claude\LR2 Decomp\racers2"
TOOLCHAIN = os.path.join(MAIN, ".tools", "msvc6-sp5")


def main():
    root = os.path.abspath(sys.argv[1])
    sources = [os.path.abspath(s) for s in sys.argv[2:]]
    with open(os.path.join(MAIN, "build", "msvc", "incremental-flags.txt"), encoding="utf-8") as f:
        flags = [line.strip() for line in f if line.strip().startswith("/")]
    flags = [fl.replace(MAIN, root) if fl.startswith("/I") else fl for fl in flags]
    flags = [fl for fl in flags if not fl.startswith("/Fo")]
    config = json.load(open(os.path.join(MAIN, "build", "config", "directx8", "directx8-config.json"), encoding="utf-8"))
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([
        os.path.join(TOOLCHAIN, "VC98", "Bin"), os.path.join(TOOLCHAIN, "Common", "MSDev98", "Bin"), env["PATH"]])
    env["INCLUDE"] = ";".join(config["include_dirs"] + [os.path.join(TOOLCHAIN, "VC98", "Include")])
    for name in ("CL", "_CL_"):
        env.pop(name, None)
    out = tempfile.mkdtemp(prefix="lr2-one-")
    failed = 0
    for source in sources:
        cmd = [os.path.join(TOOLCHAIN, "VC98", "Bin", "cl.exe")] + flags + ["/Fo" + out + "\\", source]
        result = subprocess.run(cmd, env=env, capture_output=True, text=True, errors="replace")
        print(result.stdout + result.stderr)
        failed |= result.returncode != 0
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
