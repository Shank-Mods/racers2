#!/usr/bin/env python3
"""Build the portable game with a modern Microsoft compiler (Windows only).

The port's dress rehearsal on Windows: the whole game through the platform
layer with the SDL2 backends (window, input, sound through the software
mixer), the OpenGL renderer, pl_mpeg movies and settings.ini instead of the
registry, built with Visual Studio 2022's x86 compiler (VC6 cannot read the
SDL2 2.x headers or pl_mpeg). docs/wip/platform-layer.md, stage 7a.

This never touches the retail-matching VC6 build (tools/build.py): it reads
the same manifest (sources.txt) and writes only into --build-dir.

    python tools/fork/build_modern.py --sdl2 D:/lr2-work/sdl2/SDL2-2.32.10 \
        --build-dir E:/lr2-work/platform7/sdl --jobs 8

Options worth knowing:
  --variant sdl      SDL2 + OpenGL + mixer + pl_mpeg + settings.ini (default)
  --variant d3d8     the portable build with Windows' own backends (Direct3D
                     8, DirectInput, DirectSound, DirectShow), as VC6 builds
                     it with /DLR2_PORTABLE; needs --directx8-config
  --define NAME=1    extra definitions (e.g. LR2_HOST_RENDER_GLES=1)
  --incremental      recompile only units whose source or project headers
                     changed
  --debug            no optimisation (/Od), for the debugger

The executable gets SDL2.dll copied next to it. Run it from the game's
installation folder like the VC6 build (quick_test.py --exe ...).
"""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from build import dependency_signature  # noqa: E402  (tools/build.py)

DEFAULT_VS = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools")
DEFAULT_KITS = Path(r"C:\Program Files (x86)\Windows Kits\10")

# Definitions common to every variant: the portable branch of the matching
# helpers (docs/porting.md) with the platform layer.
COMMON_DEFINES = [
    "NDEBUG", "WIN32", "_WINDOWS", "LR2_PORTABLE", "ENABLE_DECOMP_ASSERTS",
    # The game uses the classic C runtime names (strcpy, _stricmp, fopen ...).
    "_CRT_SECURE_NO_WARNINGS", "_CRT_NONSTDC_NO_WARNINGS", "_WINSOCK_DEPRECATED_NO_WARNINGS",
]

VARIANT_DEFINES = {
    "sdl": [
        "LR2_HOST_SDL=1",                 # window, events, input, audio output
        "LR2_HOST_RENDER_D3D8=0",         # OpenGL renderer
        "LR2_HOST_RENDER_OWN_TYPES=1",    # Direct3D 8 records from the host layer
        "LR2_HOST_AUDIO_DSOUND=0",        # software mixer
        "LR2_HOST_MOVIE_DSHOW=0", "LR2_HOST_MOVIE_PLMPEG=1",
        "LR2_HOST_SETTINGS_FILE=1",       # settings.ini, not the registry
        "SDL_MAIN_HANDLED",               # WinMain stays the entry point
    ],
    "d3d8": [],
}


def find_msvc(vs_root):
    tools = vs_root / "VC" / "Tools" / "MSVC"
    versions = sorted((p for p in tools.iterdir() if (p / "bin" / "Hostx64" / "x86" / "cl.exe").is_file()),
                      key=lambda p: [int(x) for x in p.name.split(".") if x.isdigit()])
    if not versions:
        raise ValueError(f"no x86 cl.exe under {tools}")
    return versions[-1]


def find_kit(kits):
    versions = sorted(p.name for p in (kits / "Include").iterdir() if (kits / "Lib" / p.name / "um" / "x86").is_dir())
    if not versions:
        raise ValueError(f"no Windows SDK with x86 libraries under {kits}")
    return versions[-1]


def build(args):
    msvc = find_msvc(args.vs)
    kit = find_kit(args.kits)
    bin_dir = msvc / "bin" / "Hostx64" / "x86"
    env = os.environ.copy()
    for name in ("CL", "_CL_", "LINK", "_LINK_"):
        env.pop(name, None)
    env["PATH"] = os.pathsep.join([str(bin_dir), str(msvc / "bin" / "Hostx64" / "x64"), env["PATH"]])
    env["INCLUDE"] = ";".join(str(p) for p in [
        msvc / "include", args.kits / "Include" / kit / "ucrt", args.kits / "Include" / kit / "um",
        args.kits / "Include" / kit / "shared"])
    env["LIB"] = ";".join(str(p) for p in [
        msvc / "lib" / "x86", args.kits / "Lib" / kit / "ucrt" / "x86", args.kits / "Lib" / kit / "um" / "x86"])

    build_dir = args.build_dir.resolve()
    obj_root = build_dir / "obj"
    obj_root.mkdir(parents=True, exist_ok=True)

    project_include_dirs = [
        ROOT / "LEGO Racers 2" / "include",
        ROOT / "util",
        ROOT / "3rdparty" / "libogg" / "include",
        ROOT / "3rdparty" / "libvorbis" / "include",
    ]
    include_dirs = list(project_include_dirs)
    defines = COMMON_DEFINES + VARIANT_DEFINES[args.variant] + args.define
    libraries = ["kernel32.lib", "user32.lib", "gdi32.lib", "advapi32.lib", "winmm.lib", "ole32.lib",
                 "shell32.lib", "shfolder.lib", "ws2_32.lib"]  # ws2_32: hostnetworkudp.cpp
    if args.variant == "sdl":
        sdl = args.sdl2.resolve()
        if not (sdl / "include" / "SDL.h").is_file():
            raise ValueError(f"SDL2 development files not found at {sdl} (need include/SDL.h, lib/x86)")
        include_dirs += [sdl / "include", ROOT / "3rdparty" / "pl_mpeg"]
        # On Windows the input and sound records are the SDK's (<dinput.h>,
        # <dsound.h>; hostinputtypes.h, hostaudiotypes.h), so their GUIDs and
        # data formats come from the SDK's static libraries; no DirectInput
        # or DirectSound function is linked.
        libraries += [str(sdl / "lib" / "x86" / "SDL2.lib"), "opengl32.lib", "dxguid.lib", "dinput8.lib"]
    else:
        if not args.directx8_config:
            raise ValueError("--variant d3d8 needs --directx8-config (tools/directx8.py)")
        config = json.loads(Path(args.directx8_config).read_text(encoding="utf-8"))
        # Only the DirectX SDK folders: VC6's own headers and libraries stay out.
        include_dirs += [Path(p) for p in config["include_dirs"] if "msvc6" not in p.lower()]
        env["LIB"] = ";".join([p for p in config["library_dirs"] if "msvc6" not in p.lower()] + [env["LIB"]])
        libraries += ["d3d8.lib", "dinput8.lib", "dsound.lib", "dxguid.lib", "d3dx8.lib", "strmiids.lib"]

    optimise = ["/Od"] if args.debug else ["/O2", "/Oy-"]
    compile_flags = [
        "/nologo", "/c", "/W1", "/MT", "/Zi", "/FS", "/GF", "/Gy", *optimise,
        # Old code: VC6's lenient for-scope and conversions are not needed
        # (docs/porting.md), but string literals are passed as char*.
        "/Zc:strictStrings-", "/permissive", "/utf-8", "/wd4996",
        "/Fd" + str(build_dir / "compile.pdb"),
        *["/D" + d for d in defines],
        *["/I" + str(d) for d in include_dirs],
    ]

    sources = [s.strip() for s in (args.source_list or ROOT / "sources.txt").read_text(encoding="utf-8").splitlines()
               if s.strip()]
    units = [(s, obj_root / Path(s).with_suffix(".obj")) for s in sources]
    for _, obj in units:
        obj.parent.mkdir(parents=True, exist_ok=True)

    signatures_file = build_dir / "signatures.json"
    flags_text = "\n".join(compile_flags)
    old = {}
    if args.incremental and signatures_file.is_file():
        old = json.loads(signatures_file.read_text(encoding="utf-8"))
        if old.get("__flags__") != flags_text:
            old = {}
    current = {s: dependency_signature(ROOT / s, project_include_dirs) for s, _ in units}
    stale = [(s, o) for s, o in units if not args.incremental or not o.is_file() or old.get(s) != current[s]]
    print(f"{len(stale)} of {len(units)} units to compile ({args.variant}, MSVC {msvc.name}, SDK {kit})")

    def compile_one(unit):
        source, obj = unit
        command = [str(bin_dir / "cl.exe"), *compile_flags, "/Fo" + str(obj), str(ROOT / source)]
        return subprocess.run(command, cwd=build_dir, env=env, capture_output=True, text=True, errors="replace")

    from concurrent.futures import ThreadPoolExecutor
    failed = []
    done = dict(old)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for (source, obj), result in zip(stale, pool.map(compile_one, stale)):
            lines = [line for line in (result.stdout + result.stderr).splitlines()
                     if line.strip() and line.strip() != Path(source).name]
            if lines:
                print("\n".join(lines))
            if result.returncode != 0:
                failed.append(source)
                if obj.is_file():
                    obj.unlink()
            else:
                done[source] = current[source]
    done["__flags__"] = flags_text
    signatures_file.write_text(json.dumps(done, indent=0, sort_keys=True), encoding="utf-8")
    if failed:
        print(f"{len(failed)} units failed:\n  " + "\n  ".join(failed))
        return 1

    exe = build_dir / "LEGO Racers 2.exe"
    link = [
        "/nologo", "/machine:x86", "/subsystem:windows", "/incremental:no", "/debug", "/opt:ref,icf",
        # Fixed at 0x00400000 like retail: the test hooks recognise game objects
        # by vtable addresses in the image range (forktesthooks.cpp).
        "/largeaddressaware", "/dynamicbase:no", "/base:0x400000",
        "/out:" + str(exe), "/pdb:" + str(build_dir / "LEGO Racers 2.pdb"),
        "/map:" + str(build_dir / "legoracers2.map"),
        *[str(o) for _, o in units], *libraries,
    ]
    if args.resources and Path(args.resources).is_file():
        link.append(str(Path(args.resources).resolve()))
    response = build_dir / "link.rsp"
    response.write_text("\n".join(subprocess.list2cmdline([a]) for a in link) + "\n", encoding="utf-8")
    result = subprocess.run([str(bin_dir / "link.exe"), "@" + str(response)], cwd=build_dir, env=env,
                            capture_output=True, text=True, errors="replace")
    output = (result.stdout + result.stderr).strip()
    if output:
        print(output)
    if result.returncode != 0:
        return result.returncode
    if args.variant == "sdl":
        shutil.copy2(args.sdl2 / "lib" / "x86" / "SDL2.dll", build_dir / "SDL2.dll")
    print(f"Built {exe}")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build" / "modern")
    parser.add_argument("--variant", choices=sorted(VARIANT_DEFINES), default="sdl")
    parser.add_argument("--sdl2", type=Path, default=Path(os.environ.get("LR2_SDL2_DIR", "")),
                        help="SDL2 Visual C++ development package (include/, lib/x86/); also LR2_SDL2_DIR")
    parser.add_argument("--directx8-config", type=Path, help="tools/directx8.py configuration (--variant d3d8)")
    parser.add_argument("--resources", type=Path, default=ROOT / "build" / "resources" / "retail.res",
                        help="compiled retail resources (tools/extract_resources.py)")
    parser.add_argument("--source-list", type=Path)
    parser.add_argument("--vs", type=Path, default=DEFAULT_VS, help="Visual Studio (Build Tools) folder")
    parser.add_argument("--kits", type=Path, default=DEFAULT_KITS, help="Windows 10/11 SDK folder")
    parser.add_argument("--define", "-D", action="append", default=[], metavar="NAME[=VALUE]")
    parser.add_argument("--jobs", "-j", type=int, default=os.cpu_count() or 1)
    parser.add_argument("--incremental", action="store_true")
    parser.add_argument("--debug", action="store_true")
    args = parser.parse_args()
    try:
        return build(args)
    except (OSError, ValueError) as error:
        print(f"Build failed: {error}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
