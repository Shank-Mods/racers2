"""Check that the game compiles without the byte-matching tricks (docs/porting.md).

    python tools/fork/portable_check.py [--clang PATH] [--gcc PATH] [--directx8-config JSON]

Compiles every unit in sources.txt with LR2_PORTABLE defined, syntax only,
with up to two non-VC6 compilers:

* clang-cl (32-bit, Microsoft-compatible mode, with VC6's own headers and the
  DirectX 8 SDK), which sees every unit, Windows code included. Default: the
  copy that comes with Visual Studio Build Tools.
* a GCC for a non-x86, non-Windows target (default: WinAVR's avr32-g++, a
  32-bit big-endian GCC 4.3 with newlib, the nearest thing on this PC to
  devkitPPC). Units that include Windows or DirectX headers cannot compile
  there and are listed as platform code, not as failures.

Then the host-layer backends that the normal pass does not select
(docs/platform-layer.md): the SDL2 application backend against the SDL2
stand-in header in port/sdl2-stub (no SDL2 needed), with GCC as a generic
and as a POSIX host and with clang-cl on Windows, likewise the SDL2 input
backend (stage 3) and the software audio mixer with its SDL2 output (stage 4),
and the settings-file backend and the mixer without output with clang-cl;
the OpenGL render backend (stage 5) with both compilers, and every renderer
unit with clang-cl and the host layer's own Direct3D 8 records, without the
DirectX SDK on the include path; the movie player and its decoders (stage
6), pl_mpeg's against the stand-in in port/plmpeg-stub.

Prints a summary and the errors; exit code 1 when a unit fails for any other
reason. The VC6 compile of the portable branch is a normal build:
tools/build.py --define LR2_PORTABLE --build-dir build/portable.
"""
import argparse
import concurrent.futures
import json
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
INCLUDES = [
    os.path.join(ROOT, "LEGO Racers 2", "include"),
    os.path.join(ROOT, "util"),
    os.path.join(ROOT, "3rdparty", "libogg", "include"),
    os.path.join(ROOT, "3rdparty", "libvorbis", "include"),
]
# Only for non-Microsoft compilers: stand-ins for pre-standard headers (new.h).
PORT_INCLUDES = [os.path.join(ROOT, "port", "include")]
DEFAULT_CLANG = r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\Llvm\bin\clang-cl.exe"
DEFAULT_GCC = r"C:\WinAVR-20100110\bin\avr32-g++.exe"
DEFAULT_DX_CONFIG = os.path.join(ROOT, "build", "config", "directx8", "directx8-config.json")
# Headers that mark a unit as Windows/DirectX code.
PLATFORM_HEADERS = ("windows.h", "streams.h", "d3d8.h", "dinput.h", "dsound.h", "mmsystem.h", "dplay8.h")


# Units whose GCC failure is reported but does not fail the check: known
# portability fixes waiting for code that other work is editing. Keep this
# short, with the reason, and remove an entry once its unit is fixed.
GCC_DEFERRED = {
}


def sources():
    with open(os.path.join(ROOT, "sources.txt"), encoding="utf-8") as f:
        return [line.strip() for line in f if line.strip()]


def run_all(command_for, units, jobs):
    def run(unit):
        result = subprocess.run(command_for(unit), capture_output=True, text=True, errors="replace")
        return unit, result.returncode, result.stdout + result.stderr

    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        return list(pool.map(run, units))


def check_clang(clang, dx_config, jobs):
    include_dirs = []
    if dx_config and os.path.isfile(dx_config):
        with open(dx_config, encoding="utf-8") as f:
            include_dirs = json.load(f)["include_dirs"]

    def command(unit):
        return ([clang, "/nologo", "/Zs", "/X", "-m32", "-fms-compatibility-version=12.00", "-Wno-everything",
                 "/DLR2_PORTABLE", "/DNDEBUG", "/DWIN32", "/D_WINDOWS"]
                + ["/I" + d for d in INCLUDES] + ["/imsvc" + d for d in include_dirs]
                + [os.path.join(ROOT, unit)])

    results = run_all(command, sources(), jobs)
    failed = [(u, out) for u, rc, out in results if rc != 0]
    # The DirectShow base-class headers themselves do not parse with clang.
    sdk_only = [(u, out) for u, out in failed if all(
        "baseclasses" in line or "VC98" in line for line in out.splitlines() if "error:" in line)]
    real = [f for f in failed if f not in sdk_only]
    print(f"clang-cl: {len(results) - len(failed)} of {len(results)} units compile;"
          f" {len(sdk_only)} fail only inside SDK headers (DirectShow), {len(real)} fail in game code")
    for unit, _ in sdk_only:
        print("  SDK header only:", unit)
    return real


def check_gcc(gcc, jobs):
    gcc_c = re.sub(r"g\+\+(\.exe)?$", r"gcc\1", gcc)

    def command(unit):
        compiler = gcc_c if unit.endswith(".c") else gcc
        return ([compiler, "-fsyntax-only", "-w", "-DLR2_PORTABLE", "-DNDEBUG"]
                + ["-I" + d for d in INCLUDES + PORT_INCLUDES] + [os.path.join(ROOT, unit)])

    results = run_all(command, sources(), jobs)
    passed = [u for u, rc, _ in results if rc == 0]
    platform, real, deferred = [], [], []
    for unit, rc, out in results:
        if rc == 0:
            continue
        missing = re.search(r"([\w.]+): No such file or directory", out)
        if missing and missing.group(1).lower() in PLATFORM_HEADERS:
            platform.append(unit)
        elif unit in GCC_DEFERRED:
            deferred.append(unit)
        else:
            real.append((unit, out))
    print(f"{os.path.basename(gcc)}: {len(passed)} of {len(results)} units compile;"
          f" {len(platform)} need Windows/DirectX headers, {len(deferred)} deferred, {len(real)} fail in game code")
    for unit in deferred:
        print("  deferred:", unit, "-", GCC_DEFERRED[unit])
    return real


# Backend variants: (unit, extra defines, which compilers).
SDL_STUB = os.path.join(ROOT, "port", "sdl2-stub")
PLMPEG_STUB = os.path.join(ROOT, "3rdparty", "pl_mpeg")  # the real header (was port/plmpeg-stub)
BACKEND_VARIANTS = [
    ("LEGO Racers 2/src/platform/host/hostappsdl.cpp", ["LR2_HOST_SDL=1"], ("gcc", "clang")),
    ("LEGO Racers 2/src/platform/host/hostappsdl.cpp", ["LR2_HOST_SDL=1", "LR2_HOST_POSIX=1"], ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostinputsdl.cpp", ["LR2_HOST_SDL=1"], ("gcc", "clang")),
    ("LEGO Racers 2/src/platform/host/hostinputsdl.cpp", ["LR2_HOST_SDL=1", "LR2_HOST_POSIX=1"], ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostappwin32.cpp", ["LR2_HOST_SETTINGS_FILE=1"], ("clang",)),
    ("LEGO Racers 2/src/platform/host/hostsettingsfile.cpp", ["LR2_HOST_SETTINGS_FILE=1"], ("clang",)),
    ("LEGO Racers 2/src/core/runtime/bootstrap.cpp", ["LR2_HOST_SDL=1"], ("gcc",)),
    # Stage 4 (audio): the software mixer with SDL2 output, as a generic and
    # a POSIX host and on Windows; the mixer with no output on Windows.
    ("LEGO Racers 2/src/platform/host/hostaudiomixer.cpp", ["LR2_HOST_SDL=1"], ("gcc", "clang")),
    ("LEGO Racers 2/src/platform/host/hostaudiomixer.cpp", ["LR2_HOST_SDL=1", "LR2_HOST_POSIX=1"], ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostaudiosdl.cpp", ["LR2_HOST_SDL=1"], ("gcc", "clang")),
    ("LEGO Racers 2/src/platform/host/hostaudiosdl.cpp", ["LR2_HOST_SDL=1", "LR2_HOST_POSIX=1"], ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostaudiomixer.cpp", ["LR2_HOST_AUDIO_DSOUND=0"], ("clang",)),
    ("LEGO Racers 2/src/platform/host/hostaudionull.cpp", ["LR2_HOST_AUDIO_DSOUND=0"], ("clang",)),
    # Stage 5 (render): the OpenGL backend (SDL2 builds select it) and two
    # renderer units through the facade without the Direct3D 8 backend. The
    # whole render folder without the DirectX SDK: check_render_own_types.
    ("LEGO Racers 2/src/platform/host/hostrendergl.cpp", ["LR2_HOST_SDL=1"], ("gcc", "clang")),
    ("LEGO Racers 2/src/platform/host/hostrendergl.cpp", ["LR2_HOST_SDL=1", "LR2_HOST_POSIX=1"], ("gcc",)),
    ("LEGO Racers 2/src/render/core/rendererinitialize.cpp", ["LR2_HOST_SDL=1"], ("clang",)),
    ("LEGO Racers 2/src/render/resources/renderertextureupload.cpp", ["LR2_HOST_SDL=1"], ("clang",)),
    # Stage 6 (movies): the portable player (without DirectShow, with the
    # Direct3D 8 and the OpenGL render backends), the pl_mpeg decoder
    # against port/plmpeg-stub/pl_mpeg.h, the raw test decoder.
    ("LEGO Racers 2/src/video/movieportable.cpp", ["LR2_HOST_MOVIE_DSHOW=0"], ("clang",)),
    ("LEGO Racers 2/src/video/movieportable.cpp", ["LR2_HOST_SDL=1"], ("clang",)),
    ("LEGO Racers 2/src/platform/host/hostmovieplmpeg.cpp", ["LR2_HOST_MOVIE_PLMPEG=1"], ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostmovieplmpeg.cpp", ["LR2_HOST_MOVIE_PLMPEG=1", "LR2_HOST_POSIX=1"],
     ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostmovieplmpeg.cpp", ["LR2_HOST_MOVIE_PLMPEG=1", "LR2_HOST_MOVIE_DSHOW=0"],
     ("clang",)),
    ("LEGO Racers 2/src/platform/host/hostmovieraw.cpp", ["LR2_HOST_MOVIE_RAW=1"], ("gcc",)),
    ("LEGO Racers 2/src/platform/host/hostmovieraw.cpp", ["LR2_HOST_MOVIE_RAW=1", "LR2_HOST_MOVIE_DSHOW=0"],
     ("clang",)),
    # Stage 10 (network): the UDP stand-in for DirectPlay 8 and the game's
    # session code over it (Winsock; the GCC target has no sockets, so it
    # checks the no-backend variant in the full pass).
    ("LEGO Racers 2/src/platform/host/hostnetworkudp.cpp", ["LR2_HOST_SDL=1"], ("clang",)),
    ("LEGO Racers 2/src/game/recording/controllerrecordingservice.cpp", ["LR2_HOST_SDL=1"], ("clang",)),
]

# Stage 5: every renderer unit (and the lights and render backends) with
# clang-cl, the OpenGL backend selected and the host layer's own Direct3D 8
# records (LR2_HOST_RENDER_OWN_TYPES), without the DirectX SDK on the
# include path: what a non-Windows build of render/ sees, checked with a
# compiler that also has <windows.h> for the units still tied to Windows.
RENDER_OWN_TYPES_UNITS = re.compile(r"/src/(render/|scene/lighting/|platform/host/hostrender)")


def check_backends(clang, gcc, dx_config):
    include_dirs = []
    if dx_config and os.path.isfile(dx_config):
        with open(dx_config, encoding="utf-8") as f:
            include_dirs = json.load(f)["include_dirs"]
    failures = []
    count = 0
    for unit, defines, compilers in BACKEND_VARIANTS:
        for compiler in compilers:
            if compiler == "gcc" and gcc and os.path.isfile(gcc):
                command = ([gcc, "-fsyntax-only", "-w", "-DLR2_PORTABLE", "-DNDEBUG"] + ["-D" + d for d in defines]
                           + ["-I" + d for d in INCLUDES + PORT_INCLUDES + [SDL_STUB, PLMPEG_STUB]] + [os.path.join(ROOT, unit)])
            elif compiler == "clang" and clang and os.path.isfile(clang) and include_dirs:
                command = ([clang, "/nologo", "/Zs", "/X", "-m32", "-fms-compatibility-version=12.00",
                            "-Wno-everything", "/DLR2_PORTABLE", "/DNDEBUG", "/DWIN32", "/D_WINDOWS"]
                           + ["/D" + d for d in defines] + ["/I" + d for d in INCLUDES + [SDL_STUB, PLMPEG_STUB]]
                           + ["/imsvc" + d for d in include_dirs] + [os.path.join(ROOT, unit)])
            else:
                continue
            count += 1
            result = subprocess.run(command, capture_output=True, text=True, errors="replace")
            if result.returncode != 0:
                failures.append((f"{unit} [{compiler} {' '.join(defines)}]", result.stdout + result.stderr))
    print(f"backend variants: {count - len(failures)} of {count} compile")
    return failures


def check_render_own_types(clang, dx_config, jobs):
    include_dirs = []
    if dx_config and os.path.isfile(dx_config):
        with open(dx_config, encoding="utf-8") as f:
            include_dirs = [d for d in json.load(f)["include_dirs"]
                            if not os.path.isfile(os.path.join(d, "d3d8.h")) and "baseclasses" not in d]
    units = [u for u in sources() if RENDER_OWN_TYPES_UNITS.search(u)]

    def command(unit):
        return ([clang, "/nologo", "/Zs", "/X", "-m32", "-fms-compatibility-version=12.00", "-Wno-everything",
                 "/DLR2_PORTABLE", "/DNDEBUG", "/DWIN32", "/D_WINDOWS", "/DLR2_HOST_SDL=1",
                 "/DLR2_HOST_RENDER_OWN_TYPES=1"]
                + ["/I" + d for d in INCLUDES + [SDL_STUB]] + ["/imsvc" + d for d in include_dirs]
                + [os.path.join(ROOT, unit)])

    results = run_all(command, units, jobs)
    failed = [(u + " [clang without the DirectX SDK]", out) for u, rc, out in results if rc != 0]
    print(f"render without the DirectX SDK (clang-cl, own Direct3D 8 types): {len(results) - len(failed)}"
          f" of {len(results)} units compile")
    return failed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--clang", default=DEFAULT_CLANG, help="clang-cl.exe ('' to skip)")
    parser.add_argument("--gcc", default=DEFAULT_GCC, help="a GCC C++ driver ('' to skip)")
    parser.add_argument("--directx8-config", default=os.environ.get("LR2_DIRECTX8_CONFIG", DEFAULT_DX_CONFIG))
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    args = parser.parse_args()

    failures = []
    ran = 0
    if args.clang and os.path.isfile(args.clang) and not os.path.isfile(args.directx8_config):
        # clang-cl reads VC6's headers and the DirectX SDK from that file.
        print("clang-cl skipped: no DirectX configuration at", args.directx8_config,
              "(pass --directx8-config or set LR2_DIRECTX8_CONFIG; in a worktree, use the main checkout's)")
    elif args.clang and os.path.isfile(args.clang):
        failures += check_clang(args.clang, args.directx8_config, args.jobs)
        ran += 1
    elif args.clang:
        print("clang-cl not found:", args.clang)
    if args.gcc and os.path.isfile(args.gcc):
        failures += check_gcc(args.gcc, args.jobs)
        ran += 1
    elif args.gcc:
        print("GCC not found:", args.gcc)
    if ran:
        failures += check_backends(args.clang, args.gcc, args.directx8_config)
        if args.clang and os.path.isfile(args.clang) and os.path.isfile(args.directx8_config):
            failures += check_render_own_types(args.clang, args.directx8_config, args.jobs)
    for unit, out in failures:
        print("=== " + unit)
        print("\n".join(line for line in out.splitlines() if "error" in line.lower())[:3000])
    if not ran:
        print("No compiler ran.")
        return 1
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
