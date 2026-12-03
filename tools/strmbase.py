#!/usr/bin/env python3
"""Build STRMBASE.lib from the DirectX 8.0 SDK BaseClasses sample.

Retail links the DirectShow base classes as built from the DirectX 8.0 SDK
sample (samples/multimedia/directshow/baseclasses) with VC6 and the sample
project's Release settings; the VC98 STRMBASE.LIB (1997) is an older version
whose bodies differ. See docs/library-identification.md. tools/build.py and
CMake both build this library from the configured `directshow_sdk_root` and
link it in place of any STRMBASE.LIB named by the DirectX configuration.
"""

from pathlib import Path

# baseclasses.dsp, "BaseClasses - Win32 Release": /MT /W3 /Gi /GX /O2 with
# these defines. /Gi, /FD and the precompiled header do not change code. No
# debug records, as with the archived SDK/CRT libraries: with /Z7 the linker's
# identical-code folding gives folded game functions (IsApplicationDevelopmentMode)
# a BaseClasses procedure name in the PDB and reccmp loses their pairing.
COMPILE_FLAGS = ["/nologo", "/c", "/MT", "/W3", "/GX", "/O2",
                 "/DNDEBUG", "/DWIN32", "/D_MBCS", "/D_LIB", "/D_WIN32_DCOM"]

# The sample project's source files, in its order.
SOURCES = [
    "amextra.cpp", "amfilter.cpp", "amvideo.cpp", "combase.cpp", "cprop.cpp",
    "ctlutil.cpp", "ddmm.cpp", "dllentry.cpp", "dllsetup.cpp", "mtype.cpp",
    "outputq.cpp", "pstream.cpp", "pullpin.cpp", "refclock.cpp", "renbase.cpp",
    "schedule.cpp", "seekpt.cpp", "source.cpp", "strmctl.cpp", "sysclock.cpp",
    "transfrm.cpp", "transip.cpp", "videoctl.cpp", "vtrans.cpp", "winctrl.cpp",
    "winutil.cpp", "wxdebug.cpp", "wxlist.cpp", "wxutil.cpp",
]


# wxutil.obj's WriteBSTR/FreeBSTR need OLEAUT32. Retail imports nothing from
# it: its /OPT:REF link dropped those unused functions and the import, which
# this rebuild's /OPT:NOREF link keeps.
SYSTEM_LIBRARIES = ["oleaut32.lib"]


def _child(directory, name):
    for candidate in Path(directory).iterdir():
        if candidate.name.lower() == name.lower():
            return candidate
    return None


def sdk_inputs(sdk_root):
    """(BaseClasses directory, SDK include directory, strmiids.lib) under sdk_root."""
    root = Path(sdk_root)
    baseclasses = root
    for component in ("samples", "multimedia", "directshow", "baseclasses"):
        baseclasses = _child(baseclasses, component) if baseclasses else None
    include = _child(root, "include")
    lib = _child(root, "lib")
    strmiids = _child(lib, "strmiids.lib") if lib else None
    if baseclasses is None or include is None or strmiids is None:
        raise ValueError(f"DirectX 8 SDK BaseClasses sample, include or lib/strmiids.lib not found under {root}")
    missing = [name for name in SOURCES if _child(baseclasses, name) is None]
    if missing:
        raise ValueError(f"BaseClasses sample is missing {', '.join(missing)}")
    return baseclasses, include, strmiids


def library_path(build_dir):
    return Path(build_dir) / "strmbase" / "STRMBASE.lib"


def is_strmbase(name):
    return Path(name).name.lower() == "strmbase.lib"
