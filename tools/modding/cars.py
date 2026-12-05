"""Built cars (.ccd): Game Data\\Car Builder\\<world>\\*.ccd and the builder's saved.ccd.

0x2f4 bytes (SecondaryBuiltCar, docs/data-formats.md):
    s32 brick count (the chassis is the last brick)
    u32 version (0x13)
    s32 chassis preset (index into the character part presets)
    f32[3] bounding box minimum, f32[3] maximum
    36 x {f32[3] position relative to the chassis, u32 brick type, u32 rotation}

The brick type is an index into the list of every brick,
Game Data\\Objects\\Bricks\\UniqueBricks.txt (its model lines in order); the
JSON names each brick's model from that list for reading only. The slots
after the used bricks hold leftovers of earlier edits, kept as hex so that
JSON -> .ccd gives back the same bytes.
"""
import json
import math
import os
import struct

SIZE = 0x2F4
SLOTS = 36
SLOT = 0x14
HEADER = 0x24


def short_float(value):
    """The shortest decimal text that reads back as the same 32-bit float."""
    if not math.isfinite(value):
        return value
    target = struct.pack("<f", value)
    for digits in range(1, 10):
        text = "%.*g" % (digits, value)
        if struct.pack("<f", float(text)) == target:
            return float(text)
    return value


def brick_models(path):
    """Model paths of UniqueBricks.txt in order (the brick type numbers)."""
    with open(path, "rb") as f:
        return brick_models_from_text(f.read())


def brick_models_from_text(data):
    models = []
    for line in data.decode("latin-1").splitlines():
        text = line.strip()
        if not text or text.startswith("#"):
            continue
        end = text.lower().find(".md2")
        models.append(text[:end + 4] if end >= 0 else text.split()[0])
    return models


def find_brick_list(ccd_path):
    """UniqueBricks.txt in the same extracted folder as the .ccd, if any."""
    folder = os.path.dirname(os.path.abspath(ccd_path))
    for _ in range(4):
        for name in ("OBJECTS", "Objects", "objects"):
            candidate = os.path.join(folder, name, "BRICKS", "UNIQUEBRICKS.TXT")
            if os.path.exists(candidate):
                return candidate
        folder = os.path.dirname(folder)
    return None


def to_dict(data, models=None):
    if len(data) != SIZE:
        raise ValueError("a .ccd file is 0x2f4 (756) bytes, this one %d" % len(data))
    count, version, chassis = struct.unpack_from("<iIi", data, 0)
    if not 0 <= count <= SLOTS:
        raise ValueError("brick count %d out of range" % count)
    box_min = [short_float(v) for v in struct.unpack_from("<3f", data, 12)]
    box_max = [short_float(v) for v in struct.unpack_from("<3f", data, 24)]
    bricks = []
    for i in range(count):
        x, y, z, kind, rotation = struct.unpack_from("<3fII", data, HEADER + SLOT * i)
        brick = {"type": kind, "rotation": rotation, "position": [short_float(x), short_float(y), short_float(z)]}
        if models and kind < len(models):
            brick["model"] = models[kind]
        bricks.append(brick)
    out = {
        "format": "lr2 car 1",
        "comment": "Written by tools/modding/lr2mod.py car-to-json. The last brick is the chassis. "
                   "rotation: quarter turns. 'model' is for reading only (UniqueBricks.txt line for the type).",
        "version": version,
        "chassis_preset": chassis,
        "box_min": box_min,
        "box_max": box_max,
        "bricks": bricks,
        "unused_slots_hex": data[HEADER + SLOT * count:].hex(),
    }
    return out


def from_dict(car):
    bricks = car["bricks"]
    if len(bricks) > SLOTS:
        raise ValueError("at most %d bricks" % SLOTS)
    out = bytearray(struct.pack("<iIi", len(bricks), car.get("version", 0x13), car["chassis_preset"]))
    out += struct.pack("<3f", *car["box_min"]) + struct.pack("<3f", *car["box_max"])
    for b in bricks:
        out += struct.pack("<3fII", *b["position"], b["type"], b["rotation"])
    rest = bytes.fromhex(car.get("unused_slots_hex", ""))
    need = SIZE - len(out)
    if len(rest) != need:
        # the brick count changed: keep what fits, zero the rest
        rest = (rest + bytes(need))[:need] if len(rest) < need else rest[len(rest) - need:]
    out += rest
    return bytes(out)


def to_json(data, models=None):
    """JSON text with one brick per line."""
    car = to_dict(data, models)
    lines = ["{"]
    keys = list(car)
    for i, key in enumerate(keys):
        end = "," if i + 1 < len(keys) else ""
        if key == "bricks":
            lines.append('  "bricks": [')
            for k, brick in enumerate(car["bricks"]):
                lines.append("    " + json.dumps(brick) + ("," if k + 1 < len(car["bricks"]) else ""))
            lines.append("  ]" + end)
        else:
            lines.append("  %s: %s%s" % (json.dumps(key), json.dumps(car[key]), end))
    lines.append("}")
    return "\n".join(lines)


def from_json(text):
    return from_dict(json.loads(text))
