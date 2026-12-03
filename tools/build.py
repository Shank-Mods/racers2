#!/usr/bin/env python3
"""Build the matching x86 PE + PDB natively on Windows or using Wine on Linux."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

from toolchain import (
    DEFAULT_BUILD_DIR, DEFAULT_DIRECTX8_CONFIG, DEFAULT_RESOURCES,
    DEFAULT_TOOLCHAIN, ROOT, validate,
)
from originals import REFERENCE_SHA256, SUPPORTED_ORIGINALS, configured_original, sha256_of
from platform_imports import shfolder_library
import strmbase



def windows_path(path):
    path = Path(path).resolve()
    return str(path) if os.name == "nt" else "Z:" + str(path).replace("/", "\\")


def reccmp_project_dir(build_dir):
    """Directory holding the reccmp-project.yml that matches the configured original.

    The committed project file names the reference (European) hash. For another
    supported original, write a copy with that hash and absolute paths into the
    build directory, so reccmp accepts it without editing tracked files.
    """
    original = configured_original()
    if not original.is_file():
        return ROOT
    digest = sha256_of(original.read_bytes())
    if digest == REFERENCE_SHA256 or digest not in SUPPORTED_ORIGINALS:
        return ROOT
    project = build_dir / "reccmp-project"
    project.mkdir(parents=True, exist_ok=True)
    lines = []
    for line in (ROOT / "reccmp-project.yml").read_text(encoding="utf-8").splitlines():
        line = line.replace(REFERENCE_SHA256, digest)
        key, sep, value = line.partition("source-root:")
        if sep:
            line = key + sep + " " + json.dumps(str(ROOT / value.strip()))
        elif line.strip().startswith("- ") and line.strip().endswith(".csv"):
            indent = line[:len(line) - len(line.lstrip())]
            line = indent + "- " + json.dumps(str(ROOT / line.strip()[2:]))
        lines.append(line)
    (project / "reccmp-project.yml").write_text("\n".join(lines) + "\n", encoding="utf-8")
    shutil.copyfile(ROOT / "reccmp-user.yml", project / "reccmp-user.yml")
    return project


_INCLUDE_PATTERN = re.compile(r'^\s*#\s*include\s*[<"]([^">]+)[">]', re.M)
_dependency_cache = {}


def _scan(path, include_dirs):
    """(content hash, resolved project includes) of one file, cached."""
    key = str(path).lower()
    cached = _dependency_cache.get(key)
    if cached is None:
        try:
            data = path.read_bytes()
        except OSError:
            cached = ("missing", [])
        else:
            text = data.decode("utf-8", errors="replace")
            includes = []
            for name in _INCLUDE_PATTERN.findall(text):
                for directory in [path.parent] + list(include_dirs):
                    candidate = directory / name
                    if candidate.is_file():
                        includes.append(candidate.resolve())
                        break
            cached = (hashlib.sha1(data).hexdigest(), includes)
        _dependency_cache[key] = cached
    return cached


def dependency_signature(source, include_dirs):
    """Hash over the contents of a source file and every project header it
    reaches through #include. Names that do not resolve inside the source's
    directory or the project include directories (system and SDK headers) are
    ignored. Content-based, so restoring an old copy of a file (with an old
    timestamp) or editing it during a build is still noticed."""
    seen = {}
    pending = [Path(source)]
    while pending:
        path = pending.pop()
        key = str(path).lower()
        if key in seen:
            continue
        digest, includes = _scan(path, include_dirs)
        seen[key] = digest
        pending.extend(includes)
    combined = hashlib.sha1()
    for key in sorted(seen):
        combined.update((key + "|" + seen[key] + ";").encode("utf-8"))
    return combined.hexdigest()


def build_strmbase(build_dir, toolchain, sdk_root, env, wine, jobs):
    """Compile the DirectX 8 SDK BaseClasses sample into build/.../strmbase/STRMBASE.lib
    with the sample's Release flags (tools/strmbase.py). Rebuilt when the
    toolchain, flags or any sample source/header changes."""
    baseclasses, include, strmiids = strmbase.sdk_inputs(sdk_root)
    library = strmbase.library_path(build_dir)
    obj_dir = library.parent / "obj"
    obj_dir.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha1("\n".join(strmbase.COMPILE_FLAGS + [str(toolchain), str(strmiids)]).encode("utf-8"))
    for path in sorted(baseclasses.iterdir(), key=lambda p: p.name.lower()):
        if path.suffix.lower() in (".cpp", ".h"):
            digest.update(path.name.lower().encode("utf-8") + path.read_bytes())
    record = library.parent / "inputs.sha1"
    if library.is_file() and record.is_file() and record.read_text(encoding="utf-8") == digest.hexdigest():
        return library
    lib_env = dict(env)
    lib_env["INCLUDE"] = ";".join(windows_path(path) for path in
                                  (baseclasses, include, toolchain / "VC98" / "Include"))
    cl = str(toolchain / "VC98" / "Bin" / "CL.EXE")

    def compile_one(name):
        obj = obj_dir / Path(name).with_suffix(".obj")
        return subprocess.run(wine + [cl] + strmbase.COMPILE_FLAGS + ["/Fo" + windows_path(obj),
                              windows_path(baseclasses / name)], cwd=obj_dir, env=lib_env,
                              capture_output=True, text=True, errors="replace")

    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        results = list(pool.map(compile_one, strmbase.SOURCES))
    for name, result in zip(strmbase.SOURCES, results):
        if result.returncode != 0:
            print((result.stdout + result.stderr).strip())
            raise subprocess.CalledProcessError(result.returncode, result.args)
    if library.is_file():
        library.unlink()
    # As the sample project: strmiids.lib is archived into STRMBASE.lib.
    objects = [windows_path(obj_dir / Path(name).with_suffix(".obj")) for name in strmbase.SOURCES]
    subprocess.run(wine + [str(toolchain / "VC98" / "Bin" / "LIB.EXE"), "/nologo", "/nodefaultlib",
                           "/out:" + windows_path(library), windows_path(strmiids), *objects],
                   cwd=obj_dir, env=lib_env, check=True)
    record.write_text(digest.hexdigest(), encoding="utf-8")
    print(f"Built {library} from {baseclasses}")
    return library


def build(build_dir, toolchain, source_list=None, shfolder_lib=None, directx8_config=None, resources=None,
          jobs=1, incremental=False, extra_defines=()):
    """Compile and link. jobs > 1 compiles that many units at once; incremental
    recompiles only units whose source or included project headers are newer
    than their object (and skips the link when nothing changed). The defaults
    reproduce the original one-at-a-time full build."""
    validate(toolchain)
    build_dir.mkdir(parents=True, exist_ok=True)
    wine = []
    env = os.environ.copy()
    bin_dir = toolchain / "VC98" / "Bin"
    pdb_dir = toolchain / "Common" / "MSDev98" / "Bin"
    if os.name == "nt":
        env["PATH"] = os.pathsep.join([str(bin_dir), str(pdb_dir), env["PATH"]])
    else:
        if not shutil.which("wine"):
            raise ValueError("Wine is required on Linux")
        wine = ["wine"]
        env.setdefault("WINEDEBUG", "-all")
        env["WINEPATH"] = ";".join([windows_path(bin_dir), windows_path(pdb_dir), env.get("WINEPATH", "")])
    env["INCLUDE"] = windows_path(toolchain / "VC98" / "Include")
    env["LIB"] = windows_path(toolchain / "VC98" / "Lib")
    dx_defines = []
    dx_link_args = []
    built_libraries = []
    if directx8_config:
        config = json.loads(Path(directx8_config).read_text(encoding="utf-8"))
        include_dirs = [Path(path) for path in config["include_dirs"]]
        library_dirs = [Path(path) for path in config["library_dirs"]]
        for directory in include_dirs + library_dirs:
            if not directory.is_dir():
                raise ValueError(f"DirectX configuration directory does not exist: {directory}")
        env["INCLUDE"] = ";".join(windows_path(path) for path in include_dirs) + ";" + env["INCLUDE"]
        dx_defines = ["/D" + define for define in config["defines"]]
        dx_link_args = ["/LIBPATH:" + windows_path(path) for path in library_dirs]
        libraries = list(config["libraries"])
        if config.get("directshow_sdk_root"):
            # Link the DX8 SDK BaseClasses as retail did, not VC98's STRMBASE.LIB.
            built = build_strmbase(build_dir, toolchain, Path(config["directshow_sdk_root"]), env, wine,
                                   jobs)
            built_libraries.append(built)
            libraries = ([windows_path(built)] + [name for name in libraries if not strmbase.is_strmbase(name)]
                         + strmbase.SYSTEM_LIBRARIES)
        dx_link_args.extend(libraries)
        dx_link_args.extend(config["link_options"])
    # Prevent inherited developer-shell options from silently changing the build.
    for name in ("CL", "_CL_", "LINK", "_LINK_"):
        env.pop(name, None)

    def run(tool, arguments):
        subprocess.run(wine + [str(bin_dir / tool)] + arguments, cwd=build_dir, env=env, check=True)

    source_list = source_list or ROOT / "sources.txt"
    sources = source_list.read_text(encoding="utf-8").splitlines()
    if not directx8_config and any(Path(source).name == "renderer.cpp" for source in sources):
        raise ValueError("Renderer sources require DX8 setup: run tools/directx8.py --mode wine or --mode sdk")
    project_include_dirs = [
        ROOT / "LEGO Racers 2" / "include",
        ROOT / "util",
        ROOT / "3rdparty/libogg/include",
        ROOT / "3rdparty/libvorbis/include",
    ]
    compile_flags = [
        "/nologo", "/c", "/W3", "/O2", "/Ob1", "/MT", "/Z7", "/DNDEBUG",
        "/DWIN32", "/D_WINDOWS", "/DENABLE_DECOMP_ASSERTS",
        *dx_defines,
        *["/D" + define for define in extra_defines],
        *["/I" + windows_path(directory) for directory in project_include_dirs],
    ]
    units = []
    for source in sources:
        if not source.strip():
            continue
        # Include the relative source path to prevent collisions between equal basenames.
        obj = build_dir / "obj" / Path(source).with_suffix(".obj")
        obj.parent.mkdir(parents=True, exist_ok=True)
        units.append((source, obj))
    objects = [windows_path(obj) for _, obj in units]

    # Incremental state: the compile flags and object list of the last
    # incremental build. A change in either forces a full rebuild / relink.
    flags_record = build_dir / "incremental-flags.txt"
    objects_record = build_dir / "incremental-objects.txt"
    flags_text = "\n".join(compile_flags + [str(toolchain)]) + "\n"
    objects_text = "\n".join(objects) + "\n"
    signatures_record = build_dir / "incremental-signatures.json"
    signatures = {}
    if not incremental and signatures_record.is_file():
        # A full build replaces every object, so the old record no longer describes them.
        signatures_record.unlink()
    if incremental:
        current = {source: dependency_signature(ROOT / source, project_include_dirs) for source, _ in units}
    stale = units
    if incremental and flags_record.is_file() and flags_record.read_text(encoding="utf-8") == flags_text:
        if signatures_record.is_file():
            signatures = json.loads(signatures_record.read_text(encoding="utf-8"))
        stale = [(source, obj) for source, obj in units
                 if not obj.is_file() or signatures.get(source) != current[source]]
    if incremental:
        print(f"Incremental build: {len(stale)} of {len(units)} units out of date")

    def compile_command(source, obj):
        return wine + [str(bin_dir / "CL.EXE")] + compile_flags + ["/Fo" + windows_path(obj), windows_path(ROOT / source)]

    if jobs <= 1:
        for source, obj in stale:
            subprocess.run(compile_command(source, obj), cwd=build_dir, env=env, check=True)
    else:
        from concurrent.futures import ThreadPoolExecutor

        def compile_one(unit):
            source, obj = unit
            return subprocess.run(compile_command(source, obj), cwd=build_dir, env=env,
                                  capture_output=True, text=True, errors="replace")

        failure = None
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            # map() yields in submission order, so output stays in source order.
            for (source, obj), result in zip(stale, pool.map(compile_one, stale)):
                output = (result.stdout + result.stderr).strip()
                if output and output != Path(source).name:
                    print(output)
                if result.returncode != 0:
                    if obj.is_file():
                        obj.unlink()
                    failure = failure or subprocess.CalledProcessError(result.returncode, result.args)
        if failure:
            raise failure
    if incremental:
        flags_record.write_text(flags_text, encoding="utf-8")
        # Record what each compiled object was built from. A file edited while
        # this build ran gets the pre-build signature, so it is rebuilt next time.
        for source, obj in stale:
            if obj.is_file():
                signatures[source] = current[source]
        signatures_record.write_text(json.dumps(signatures, indent=0, sort_keys=True), encoding="utf-8")
    exe = build_dir / "LEGO Racers 2.exe"
    link_needed = not (
        incremental and not stale and exe.is_file() and objects_record.is_file()
        and objects_record.read_text(encoding="utf-8") == objects_text
        and exe.stat().st_mtime >= max(path.stat().st_mtime for path in [obj for _, obj in units] + built_libraries)
    )
    pdb = build_dir / "LEGO Racers 2.pdb"
    resource_args = []
    if resources:
        resources = Path(resources).resolve()
        if not resources.is_file():
            raise ValueError(f"Compiled resource file does not exist: {resources}")
        resource_args.append(windows_path(resources))
    link_arguments = [
        "/nologo", "/machine:I386", "/subsystem:windows,4.0", "/incremental:no",
        # Keep recovered functions measurable before the real callers exist.
        # This changes link retention only; instruction generation is unchanged.
        "/opt:noref,icf", "/debug", "/pdbtype:sept", "/out:" + windows_path(exe),
        "/pdb:" + windows_path(pdb), "/map:" + windows_path(build_dir / "legoracers2.map"),
        *objects, "kernel32.lib", "user32.lib", "gdi32.lib", "advapi32.lib", "winmm.lib", "ole32.lib", windows_path(shfolder_library(toolchain, shfolder_lib)),
        *dx_link_args,
        *resource_args,
    ]
    # Isolated build directories lengthen every object path. At hundreds of
    # units, a direct argv exceeds the Windows process command-line limit and
    # Wine can fail before LINK produces any diagnostics. VC6 accepts the
    # same options in a response file, including quoted paths with spaces.
    response = build_dir / "link.rsp"
    response.write_text("\n".join(subprocess.list2cmdline([argument]) for argument in link_arguments) + "\n",
                        encoding="mbcs" if os.name == "nt" else "utf-8")
    if link_needed:
        run("LINK.EXE", ["@" + windows_path(response)])
        if incremental:
            objects_record.write_text(objects_text, encoding="utf-8")
    else:
        print("Incremental build: executable is up to date; link skipped")
    # Host paths allow Linux reccmp to read Wine-generated artifacts directly.
    config = ("project: " + json.dumps(str(reccmp_project_dir(build_dir))) + "\ntargets:\n  LEGORACERS2:\n    path: "
              + json.dumps(str(exe)) + "\n    pdb: " + json.dumps(str(pdb)) + "\n")
    (build_dir / "reccmp-build.yml").write_text(config, encoding="utf-8")
    print(f"Built {exe}\nPDB: {pdb}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD_DIR)
    parser.add_argument("--source-list", type=Path, help="Alternate source manifest for an isolated worker build")
    parser.add_argument("--shfolder-lib", type=Path, help="x86 SDK or Wine SHFOLDER import archive (also SHFOLDER_LIB)")
    parser.add_argument("--directx8-config", type=Path, default=os.environ.get("LR2_DIRECTX8_CONFIG") or
                        (DEFAULT_DIRECTX8_CONFIG if DEFAULT_DIRECTX8_CONFIG.is_file() else None),
                        help="Opt-in configuration generated by tools/directx8.py")
    parser.add_argument("--resources", type=Path, default=os.environ.get("LR2_ORIGINAL_RESOURCES") or
                        (DEFAULT_RESOURCES if DEFAULT_RESOURCES.is_file() else None),
                        help="Compiled .res generated by tools/extract_resources.py")
    parser.add_argument("--toolchain", type=Path, default=Path(os.environ.get("MSVC6_ROOT", DEFAULT_TOOLCHAIN)))
    parser.add_argument("--jobs", "-j", type=int, default=1,
                        help="Compile this many units at once (0 = one per CPU). Default 1")
    parser.add_argument("--incremental", action="store_true",
                        help="Recompile only units whose source or included project headers changed")
    parser.add_argument("--define", "-D", action="append", default=[], metavar="NAME[=VALUE]",
                        help="Extra preprocessor definition, e.g. LR2_PORTABLE to compile the portable "
                             "branch of the matching helpers (docs/porting.md). Use with --build-dir")
    args = parser.parse_args()
    jobs = args.jobs if args.jobs > 0 else (os.cpu_count() or 1)
    try:
        build(args.build_dir.resolve(), args.toolchain.resolve(), args.source_list, args.shfolder_lib,
              args.directx8_config, args.resources, jobs, args.incremental, args.define)
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Build failed: {error}\n")


if __name__ == "__main__":
    main()
