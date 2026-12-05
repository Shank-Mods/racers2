"""Round trips of the format converters (tools/modding): text, cars,
textures, models. Synthetic cases always run; the retail cases need the
installed game (reccmp-user.yml) and read files straight from its archive."""
import json
import math
import os
import struct
import unittest
import zlib

from modding_common import game_archive

import audio  # noqa: E402
import cars  # noqa: E402
import collisioncheck  # noqa: E402
import modelimport  # noqa: E402
import models  # noqa: E402
import pngio  # noqa: E402
import strings  # noqa: E402
import textures  # noqa: E402
import worlds  # noqa: E402

LANGUAGES = ("AME", "BRI", "DAN", "DUT", "FRE", "GER", "ITA", "SPA", "SWE")


def retail(name):
    arc = game_archive()
    return arc.read(name) if arc else None


def retail_names(suffix, limit=None):
    arc = game_archive()
    names = [e.name for e in arc.entries if e.name.endswith(suffix)]
    return names[:limit] if limit else names


def tga(width, height, bpp, levels, palette=None, image_id=None):
    t = textures.Texture()
    cmap = palette is not None
    image_id = image_id if image_id is not None else (
        b"AIF1" + struct.pack("<IIII", levels, 1, 1, 0))
    t.header = [len(image_id), 1 if cmap else 0, 1 if cmap else 2, 0, 256 if cmap else 0, 32 if cmap else 0,
                0, 0, width, height, bpp, 0]
    t.image_id = image_id
    t.palette = palette or b""
    pixel = bpp // 8
    for w, h in textures.level_sizes(width, height, levels):
        t.levels.append((w, h, bytes((i * 7 + w) % 256 for i in range(w * h * pixel))))
    return t


class StringsTest(unittest.TestCase):
    def sample(self):
        charmap = [(c, i) for i, c in enumerate(sorted(set(map(ord, " ABCDEFGHIJKLMNOPQRSTUVWXYZ\\~!"))))]
        return strings.StringFile(charmap, [("ON", "ON"), ("MULTI", "A\r\nB"), ("SLASH", "A\\NB"),
                                            ("EMPTY", ""), ("TAB", "A\tB")])

    def test_synthetic_round_trip(self):
        sf = self.sample()
        data = strings.build(sf)
        self.assertEqual(strings.build(strings.parse(data)), data)
        text = strings.to_text(strings.parse(data))
        self.assertIn("[MULTI]\nA\\r\\nB\n", text)
        self.assertIn("[SLASH]\nA\\\\NB\n", text)
        self.assertEqual(strings.build(strings.from_text(text)), data)
        # Windows line ends from an editor are accepted.
        self.assertEqual(strings.build(strings.from_text(text.replace("\n", "\r\n"))), data)

    def test_edit_and_font_check(self):
        sf = self.sample()
        text = strings.to_text(sf).replace("[ON]\nON\n", "[ON]\nON AIR\n")
        edited = strings.parse(strings.build(strings.from_text(text)))
        self.assertEqual(edited.get("ON"), "ON AIR")
        with self.assertRaises(ValueError):
            strings.from_text(text.replace("ON AIR", "on air"))  # no lower case in this font
        strings.from_text(text.replace("ON AIR", "on air"), allow_missing_glyphs=True)

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_retail_languages(self):
        for lang in LANGUAGES:
            data = retail("GAME DATA\\TEXT\\LEGO STRINGS." + lang)
            sf = strings.parse(data)
            self.assertEqual(len(sf.entries), 964)
            self.assertEqual(strings.build(sf), data, lang)
            self.assertEqual(strings.build(strings.from_text(strings.to_text(sf))), data, lang)


class CarsTest(unittest.TestCase):
    def test_synthetic(self):
        data = struct.pack("<iIi6f", 2, 0x13, 4, -1, 0, -2, 1, 1.5, 2)
        data += struct.pack("<3fII", 0.1, 0.72, -0.6, 316, 3) + struct.pack("<3fII", 0, 0, 0, 16, 0)
        data += bytes(range(256)) * 3
        data = data[:cars.SIZE]
        car = cars.to_dict(data, ["m%d" % i for i in range(400)])
        self.assertEqual(car["bricks"][0]["position"], [0.1, 0.72, -0.6])  # shortest float text
        self.assertEqual(car["bricks"][1]["model"], "m16")
        self.assertEqual(cars.from_json(json.dumps(car)), data)
        car["bricks"].insert(0, {"type": 5, "rotation": 1, "position": [1, 2, 3]})
        bigger = cars.from_dict(car)
        self.assertEqual(len(bigger), cars.SIZE)
        self.assertEqual(cars.to_dict(bigger)["bricks"][0]["type"], 5)

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_retail_cars(self):
        models_list = cars.brick_models_from_text(retail("GAME DATA\\OBJECTS\\BRICKS\\UNIQUEBRICKS.TXT"))
        names = retail_names(".CCD")
        self.assertEqual(len(names), 46)
        for name in names:
            data = retail(name)
            text = cars.to_json(data, models_list)
            self.assertEqual(cars.from_json(text), data, name)
        # The chassis (last brick) names the car.
        car = json.loads(cars.to_json(retail("GAME DATA\\CAR BUILDER\\ADVENTURE\\JEEP.CCD"), models_list))
        self.assertIn("Chassis Jeep", car["bricks"][-1]["model"])


class PngTest(unittest.TestCase):
    def test_png_modes(self):
        rgba = bytes(range(64)) * 4
        for mode, pixels, palette in (("RGBA", rgba, None), ("RGB", rgba[:192], None),
                                      ("P", bytes(range(16)) * 4, [(i, i * 2, 255 - i, 255 if i % 3 else 0)
                                                                   for i in range(16)])):
            w, h = 8, 8
            if mode == "RGB":
                w, h = 8, 8
            data = pngio.encode(w, h, mode, pixels, palette)
            img = pngio.decode(data)
            self.assertEqual(img[:3], (w, h, mode if mode != "RGB" else "RGBA"))
            if mode == "P":
                self.assertEqual(img[3], pixels)
                self.assertEqual(img[4], palette)

    def test_filters(self):
        # A PNG with Sub, Up, Average and Paeth rows, as image editors write.
        w, h = 4, 4
        rows = [bytes((x * 10 + y, x * 20, y * 30, 255)) for y in range(h) for x in range(w)]
        pixels = b"".join(rows)
        raw = bytearray()
        prev = bytes(w * 4)
        for y in range(h):
            row = pixels[y * w * 4:(y + 1) * w * 4]
            ftype = y % 4 + 1
            out = bytearray()
            for i in range(len(row)):
                a = row[i - 4] if i >= 4 else 0
                b = prev[i]
                c = prev[i - 4] if i >= 4 else 0
                pred = {1: a, 2: b, 3: (a + b) // 2, 4: pngio._paeth(a, b, c)}[ftype]
                out.append((row[i] - pred) & 255)
            raw += bytes([ftype]) + out
            prev = row
        png = pngio.SIGNATURE + pngio._chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
        png += pngio._chunk(b"IDAT", zlib.compress(bytes(raw))) + pngio._chunk(b"IEND", b"")
        self.assertEqual(pngio.decode(png)[3], pixels)


class TexturesTest(unittest.TestCase):
    def test_synthetic_formats(self):
        palette = b"".join(bytes((i, 255 - i, i // 2, 255)) for i in range(256))
        for t in (tga(16, 8, 8, 4, palette), tga(8, 8, 32, 4), tga(8, 4, 24, 3)):
            data = textures.build(t)
            again = textures.parse(data)
            self.assertEqual(textures.build(again), data)
            png = textures.to_png(again)
            self.assertEqual(textures.from_png(png, again), data)  # unchanged picture: same bytes

    def test_edited_picture(self):
        t = tga(8, 8, 32, 4)
        png = pngio.decode(textures.to_png(t))
        pixels = bytearray(png[3])
        pixels[0:4] = b"\x10\x20\x30\xff"  # top-left pixel
        data = textures.from_png(pngio.encode(8, 8, "RGBA", bytes(pixels)), t)
        new = textures.parse(data)
        self.assertEqual(len(new.levels), 4)
        self.assertEqual(textures.level_rgba(new, 0)[0:4], b"\x10\x20\x30\xff")
        self.assertEqual(textures.build(new), data)
        # The mip levels are rebuilt from the new picture (2x2 average, rounded down).
        self.assertEqual(new.levels[1:], textures.make_mips_like(new)[1:])

    def test_new_size_and_quantize(self):
        palette = b"".join(bytes((i, i, i, 255)) for i in range(256))
        t = tga(8, 8, 8, 4, palette)
        w = h = 16
        rgba = b"".join(bytes(((x * 37) % 256, (y * 53) % 256, (x * y) % 256, 255)) for y in range(h) for x in range(w))
        new = textures.parse(textures.from_png(pngio.encode(w, h, "RGBA", rgba), t))
        self.assertEqual((new.width, new.height, new.bpp, len(new.levels)), (16, 16, 8, 5))
        self.assertEqual(new.aif[0], 5)
        self.assertEqual(textures.level_rgba(new, 0), rgba)  # 256 colours or fewer: exact

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_retail_textures(self):
        names = retail_names(".MIP")[::40] + retail_names(".TGA")
        self.assertGreater(len(names), 80)
        for name in names:
            data = retail(name)
            t = textures.parse(data)
            self.assertEqual(textures.build(t), data, name)
            self.assertEqual(textures.from_png(textures.to_png(t), t), data, name)


class WorldsTest(unittest.TestCase):
    def synthetic(self):
        rec = struct.pack("<I", 0x22) + b"Gate\0".ljust(0x18, b"\0") + b"\0" * 0x18
        rec += struct.pack("<3f4f2fI", 1.5, 2.0, -3.25, 0, 0, 0, 1, 0.8, 0.8, 2) + b"a.MD2".ljust(128, b"\0")
        junk = struct.pack("<I", 0) + b"Odd\0xy".ljust(0x18, b"\0") + b"\0" * 0x18 + struct.pack("<4f", 1, 2, 3,
                                                                                                    float("nan"))
        spline = struct.pack("<I", 0) + b"S\0".ljust(0x30, b"\0") + struct.pack("<iiIf", 1, 2, 7, 0.5)
        spline += struct.pack("<7fI", *range(7), 9) * 2
        data = b"RC2W" + struct.pack("<I", 11)
        for cls, body in (("cGeneralStatic", rec), ("cKillSphere", junk), ("cSpline", spline),
                          ("cUnknownClass", rec[:0x40])):
            data += b"OBMG" + cls.encode().ljust(0x1c, b"\0") + struct.pack("<I", len(body)) + body
        return data

    def test_synthetic_round_trip(self):
        data = self.synthetic()
        text = worlds.to_json(data)
        self.assertEqual(worlds.from_json(text), data)
        world = json.loads(text)
        self.assertEqual(world["records"][0]["position"], [1.5, 2.0, -3.25])
        self.assertEqual(world["records"][1]["name"], {"text": "Odd", "pad": "7879" + "00" * 18})
        self.assertIn("body_hex", world["records"][3])
        # Move the object: only its position bytes change.
        world["records"][0]["position"][1] = 8.0
        moved = worlds.build(world)
        diff = [i for i in range(len(data)) if data[i] != moved[i]]
        self.assertEqual(moved[diff[0] - (diff[0] - 0x24 - 8 - 0x34 - 4) % 4:][:4], struct.pack("<f", 8.0))
        self.assertTrue(all(i < 8 + 0x24 + 0x34 + 8 for i in diff))
        # A longer spline: the count follows the segments.
        world["records"][2]["values"] += [0, 0, 0, 0, 0, 0, 0, 0]
        again = worlds.parse(worlds.build(world))
        self.assertEqual(again["records"][2]["count"], 3)

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_retail_worlds(self):
        names = retail_names(".WRL")
        self.assertEqual(len(names), 5)
        for name in names:
            data = retail(name)
            world = json.loads(worlds.to_json(data))
            self.assertFalse([r for r in world["records"] if "body_hex" in r], name)
            self.assertEqual(worlds.build(world), data, name)


MUSIC_DIR = r"V:\install\game data\music"


def music_template(frames=3000):
    """A small stereo MS-ADPCM file in the retail layout (built with our
    own encoder from a silent template whose header mirrors retail's)."""
    fmt = struct.pack("<HHIIHHHHH", 2, 2, 22050, 22311, 1024, 4, 32, 1012, 7)
    fmt += struct.pack("<14h", 256, 0, 512, -256, 0, 0, 192, 64, 240, 0, 460, -208, 392, -232)
    silent = bytes(14) + bytes(1010)
    body = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt
    body += b"fact" + struct.pack("<II", 4, 1012) + b"data" + struct.pack("<I", len(silent)) + silent
    return b"RIFF" + struct.pack("<I", len(body)) + body


class AudioTest(unittest.TestCase):
    def test_aiff_synthetic(self):
        samples = [int(10000 * math.sin(i / 7.0)) for i in range(1001)]
        for channels, rate in ((1, 22050), (1, 11025), (2, 44100)):
            data = audio.build_aiff(channels, rate, samples[:1000])
            ch, r, back, _ = audio.parse_aiff(data)
            self.assertEqual((ch, r, back), (channels, rate, samples[:1000]))
        self.assertEqual(len(audio.build_aiff(1, 22050, samples)) % 2, 0)  # odd SSND padded

    def test_music_encoder(self):
        import tempfile

        template = music_template()
        frames = 5000
        samples = []
        for i in range(frames):
            samples += [int(8000 * math.sin(i / 9.0)), int(6000 * math.sin(i / 5.0))]
        data = audio.encode_music(2, 22050, samples, template)
        ch, rate, back = audio.decode_music(data)
        self.assertEqual((ch, rate, len(back)), (2, 22050, len(samples)))
        err = sum((a - b) ** 2 for a, b in zip(samples, back))
        signal = sum(a * a for a in samples)
        self.assertGreater(10 * math.log10(signal / err), 20)  # 4-bit ADPCM: about 25 dB
        # Decoded music written again unchanged: the same bytes.
        self.assertEqual(audio.encode_music(ch, rate, back, data), data)
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "x.wav")
            audio.write_wav(path, ch, rate, back)
            self.assertEqual(audio.read_wav(path), (ch, rate, back))

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_retail_sounds(self):
        names = retail_names(".AIF")
        self.assertEqual(len(names), 325)
        for name in names:
            data = retail(name)
            ch, rate, samples, _ = audio.parse_aiff(data)
            self.assertEqual(audio.build_aiff(ch, rate, samples), data, name)

    @unittest.skipUnless(os.path.isdir(MUSIC_DIR), "needs the game CD (music)")
    def test_retail_music(self):
        with open(os.path.join(MUSIC_DIR, "xalax.3"), "rb") as f:
            data = f.read()
        ch, rate, samples = audio.decode_music(data)
        self.assertEqual(audio.encode_music(ch, rate, samples, data), data)
        louder = [max(-32768, min(32767, s * 2)) for s in samples[:20240]]
        new = audio.encode_music(ch, rate, louder, data)
        self.assertEqual(audio.decode_music(new)[2].__len__(), len(louder))


class ModelsTest(unittest.TestCase):
    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_retail_models(self):
        names = retail_names(".MD2")
        self.assertEqual(len(names), 1021)
        for name in names[::25]:
            data = retail(name)
            m = models.parse(data)
            self.assertEqual(models.build(m), data, name)
            for g in m.groups:
                for p in g["primitives"]:
                    if p.indices:
                        self.assertLess(max(p.indices), p.desc_vertex_count, name)

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_obj_and_gltf(self):
        import tempfile

        m = models.parse(retail("GAME DATA\\OBJECTS\\BRICKS\\ADVENTURES\\CHASSIS\\CHASSIS JEEP.MD2"))
        triangle_count = sum(len(models.triangles(p)) for g in m.groups for p in g["primitives"])
        self.assertGreater(triangle_count, 10)
        with tempfile.TemporaryDirectory() as tmp:
            obj = models.to_obj(m, os.path.join(tmp, "jeep.obj"))
            with open(obj) as f:
                lines = f.read().splitlines()
            self.assertEqual(sum(1 for line in lines if line.startswith("f ")), triangle_count)
            gltf_path = models.to_gltf(m, os.path.join(tmp, "jeep.gltf"))
            with open(gltf_path) as f:
                gltf = json.load(f)
            index_counts = sum(gltf["accessors"][p["indices"]]["count"] for p in gltf["meshes"][0]["primitives"])
            self.assertEqual(index_counts, 3 * triangle_count)


def model_triangles(m):
    out = []
    for g in m.groups:
        for p in g["primitives"]:
            for a, b, c in models.triangles(p):
                out.append(tuple(models.vertex(p, k)[0] for k in (a, b, c)))
    return sorted(out)


class ModelImportTest(unittest.TestCase):
    def test_collision_tree_synthetic(self):
        import random

        rnd = random.Random(3)
        tris = []
        for _ in range(400):  # a cloud of small triangles: a deep tree
            x, y, z = rnd.uniform(-10, 10), rnd.uniform(-3, 3), rnd.uniform(-8, 8)
            tris.append([(x, y, z), (x + 0.5, y, z), (x, y + 0.5, z + 0.3)])
        cold = modelimport.collision_mesh(tris)
        tree = collisioncheck.parse_compound(cold)
        self.assertEqual(len(tree["tris"]), 400)
        self.assertNotEqual(tree["words"][0], 0)  # not a single leaf
        for _ in range(200):
            p = [rnd.uniform(-10, 10), rnd.uniform(-3, 3), rnd.uniform(-8, 8)]
            s = [rnd.uniform(0.1, 3) for _ in range(3)]
            lo = [p[k] - s[k] for k in range(3)]
            hi = [p[k] + s[k] for k in range(3)]
            self.assertEqual(collisioncheck.missing(tree, lo, hi), [])
        # A flat model (one axis much shorter) gets a two-axis tree.
        flat = [[(x, 0, z), (x + 1, 0, z), (x, 0.01, z + 1)] for x in range(-20, 20, 2) for z in range(-20, 20, 2)]
        tree = collisioncheck.parse_compound(modelimport.collision_mesh(flat))
        self.assertEqual(collisioncheck.tree_mask(tree["half"]), 5)
        self.assertEqual(collisioncheck.missing(tree, [-3, -1, -3], [3, 1, 3]), [])

    def test_collision_box(self):
        cold = modelimport.collision_box([(-1, 0, -2), (3, 1, 2)])
        self.assertEqual(struct.unpack_from("<5I2i", cold), (0x82, 0, 0, 0, 0x02000000, 0, 1))
        self.assertEqual(struct.unpack_from("<15f", cold, 0x50), (1, 0.5, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 2, 0.5, 2))

    @unittest.skipUnless(game_archive(), "needs the installed game")
    def test_reimport_retail(self):
        import tempfile

        for name in ("GAME DATA\\SANDY ISLAND\\OBJECTS\\MODELS\\SIGN_RWORKS.MD2",
                     "GAME DATA\\OBJECTS\\BRICKS\\ADVENTURES\\CHASSIS\\CHASSIS JEEP.MD2"):
            data = retail(name)
            m = models.parse(data)
            with tempfile.TemporaryDirectory() as tmp:
                path = os.path.join(tmp, "x.obj")
                models.to_obj(m, path)
                with open(path) as f:
                    text = f.read()
            for collision in ("box", "mesh", "keep", "none"):
                new = modelimport.from_obj(text, data, collision)
                again = models.parse(new)
                self.assertEqual(models.build(again), new)
                self.assertEqual(model_triangles(again), model_triangles(m), name)
                cold = dict(again.chunks)["COLD"]
                if collision == "keep":
                    self.assertEqual(cold, dict(m.chunks)["COLD"])
                elif collision == "mesh":
                    tree = collisioncheck.parse_compound(cold)
                    self.assertEqual(collisioncheck.missing(tree, [-1, -1, -1], [1, 1, 1]), [])
            # Scaled: the box grows with the model.
            big = "\n".join(("v " + " ".join("%g" % (float(v) * 3) for v in line.split()[1:4])) if line.startswith("v ")
                            else line for line in text.splitlines())
            cold = dict(models.parse(modelimport.from_obj(big, data, "box")).chunks)["COLD"]
            small = dict(models.parse(modelimport.from_obj(text, data, "box")).chunks)["COLD"]
            half_big = struct.unpack_from("<3f", cold, 0x50 + 48)
            half_small = struct.unpack_from("<3f", small, 0x50 + 48)
            for a, b in zip(half_big, half_small):
                self.assertAlmostEqual(a, 3 * b, places=3)


if __name__ == "__main__":
    unittest.main()
