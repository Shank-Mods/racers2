"""The SDL2 input backend (src/platform/host/hostinputsdl.cpp) against the real
SDL2: tests/input/sdlinput_test.cpp injects keyboard, mouse and window
events with SDL_PushEvent and drives SDL virtual game controllers (plug,
unplug, re-plug, a second pad, a joystick made a controller by
SDL_GameControllerAddMapping, rumble), and reads them back through the
DirectInput-shaped interface the game uses.

    python -m unittest tests.test_input_sdl

Needs Visual Studio 2022 (Build Tools) with the x86 compiler and the
Windows 10/11 SDK (as tools/fork/build_modern.py), and the SDL2 Visual C++
development package (2.24 or later, for virtual joysticks) named by
LR2_SDL2_DIR. Skips itself when either is missing.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools" / "fork"))

SOURCES = [ROOT / "tests" / "input" / "sdlinput_test.cpp",
           ROOT / "LEGO Racers 2" / "src" / "platform" / "host" / "hostinputsdl.cpp",
           ROOT / "LEGO Racers 2" / "src" / "platform" / "host" / "hostinputcommon.cpp"]
# As build_modern.py's sdl variant, for the units above.
DEFINES = ["NDEBUG", "WIN32", "_WINDOWS", "LR2_PORTABLE", "LR2_HOST_SDL=1", "LR2_HOST_RENDER_D3D8=0",
           "LR2_HOST_RENDER_OWN_TYPES=1", "SDL_MAIN_HANDLED", "_CRT_SECURE_NO_WARNINGS"]


def sdl_folder():
    folder = os.environ.get("LR2_SDL2_DIR")
    if folder and (Path(folder) / "include" / "SDL.h").is_file():
        return Path(folder)
    return None


def toolchain():
    """(cl.exe folder, environment) of Visual Studio 2022's x86 compiler, or None."""
    try:
        import build_modern
        msvc = build_modern.find_msvc(build_modern.DEFAULT_VS)
        kit = build_modern.find_kit(build_modern.DEFAULT_KITS)
    except (ImportError, OSError, ValueError):
        return None
    kits = build_modern.DEFAULT_KITS
    env = os.environ.copy()
    for name in ("CL", "_CL_", "LINK", "_LINK_"):
        env.pop(name, None)
    bin_dir = msvc / "bin" / "Hostx64" / "x86"
    env["PATH"] = os.pathsep.join([str(bin_dir), str(msvc / "bin" / "Hostx64" / "x64"), env["PATH"]])
    env["INCLUDE"] = ";".join(str(p) for p in [msvc / "include", kits / "Include" / kit / "ucrt",
                                               kits / "Include" / kit / "um", kits / "Include" / kit / "shared"])
    env["LIB"] = ";".join(str(p) for p in [msvc / "lib" / "x86", kits / "Lib" / kit / "ucrt" / "x86",
                                           kits / "Lib" / kit / "um" / "x86"])
    return bin_dir, env


@unittest.skipUnless(sys.platform == "win32", "Windows only (the modern MSVC toolchain)")
class SdlInputBackendTest(unittest.TestCase):
    def test_injected_events(self):
        sdl = sdl_folder()
        tools = toolchain()
        if sdl is None or tools is None:
            self.skipTest("needs LR2_SDL2_DIR (SDL2 VC package) and Visual Studio 2022 Build Tools")
        bin_dir, env = tools
        work = Path(tempfile.mkdtemp(prefix="lr2-input-test-"))
        try:
            exe = work / "sdlinput_test.exe"
            includes = [ROOT / "LEGO Racers 2" / "include", ROOT / "util",
                        ROOT / "LEGO Racers 2" / "src" / "platform" / "host", sdl / "include"]
            command = [str(bin_dir / "cl.exe"), "/nologo", "/W1", "/MT", "/O2", "/EHsc", "/utf-8",
                       "/Zc:strictStrings-", "/permissive", "/wd4996", "/Fe" + str(exe), "/Fo" + str(work) + os.sep]
            command += ["/D" + d for d in DEFINES] + ["/I" + str(i) for i in includes] + [str(s) for s in SOURCES]
            command += ["/link", str(sdl / "lib" / "x86" / "SDL2.lib"), "dxguid.lib", "dinput8.lib", "user32.lib",
                        "/subsystem:console"]
            result = subprocess.run(command, cwd=work, env=env, capture_output=True, text=True, errors="replace")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            shutil.copyfile(sdl / "lib" / "x86" / "SDL2.dll", work / "SDL2.dll")
            run = subprocess.run([str(exe)], cwd=work, capture_output=True, text=True, errors="replace",
                                 timeout=60)
            failures = [line for line in run.stdout.splitlines() if line.startswith("FAIL")]
            self.assertEqual(failures, [], run.stdout)
            self.assertEqual(run.returncode, 0, run.stdout)
            self.assertIn("failures 0", run.stdout)
        finally:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
