"""Big-endian loaders, tested on a little-endian PC (docs/data-formats.md).

The game's conversion code (LEGO Racers 2/include/io/files/filebyteorder.h)
is compiled with VC6 and LR2_SWAP_ON_LOAD=1 into tests/endian/endianswaptest.cpp
and run on real game files. The expected results come from the format
descriptions below, written independently of the C++ from
docs/data-formats.md: unpack each field little-endian, pack it big-endian.

A big-endian CPU sees the file's bytes unchanged; the loader's swap must turn
them into the big-endian encoding of every field, and leave byte data (names,
padding) alone. So:

- swap(file) == big-endian re-encoding of the file, for every format;
- the archive: given index files pre-swapped field by field (what the CPU's
  native reads of the fields would see), the loader's swap plus the game's
  decompressor extract the same bytes as tools/fork/gtc_extract.py;
- GameSave: a big-endian load accepts the real saves (checksums over the file
  bytes), gives the big-endian encoding, and a big-endian save writes the
  original file back byte for byte.

Needs the VC6 toolchain (MSVC6_ROOT, or .tools/msvc6-sp5 in this checkout or
the main one) and the game installation; skipped without them.
"""

import glob
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = r"C:\Program Files (x86)\LEGO Media\LEGO Racers 2"
SAVES = os.path.join(ROOT, "tools", "fork", "saves")
AVR32_GXX = r"C:\WinAVR-20100110\bin\avr32-g++.exe"

# ---------------------------------------------------------------------------
# Format descriptions (struct codes; 'f' fields are swapped as 4 raw bytes).

NAME = "9H2s"  # UTF-16 text[9] + 2 bytes padding
BUILT_CAR = "iIi3f3f" + "3fII" * 36  # .ccd, 0x2f4 bytes

FORMATS = {
    "filelist": "128sII",  # FILELIST.INF entry, 0x88
    "compress": "5I",  # COMPRESS.INF record, 0x14
    "cfg": "I3i",  # LR2.cfg, 0x10
    "ccd": BUILT_CAR,
    "gamesave": (
        # settings (GameController +0x130), 0x7fbc bytes with cookie and checksum
        "f" + NAME * 2 + "25I" + "2I2f4Ii"  # 0x00 version, 0x04 names, 0x2c, 0x90..0xb3
        + "3I" + "2I" * 2 + "2I" * 9 + "2I" * 9  # 0xb4 controller bindings, player 1
        + "3I" + "2I" * 2 + "2I" * 9 + "2I" * 9  # player 2
        + "5I" + "8i" + "I"  # 0x20c graphics, 0x220 unlocks, 0x240
        + (NAME + "f") * 75  # 0x244 best times
        + BUILT_CAR * 40  # 0x94c garage
        + "8I4II5I" + "II"  # 0x7f6c, cookie, settings checksum
        # session (StorySession), 0x1e30 bytes, then its checksum
        + "Ii" + NAME * 2 + "8I2I" + BUILT_CAR * 10
        + "IiiII2III8iIfI" + "I"
    ),
}

RECORD_SIZES = {"filelist": 0x88, "compress": 0x14, "cfg": 0x10, "ccd": 0x2F4, "gamesave": 0x9DF0}


def big_endian(fmt, data):
    """Re-encode `data` (records of `fmt`, little-endian) field by field."""
    fmt = fmt.replace("f", "I")
    size = struct.calcsize("<" + fmt)
    assert len(data) % size == 0, (len(data), size)
    out = bytearray()
    for offset in range(0, len(data), size):
        out += struct.pack(">" + fmt, *struct.unpack_from("<" + fmt, data, offset))
    return bytes(out)


def big_endian_parts(data, parts):
    """`data` with each (offset, fmt[, count]) part (count records of fmt,
    default 1) re-encoded big-endian; the bytes between the parts (names,
    padding) stay as they are."""
    out = bytearray(data)
    for part in parts:
        offset, fmt = part[:2]
        count = part[2] if len(part) > 2 else 1
        size = struct.calcsize("<" + fmt.replace("f", "I")) * count
        out[offset:offset + size] = big_endian(fmt, data[offset:offset + size])
    return bytes(out)


def archive_files(suffix):
    """(name, data) of every archived file whose name ends with `suffix`."""
    sys.path.insert(0, os.path.join(ROOT, "tools", "fork"))
    import gtc_extract  # opens the game files

    return [(name, gtc_extract.read(offset, size)) for name, offset, size in gtc_extract.entries
            if name.upper().endswith(suffix.upper())]


# Asset layouts (docs/data-formats.md), as lists of (offset, fmt) parts.


def skeleton_parts(data):
    # .BSB: magic, 7 header words; bones s16 index, s16 parent, f32[4], f32[3]
    bones, bone_offset = struct.unpack_from("<iI", data, 0x10)
    return [(8, "7I"), (bone_offset, "2h7f", bones)]


def animation_parts(data):
    # .BSA: 0x20 header, then frames of f32 words
    return [(8, "2I2hfIf"), (0x20, "I", (len(data) - 0x20) // 4)]


# centre, column, row, corners; 4 grids: u32 vertex offset, s16 columns, rows,
# u32 edge offset, s16[8] edge offsets, u8[4] selection; f32[2]; s8 bytes
TERRAIN_TILE = "3f2h32f" + "IhhI8h4s" * 4 + "2f" + "8s"  # 0x120


def terrain_parts(data, tile_columns, tile_rows):
    """TerrData.tdf for a tile grid, or None when the sizes do not fit."""
    layers, columns, rows, scale, mips, details, edges = struct.unpack_from("<3ifi2i", data, 4)
    tiles = tile_columns * tile_rows
    width, height = columns // tile_columns + 1, rows // tile_rows + 1
    parts = [(0, "8I")]
    offset = 32
    w, h = width, height
    for level in range(mips):  # height points: u16 height, s8[3] normal, u8 flags, u16 weights
        if level:
            w, h = (w - 1) // 2 + 1, (h - 1) // 2 + 1
        parts.append((offset, "H4sH", w * h * tiles))
        offset += w * h * tiles * 8
    w, h = width, height
    for level in range(1, min(details, 5)):  # edge heights
        parts.append((offset, "H", 2 * (w + h) * tiles))
        offset += 4 * (w + h) * tiles
        w, h = (w - 1) // 2 + 1, (h - 1) // 2 + 1
    parts.append((offset, TERRAIN_TILE, tiles))
    offset += 0x120 * tiles
    parts.append((offset, "I", tiles))  # draw order
    offset += 4 * tiles
    distant = (columns // 128 + 1) * (rows // 128 + 1) * 256  # 16 x 16 regions
    parts.append((offset, "8f", distant))  # position, normal, u, v
    offset += 0x20 * distant
    return parts if offset == len(data) else None


MDL1, LDL1, MDL2 = 0x314C444D, 0x314C444C, 0x324C444D
GEO0, GEO1, P2G0 = 0x304F4547, 0x314F4547, 0x30473250
MODEL_PRIMITIVE = "4H3IIh2B" + "ih2B" * 4  # 0x3c
MODEL_VERTEX_DESCRIPTION = "4I2i2H4s2I"  # 0x28
BLEND_VERTEX = ("3f2H" * 2) + "3fHH"  # 0x30: two influences, unused, count, padding


def _u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def collision_parts(data, offset, parts):
    """COLD block (CollisionResource as stored); returns its end."""
    compound, simple = struct.unpack_from("<2I", data, offset + 4)
    spheres, boxes = struct.unpack_from("<2i", data, offset + 0x14)
    transforms, children = _u32(data, offset + 0x40), _u32(data, offset + 0x48)
    parts.append((offset, "I4I2if6f2Ii2IiI", 1))  # 0x50
    offset += 0x50
    meshes = []
    if compound:
        indices, vertices, triangles = struct.unpack_from("<i8x2i", data, offset + 4)
        meshes.append((indices, triangles, vertices))
        parts.append((offset, "Ii2I2i" + "6f24f3I6f8f2f" + "9I", 1))  # 0x100
        offset += 0x100
    if simple:
        vertices, triangles = struct.unpack_from("<2i", data, offset + 0xC)
        meshes.append((0, triangles, vertices))
        parts.append((offset, "I2I2i", 1))
        offset += 0x14
    parts.append((offset, "5f", spheres)); offset += 0x14 * spheres
    parts.append((offset, "15f", boxes)); offset += 0x3C * boxes
    for indices, triangles, vertices in meshes:
        parts.append((offset, "H", indices)); offset += 2 * indices
        parts.append((offset, "3I4f", triangles)); offset += 0x1C * triangles
        parts.append((offset, "6f", vertices)); offset += 0x18 * vertices
    if children:
        parts.append((offset, "12f", transforms)); offset += 0x30 * transforms
        parts.append((offset, "I", transforms + children)); offset += 4 * (transforms + children)
        for _ in range(children):
            offset = collision_parts(data, offset, parts)
    return offset


def model_parts(data):
    """.MD2 (docs/data-formats.md) as (offset, fmt, count) parts, and the
    chunk tags seen."""
    parts, tags = [], []
    signature = _u32(data, 0)
    parts.append((0, "I"))
    offset = 4
    if signature > LDL1:
        parts.append((offset, "I")); offset += 4
    parts.append((offset, "3fI")); offset += 16  # origin, unknown
    if signature >= MDL1:
        present = _u32(data, offset + 4)
        parts.append((offset, "2I")); offset += 8
        if present:
            parts.append((offset, "10f")); offset += 40  # box, yaw
        parts.append((offset, "16f")); offset += 64  # colours, unused
    bitmaps = _u32(data, offset)
    parts.append((offset, "i")); offset += 4
    parts.append((offset, "256s2I", bitmaps)); offset += 0x108 * bitmaps
    materials = _u32(data, offset)
    parts.append((offset, "i")); offset += 4
    if signature < MDL2:
        parts.append((offset, "7I", materials)); offset += 0x1C * materials
    else:
        parts.append((offset, "18fI8sI", materials)); offset += 0x58 * materials
    geometry = GEO0
    if signature >= MDL1:
        geometry, size = struct.unpack_from("<2I", data, offset)
        parts.append((offset, "2I")); offset += 8
        if geometry == P2G0:  # PS2 packets: skipped, left as they are
            offset += size
            geometry = _u32(data, offset)
            parts.append((offset, "2I")); offset += 8
    if geometry in (GEO0, GEO1):
        groups = _u32(data, offset)
        parts.append((offset, "i")); offset += 4
        for _ in range(groups):
            if geometry == GEO1:
                primitives, vectors = struct.unpack_from("<iI", data, offset + 8)
                parts.append((offset, "5I")); offset += 0x14
                if vectors:
                    parts.append((offset, "3f", primitives)); offset += 12 * primitives
            else:
                primitives = _u32(data, offset)
                parts.append((offset, "i")); offset += 4
            for _ in range(primitives):
                count = struct.unpack_from("<H", data, offset)[0]
                parts.append((offset, MODEL_PRIMITIVE)); offset += 0x3C
                stride, vertices = struct.unpack_from("<i6xH", data, offset + 0x10)
                parts.append((offset, MODEL_VERTEX_DESCRIPTION)); offset += 0x28
                parts.append((offset, "I", stride * vertices // 4)); offset += stride * vertices
                if signature < MDL1:
                    kind = _u32(data, offset)
                    indices = {0: 3 * count, 1: count + 2, 2: count + 2, 3: 2 * count, 4: count + 1}.get(kind, count)
                    parts.append((offset, "i")); offset += 4
                else:
                    indices = _u32(data, offset + 8)
                    parts.append((offset, "3i")); offset += 12
                parts.append((offset, "H", indices)); offset += 2 * indices
    while offset + 4 <= len(data):
        tag, = struct.unpack_from("<4s", data, offset)
        if tag == b"\0\0\0\0":
            offset += 4
            break
        size = _u32(data, offset + 4)
        tags.append(tag)
        parts.append((offset, "2I")); offset += 8
        end = offset + size
        if tag == b"SHA0":
            faces = _u32(data, offset)
            parts.append((offset, "I")); parts.append((offset + 4, "3f", faces)); offset += 4 + 12 * faces
            edges = _u32(data, offset)
            parts.append((offset, "I")); parts.append((offset + 4, "6f2H2hI", edges)); offset += 4 + 0x24 * edges
        elif tag == b"SKN0":
            blend, blend_bytes = struct.unpack_from("<2I", data, offset)
            assert blend_bytes == 0x30 * blend
            parts.append((offset, "2I")); parts.append((offset + 8, BLEND_VERTEX, blend))
            offset += 8 + blend_bytes
            groups = _u32(data, offset)
            parts.append((offset, "i")); offset += 4
            for _ in range(groups):
                vertices, lookup = struct.unpack_from("<iI", data, offset)
                assert lookup == 2 * vertices
                parts.append((offset, "iI")); parts.append((offset + 8, "H", vertices))
                offset += 8 + lookup
        elif tag == b"COLD" and size:
            offset = collision_parts(data, offset, parts)
        else:
            offset = end
        assert offset == end, (tag, offset, end)
    assert offset == len(data), (offset, len(data))
    return parts, tags


# World record bodies by class, from 0x34 to the end of the body (after the
# GameObjectTemplate: u32 flags, two char[0x18] names), from the class
# templates and constructors in the source (docs/data-formats.md); "Ns" is
# bytes (names, paths, u8[4] colours). Every retail class is listed.
PLACED_MODEL = "10f128s"  # position, rotation, scale, model path (0x34..0xdc)
PHYSICAL_MODEL = "3f4f2fIf3f128sI"  # physics parameters, path, flags (0x34..0xf0)
SKINNED_MODEL = PHYSICAL_MODEL + "128s128s"  # skeleton and skin paths
MATERIAL = "16f2fI8sI"  # RendererAuxiliaryResourceRecord, 0x58
WORLD_CLASSES = {
    "cGeneralStatic": PLACED_MODEL,
    "cMergedGeneralStatic": PLACED_MODEL,
    "cGoldenBrick": PLACED_MODEL,
    "cGeneralMobile": PHYSICAL_MODEL,
    "cBonusPickup": PHYSICAL_MODEL,
    "cSkeleton": SKINNED_MODEL,
    "cLegoStomperMech": SKINNED_MODEL,
    "cWeaponPickup": PLACED_MODEL + "I",
    "cThePits": PLACED_MODEL + "I",
    "cBonusVortex": PLACED_MODEL + "I",
    "cAwardDisplay": PLACED_MODEL + "128si",
    "cPatch": PLACED_MODEL + "7I128s2I2fI4s3IfIII",  # after the model: never read
    "cThrusterMobile": PHYSICAL_MODEL + "4s4s4si",  # three byte colours, flare kind
    "cWheel": PHYSICAL_MODEL + "3f3f3ff6fII",
    "cSkyBox": "128s",
    "cLegoTerrain": PLACED_MODEL + "I3f2i4f" + "4I3f" + "I16I",  # ..., material properties, flags, surfaces
    "cAISection": "17I2HI" + "8fI" * 8,  # index, next, previous, marked, ?, ?, route points
    "cAIQuad": "15f9I2H",  # corners, a vector, index, next[8], marked, speed
    "cAISupervisor": "IIIi",
    "cCheckPoint": PLACED_MODEL + "i4i4ffi30f3f3ff",
    "cCheckPointSupervisor": "ii" + "24s" * 8,
    "cMapMarker": "3fii",
    "cKillBox": "6f",
    "cKillSphere": "4f",
    "cWorldProperties": "f",
    "cSplineLinker": "24s24sfIfffffI",
    "cSplineSkeleton": "24s24s4f",
    "cSpinner": "3ff3f3f",
    "cFoyerStartPos": "3f4fi",
    "cRaceStartPos": "8I",
    "cCinematicCamera": "8I",
    "cCinematicTarget": "5f",
    "cCamera": "4i4f3fIf",
    "cScriptTrigger": "4f128s128sI",
    "cFoyerHotSpot": "3ffi",
    "cMiniFig": "I3f4f",
    "cLayerManager": "8II" + "24s" * 28 + "80I" + "24s" * 10,
    "cSurfaceManager": "3f4shH" * 64 + "24s" * 64,
    "cAmbientLight": "4s",
    "cDirectionalLight": "12f3f",
    "cPointLight": "12f3ffffI",
    "cModelAndSpotLight": "12f3ffIfI3f3f128s",
    "cSpotLightLinker": "24s2f",
    "Sound": "24s24s128s24s3f4I2f4I6fI",
    "cReverbGateway": "3f4f2fI",
    "cReverbArea": "2f2I",
    "cReverbInit": "6IIff",
    "cWaterSheet": "128s128s3f4f2i4ffif" + MATERIAL + "2f",
    "cWaterFall": "24si4sf2f24sf",
    "cWaterCourse": "128s128s3f" + MATERIAL + "4f2iIi" + "5f" * 32,
    "cSea": "24s128s128s3f4sf",
    "cSteamPoint": "3f4f4s9f24s3fI",
    "cClouds": "3i3f3f3f3f256sI3f",
    "cFlareCircle": "3ffif4si",
    "cSunFlare": "4f3f",
    "cLightning": "6f2i7f",
    "cBoulderSpitter": "4f3f4f",
    "cFireWork": "3ff",
    "cWorldSnow": "iI",
    "cWorldRain": "i",
    "cShootingStars": "if",
}


def world_parts(data):
    parts = [(4, "I")]  # version after "RC2W"
    offset, unconverted = 8, 0
    while offset < len(data):
        assert data[offset:offset + 4] == b"OBMG"
        name = data[offset + 4:offset + 0x20].split(b"\0")[0].decode()
        size = _u32(data, offset + 0x20)
        parts.append((offset + 0x20, "2I"))  # size, template flags
        body = offset + 0x24
        if name == "cSpline":  # s32 closed, count, u32, f32, segments f32[7] + u32
            count = _u32(data, body + 0x38)
            assert size == 0x44 + 0x20 * count
            parts.append((body + 0x34, "iiIf" + "7fI" * count))
        elif name in WORLD_CLASSES:
            fmt = WORLD_CLASSES[name]
            assert struct.calcsize("<" + fmt) == size - 0x34, (name, size)
            parts.append((body + 0x34, fmt))
        else:
            unconverted += 1
        offset = body + size
    return parts, unconverted


# ---------------------------------------------------------------------------
# Building the harness.


def find_toolchain():
    candidates = [os.environ.get("MSVC6_ROOT", ""), os.path.join(ROOT, ".tools", "msvc6-sp5")]
    try:
        common = subprocess.run(
            ["git", "-C", ROOT, "rev-parse", "--git-common-dir"], capture_output=True, text=True, check=True
        ).stdout.strip()
        candidates.append(os.path.join(os.path.dirname(os.path.abspath(os.path.join(ROOT, common))), ".tools", "msvc6-sp5"))
    except (OSError, subprocess.CalledProcessError):
        pass
    for path in candidates:
        if path and os.path.isfile(os.path.join(path, "VC98", "Bin", "cl.exe")):
            return path
    return None


def build_harness(out_dir):
    toolchain = find_toolchain()
    if toolchain is None or os.name != "nt":
        return None
    bin_dir = os.path.join(toolchain, "VC98", "Bin")
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([bin_dir, os.path.join(toolchain, "Common", "MSDev98", "Bin"), env["PATH"]])
    env["INCLUDE"] = os.path.join(toolchain, "VC98", "Include")
    env["LIB"] = os.path.join(toolchain, "VC98", "Lib")
    for name in ("CL", "_CL_"):
        env.pop(name, None)
    os.makedirs(out_dir, exist_ok=True)
    env["TMP"] = env["TEMP"] = out_dir
    exe = os.path.join(out_dir, "endianswaptest.exe")
    sources = [
        os.path.join(ROOT, "tests", "endian", "endianswaptest.cpp"),
        os.path.join(ROOT, "LEGO Racers 2", "src", "io", "compression", "gtccompression.cpp"),
    ]
    subprocess.run(
        [
            os.path.join(bin_dir, "cl.exe"),
            "/nologo",
            "/O2",
            "/MT",
            "/W3",
            "/DLR2_PORTABLE",
            "/DLR2_SWAP_ON_LOAD=1",
            "/I" + os.path.join(ROOT, "LEGO Racers 2", "include"),
            "/I" + os.path.join(ROOT, "util"),
            "/Fo" + out_dir + "\\",
            "/Fe" + exe,
        ]
        + sources,
        env=env,
        check=True,
        capture_output=True,
    )
    return exe


class EndianSwapTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="lr2-endian-")
        try:
            cls.exe = build_harness(os.path.join(cls.tmp, "build"))
        except subprocess.CalledProcessError as error:
            raise AssertionError("harness build failed:\n" + error.stdout.decode(errors="replace"))
        cls.have_game = os.path.isfile(os.path.join(GAME, "GAMEDATA.GTC"))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def setUp(self):
        if self.exe is None:
            self.skipTest("VC6 toolchain not found")

    def need_game(self):
        if not self.have_game:
            self.skipTest("game installation not found")

    def run_harness(self, *args):
        return subprocess.run([self.exe] + list(args), check=True, capture_output=True, text=True).stdout

    def swap(self, fmt, data):
        src = os.path.join(self.tmp, "in.bin")
        dst = os.path.join(self.tmp, "out.bin")
        with open(src, "wb") as f:
            f.write(data)
        self.run_harness("swap", fmt, src, dst)
        with open(dst, "rb") as f:
            return f.read()

    def check_format(self, fmt, data):
        swapped = self.swap(fmt, data)
        self.assertEqual(len(swapped), len(data))
        expected = big_endian(FORMATS[fmt], data)
        if swapped != expected:
            first = next(i for i in range(len(data)) if swapped[i] != expected[i])
            self.fail("%s: first difference at 0x%x" % (fmt, first))
        self.assertEqual(self.swap(fmt, swapped), data)

    def test_format_sizes(self):
        for fmt, size in RECORD_SIZES.items():
            self.assertEqual(struct.calcsize("<" + FORMATS[fmt]), size, fmt)

    def test_archive_index(self):
        self.need_game()
        for fmt, name in (("filelist", "FILELIST.INF"), ("compress", "COMPRESS.INF")):
            with open(os.path.join(GAME, name), "rb") as f:
                self.check_format(fmt, f.read())

    def test_display_config(self):
        self.check_format("cfg", struct.pack("<I3i", 0xC0F1C0F1, 1024, 768, 32))

    def test_default_cars(self):
        self.need_game()
        sys.path.insert(0, os.path.join(ROOT, "tools", "fork"))
        import gtc_extract  # opens the game files

        cars = [e for e in gtc_extract.entries if e[0].upper().endswith(".CCD")]
        self.assertGreaterEqual(len(cars), 46)
        for name, offset, size in cars:
            data = gtc_extract.read(offset, size)
            self.assertEqual(size, 0x2F4, name)
            self.check_format("ccd", data)
            self.assertEqual(struct.unpack_from("<I", data, 4)[0], 0x13, name)

    def test_localized_strings(self):
        self.need_game()
        sys.path.insert(0, os.path.join(ROOT, "tools", "fork"))
        import gtc_extract  # opens the game files

        files = [e for e in gtc_extract.entries if "LEGO STRINGS." in e[0].upper() and not e[0].upper().endswith(".TXT")]
        self.assertEqual(len(files), 9)
        for name, offset, size in files:
            data = gtc_extract.read(offset, size)
            # u32 N, N + 2 u32, u32 count, count x (char key[12], u32 offset), u16 text
            words = struct.unpack_from("<I", data)[0] + 4
            count = struct.unpack_from("<I", data, (words - 1) * 4)[0]
            text = words * 4 + count * 0x10
            fmt = "%dI" % words + "12sI" * count + "%dH" % ((size - text) // 2) + "%ds" % ((size - text) % 2)
            swapped = self.swap("strings", data)
            self.assertEqual(swapped, big_endian(fmt, data), name)
            # The first string, read back big-endian, is text.
            first = struct.unpack_from("<I", data, words * 4 + 12)[0]
            self.assertLess(first, size, name)

    def swap_many(self, fmt, datas):
        """The harness's conversion of each of `datas`, in one run."""
        folder = tempfile.mkdtemp(dir=self.tmp)
        lines = []
        for number, data in enumerate(datas):
            src = os.path.join(folder, "%d.in" % number)
            with open(src, "wb") as f:
                f.write(data)
            lines.append("%s %s %s\n" % (fmt, src, os.path.join(folder, "%d.out" % number)))
        listing = os.path.join(folder, "list.txt")
        with open(listing, "w") as f:
            f.writelines(lines)
        self.run_harness("batch", listing)
        results = []
        for number in range(len(datas)):
            with open(os.path.join(folder, "%d.out" % number), "rb") as f:
                results.append(f.read())
        shutil.rmtree(folder, ignore_errors=True)
        return results

    def check_parts(self, fmt, name, data, parts):
        self.check_many(fmt, [(name, data, parts)])

    def check_many(self, fmt, items):
        """items: (name, data, parts); each converted file must equal its
        big-endian re-encoding."""
        for start in range(0, len(items), 500):
            chunk = items[start:start + 500]
            for (name, data, parts), swapped in zip(chunk, self.swap_many(fmt, [i[1] for i in chunk])):
                expected = big_endian_parts(data, parts)
                if swapped != expected:
                    first = next(i for i in range(len(data)) if swapped[i] != expected[i])
                    self.fail("%s %s: first difference at 0x%x" % (fmt, name, first))

    def test_skeletons(self):
        self.need_game()
        files = archive_files(".BSB")
        self.assertEqual(len(files), 20)
        for name, data in files:
            self.assertEqual(data[:8], b"SKELBIN\0", name)
            self.assertEqual(struct.unpack_from("<2I", data, 8), (2, len(data)), name)
        self.check_many("bsb", [(name, data, skeleton_parts(data)) for name, data in files])

    def test_animations(self):
        self.need_game()
        files = archive_files(".BSA")
        self.assertEqual(len(files), 150)
        for name, data in files:
            self.assertEqual(data[:8], b"ANIMBIN\0", name)
            frames, quaternions = struct.unpack_from("<h6xI", data, 0x10)
            self.assertEqual(len(data), 0x20 + frames * (0x18 + quaternions * 16), name)
        self.check_many("bsa", [(name, data, animation_parts(data)) for name, data in files])

    def test_textures(self):
        self.need_game()
        files = archive_files(".MIP") + archive_files(".TGA")
        self.assertGreaterEqual(len(files), 3500)
        items = []
        for name, data in files:
            id_length, image_type, bits = data[0], data[2], data[16]
            self.assertIn(image_type, (1, 2, 3), name)
            parts = []
            if id_length == 20:
                self.assertEqual(data[18:22], b"AIF1", name)
                parts.append((18, "5I"))  # magic, mip levels, three flags
            if bits == 16:  # ARGB1555 words (none in retail)
                start = 18 + id_length
                parts.append((start, "%dH" % ((len(data) - start) // 2)))
            items.append((name, data, parts))
        self.check_many("tga", items)

    def test_terrain(self):
        self.need_game()
        files = archive_files("\\TERRDATA.TDF")
        self.assertEqual(len(files), 9)
        grids = {}
        for name, data in files:
            fits = [(c, r) for c in (8, 16, 32, 64) for r in (8, 16, 32, 64)
                    if terrain_parts(data, c, r) is not None]
            self.assertEqual(len(fits), 1, name)  # the tile grid is not in the file
            grids.setdefault(fits[0], []).append((name, data, terrain_parts(data, *fits[0])))
        for grid, items in grids.items():
            self.check_many("tdf%dx%d" % grid, items)

    def test_models(self):
        self.need_game()
        files = archive_files(".MD2")
        self.assertEqual(len(files), 1021)
        items = []
        kinds = {}
        for name, data in files:
            parts, tags = model_parts(data)
            for key in [data[:4]] + tags:
                kinds[key] = kinds.get(key, 0) + 1
            items.append((name, data, parts))
        # 1003 MDL2, 14 MDL0, 4 MDL1; collision in all, skins in 19, shadows in 11
        self.assertEqual((kinds[b"MDL2"], kinds[b"MDL0"], kinds[b"MDL1"]), (1003, 14, 4))
        self.assertEqual((kinds[b"COLD"], kinds[b"SKN0"], kinds[b"SHA0"]), (1021, 19, 11))
        self.check_many("md2", items)

    def test_worlds(self):
        self.need_game()
        files = archive_files(".WRL")
        self.assertEqual(len(files), 5)
        records, classes = 0, set()
        for name, data in files:
            self.assertEqual(data[:4], b"RC2W", name)
            parts, unconverted = world_parts(data)
            self.assertEqual(unconverted, 0, name)  # every record has a layout
            self.check_parts("wrl", name, data, parts)
            src = os.path.join(self.tmp, "world.bin")
            with open(src, "wb") as f:
                f.write(data)
            reported = self.run_harness("swap", "wrl", src, os.path.join(self.tmp, "world.out"))
            self.assertEqual(int(reported), 0, name)
            offset = 8
            while offset < len(data):
                classes.add(data[offset + 4:offset + 0x20].split(b"\0")[0])
                records += 1
                offset += 0x24 + _u32(data, offset + 0x20)
        self.assertEqual((records, len(classes)), (13016, 61))

    def test_occlusion(self):
        self.need_game()
        files = archive_files("\\OCCLUSION DATA")
        self.assertEqual(len(files), 9)
        items = []
        for name, data in files:
            version, width, depth = struct.unpack_from("<3I", data)
            self.assertEqual(version, 3, name)
            smallest = min(width, depth)
            levels = (smallest & -smallest).bit_length()  # trailing zero bits + 1
            sizes = [(width >> level) * (depth >> level) for level in range(levels)]
            visibility = (width * depth + 1) * sum((s + 3) // 4 for s in sizes)
            self.assertEqual(len(data), 12 + visibility + 0x20 * sum(sizes), name)
            # 2-bit visibility codes are bytes; the nodes are f32[7] + u32 state
            items.append((name, data, [(0, "3I"), (12 + visibility, "7fI" * sum(sizes))]))
        self.check_many("occlusion", items)

    def test_saved_games(self):
        saves = sorted(glob.glob(os.path.join(SAVES, "*.GameSave")))
        self.assertTrue(saves)
        for path in saves:
            with open(path, "rb") as f:
                data = f.read()
            self.check_format("gamesave", data)

            # Big-endian load: accepted, converted, checksums consistent.
            converted = os.path.join(self.tmp, "converted.bin")
            self.assertEqual(self.run_harness("loadsave", path, converted).split(), ["ok", "consistent"], path)
            with open(converted, "rb") as f:
                image = f.read()
            expected = big_endian(FORMATS["gamesave"], data)
            for offset in range(0, len(image), 4):
                if offset in (0x7FB8, 0x9DEC):  # checksums of the converted image
                    continue
                self.assertEqual(image[offset:offset + 4], expected[offset:offset + 4], "%s 0x%x" % (path, offset))

            # Big-endian save of that image: the original file again.
            written = os.path.join(self.tmp, "written.bin")
            self.run_harness("savesave", converted, written)
            with open(written, "rb") as f:
                self.assertEqual(f.read(), data, path)

            # A damaged save is refused, as on little-endian.
            # (a byte next to non-zero ones, so that the sum of products changes)
            spot = next(i for i in range(1, 0x7FB0) if data[i - 1] and data[i + 1])
            damaged = bytearray(data)
            damaged[spot] ^= 0x55
            bad = os.path.join(self.tmp, "damaged.bin")
            with open(bad, "wb") as f:
                f.write(damaged)
            self.assertEqual(self.run_harness("loadsave", bad, converted).split(), ["bad"])

    def test_big_endian_compiler(self):
        # avr32-g++ (WinAVR) is big-endian, like the Wii's PowerPC GCC: the
        # switch must turn on by itself and the conversion code must compile.
        gcc = os.environ.get("LR2_BIG_ENDIAN_GXX", AVR32_GXX)
        if not os.path.isfile(gcc):
            self.skipTest("no big-endian GCC")
        source = os.path.join(self.tmp, "becheck.cpp")
        with open(source, "w") as f:
            f.write(
                '#include "io/files/filebyteorder.h"\n'
                '#include "io/files/assetbyteorder.h"\n'
                "#if !LR2_BIG_ENDIAN || !LR2_SWAP_ON_LOAD\n#error big-endian not detected\n#endif\n"
                "int Check(void* p_save) { SwapSavedGame(p_save); SwapBuiltCar(p_save);\n"
                "  SwapArchiveFileEntries(p_save, 1);\n"
                "  SwapSkeletonFile(p_save, 0x100); SwapAnimationHeader(p_save); SwapAnimationBody(p_save, 8);\n"
                "  SwapOcclusionNodes(p_save, 1); SwapTgaFile(p_save, 0x40);\n"
                "  SwapTerrainFile(p_save, 0x100, 1, 1); SwapModelFile(p_save, 0x100);\n"
                "  SwapWorldFile(p_save, 0x100);\n"
                "  return ConvertSavedGameFromFile(p_save); }\n"
            )
        result = subprocess.run(
            [gcc, "-fsyntax-only", "-Wall", "-I" + os.path.join(ROOT, "LEGO Racers 2", "include"),
             "-I" + os.path.join(ROOT, "util"), "-I" + os.path.join(ROOT, "port", "include"), source],
            capture_output=True, text=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_archive_end_to_end(self):
        self.need_game()
        sys.path.insert(0, os.path.join(ROOT, "tools", "fork"))
        import gtc_extract

        index = {}
        for fmt, name in (("filelist", "FILELIST.INF"), ("compress", "COMPRESS.INF")):
            with open(os.path.join(GAME, name), "rb") as f:
                path = os.path.join(self.tmp, name + ".be")
                with open(path, "wb") as out:
                    out.write(big_endian(FORMATS[fmt], f.read()))
                index[fmt] = path

        # A spread of files: first, last, the largest, a few in between.
        entries = gtc_extract.entries
        chosen = [entries[0], entries[-1], max(entries, key=lambda e: e[2])]
        chosen += [entries[i] for i in range(0, len(entries), max(1, len(entries) // 12))]
        out_dir = os.path.join(self.tmp, "extracted")
        os.makedirs(out_dir, exist_ok=True)
        self.run_harness(
            "gtc", index["filelist"], index["compress"], os.path.join(GAME, "GAMEDATA.GTC"), out_dir,
            *[e[0] for e in chosen]
        )
        for number, (name, offset, size) in enumerate(chosen):
            with open(os.path.join(out_dir, str(number)), "rb") as f:
                self.assertEqual(f.read(), gtc_extract.read(offset, size), name)


if __name__ == "__main__":
    unittest.main()
