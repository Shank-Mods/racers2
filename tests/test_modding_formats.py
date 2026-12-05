"""Round trips of the format converters (tools/modding): text, cars,
textures, models. Synthetic cases always run; the retail cases need the
installed game (reccmp-user.yml) and read files straight from its archive."""
import json
import os
import struct
import unittest
import zlib

from modding_common import game_archive

import cars  # noqa: E402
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


if __name__ == "__main__":
    unittest.main()
