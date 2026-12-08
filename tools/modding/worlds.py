"""Worlds (Game Data\\Saved Worlds\\*.wrl) to JSON and back.

Layout (LegoWorldInitialiseObject, docs/data-formats.md "Worlds"): "RC2W", u32
version (11), then records back to back:

    char[4] "OBMG", char[0x1c] class name, u32 body size, body

Every body starts with the GameObjectTemplate (u32 flags, char[0x18] name,
char[0x18] second name); the rest is the class's template, laid out as in
CLASSES below (Python struct notation, from the same table the big-endian
test uses). The JSON names the common fields (position, rotation as a
quaternion x y z w, model path ...) and lists the others in order under
"values". Text fields keep whatever the original editor left after the
terminating NUL (as "pad" hex) so that JSON -> .wrl gives back the same bytes.
"""
import json
import math
import re
import struct

PLACED_MODEL = [("position", "3f"), ("rotation", "4f"), ("surface", "2f"), ("property", "I"), ("model", "128s")]
PHYSICAL_MODEL = [("position", "3f"), ("rotation", "4f"), ("friction", "f"), ("response", "f"), ("property", "I"),
                  ("mass", "f"), ("inertia", "3f"), ("model", "128s"), ("child_flags", "I")]
SKINNED_MODEL = PHYSICAL_MODEL + [("skeleton", "128s"), ("skin", "128s")]
MATERIAL = "16f2fI8sI"

# Fields after the 0x34-byte GameObjectTemplate: named fields, then the
# remaining format (listed as "values").
CLASSES = {
    "cGeneralStatic": (PLACED_MODEL, ""),
    "cMergedGeneralStatic": (PLACED_MODEL, ""),
    "cGoldenBrick": (PLACED_MODEL, ""),
    "cGeneralMobile": (PHYSICAL_MODEL, ""),
    "cBonusPickup": (PHYSICAL_MODEL, ""),
    "cSkeleton": (SKINNED_MODEL, ""),
    "cLegoStomperMech": (SKINNED_MODEL, ""),
    "cWeaponPickup": (PLACED_MODEL + [("kind", "I")], ""),
    "cThePits": (PLACED_MODEL + [("kind", "I")], ""),
    "cBonusVortex": (PLACED_MODEL + [("bonus", "I")], ""),
    "cAwardDisplay": (PLACED_MODEL + [("award", "128s"), ("kind", "i")], ""),
    "cPatch": (PLACED_MODEL, "7I128s2I2fI4s3IfIII"),
    "cThrusterMobile": (PHYSICAL_MODEL + [("thruster_colour", "4s"), ("steam_colour", "4s"),
                                          ("flare_colour", "4s"), ("flare_kind", "i")], ""),
    "cWheel": (PHYSICAL_MODEL, "3f3f3ff6fII"),
    "cSkyBox": ([("model", "128s")], ""),
    "cLegoTerrain": (PLACED_MODEL, "I3f2i4f4I3fI16I"),
    "cAISection": ([], "17I2HI" + "8fI" * 8),
    "cAIQuad": ([("corners", "12f")], "3f9I2H"),
    "cAISupervisor": ([], "IIIi"),
    "cCheckPoint": (PLACED_MODEL, "i4i4ffi30f3f3ff"),
    "cCheckPointSupervisor": ([], "ii" + "24s" * 8),
    "cMapMarker": ([("position", "3f")], "ii"),
    "cKillBox": ([], "6f"),
    "cKillSphere": ([("position", "3f"), ("radius", "f")], ""),
    "cWorldProperties": ([("gravity", "f")], ""),
    "cSplineLinker": ([("spline", "24s"), ("target", "24s")], "fIfffffI"),
    "cSplineSkeleton": ([("spline", "24s"), ("target", "24s")], "4f"),
    "cSpinner": ([], "3ff3f3f"),
    "cFoyerStartPos": ([("position", "3f"), ("rotation", "4f")], "i"),
    "cRaceStartPos": ([], "8I"),
    "cCinematicCamera": ([], "8I"),
    "cCinematicTarget": ([("position", "3f")], "2f"),
    "cCamera": ([], "4i4f3fIf"),
    "cScriptTrigger": ([("position", "3f"), ("radius", "f"), ("script", "128s"), ("script2", "128s"),
                        ("enabled", "I")], ""),
    "cFoyerHotSpot": ([("position", "3f"), ("radius", "f"), ("slot", "i")], ""),
    "cMiniFig": ([("character", "I"), ("position", "3f"), ("rotation", "4f")], ""),
    "cLayerManager": ([], "8II" + "24s" * 28 + "80I" + "24s" * 10),
    "cSurfaceManager": ([], "3f4shH" * 64 + "24s" * 64),
    "cAmbientLight": ([("colour", "4s")], ""),
    "cDirectionalLight": ([], "12f3f"),
    "cPointLight": ([], "12f3ffffI"),
    "cModelAndSpotLight": ([], "12f3ffIfI3f3f128s"),
    "cSpotLightLinker": ([("light", "24s")], "2f"),
    "Sound": ([("owner", "24s"), ("source", "24s"), ("path", "128s")], "24s3f4I2f4I6fI"),
    "cReverbGateway": ([("position", "3f"), ("rotation", "4f")], "2fI"),
    "cReverbArea": ([], "2f2I"),
    "cReverbInit": ([], "6IIff"),
    "cWaterSheet": ([], "128s128s3f4f2i4ffif" + MATERIAL + "2f"),
    "cWaterFall": ([], "24si4sf2f24sf"),
    "cWaterCourse": ([], "128s128s3f" + MATERIAL + "4f2iIi" + "5f" * 32),
    "cSea": ([], "24s128s128s3f4sf"),
    "cSteamPoint": ([("position", "3f"), ("rotation", "4f")], "4s9f24s3fI"),
    "cClouds": ([], "3i3f3f3f3f256sI3f"),
    "cFlareCircle": ([], "3ffif4si"),
    "cSunFlare": ([], "4f3f"),
    "cLightning": ([], "6f2i7f"),
    "cBoulderSpitter": ([], "4f3f4f"),
    "cFireWork": ([("position", "3f")], "f"),
    "cWorldSnow": ([], "iI"),
    "cWorldRain": ([], "i"),
    "cShootingStars": ([], "if"),
}

_TOKEN = re.compile(r"(\d*)([a-zA-Z])")


def tokens(fmt):
    """[(count, code)] of a struct format; 's' keeps its byte length."""
    return [(int(n) if n else 1, c) for n, c in _TOKEN.findall(fmt)]


def fmt_size(fmt):
    return struct.calcsize("<" + fmt)


# --- values -----------------------------------------------------------------

def _float_out(raw):
    value = struct.unpack("<f", raw)[0]
    if not math.isfinite(value):
        return "f32:" + raw[::-1].hex()
    for digits in range(1, 10):
        text = "%.*g" % (digits, value)
        if struct.pack("<f", float(text)) == raw:
            return float(text)
    return value


def _float_in(value):
    if isinstance(value, str):
        return bytes.fromhex(value[4:])[::-1]
    return struct.pack("<f", value)


def _text_out(raw):
    text, _, rest = raw.partition(b"\0")
    s = text.decode("latin-1")
    if rest.strip(b"\0") or (not rest and len(raw) and raw[-1:] != b"\0"):
        if not rest:
            return {"text": s, "full": True}
        return {"text": s, "pad": rest.hex()}
    return s


def _text_in(value, size):
    if isinstance(value, dict):
        text = value["text"].encode("latin-1")
        if value.get("full"):
            raw = text
        else:
            raw = text + b"\0" + bytes.fromhex(value.get("pad", ""))
    else:
        raw = value.encode("latin-1") + b"\0"
    if len(raw) > size:
        if isinstance(value, str) or len(value["text"]) >= size:
            raise ValueError("text longer than %d characters: %r" % (size - 1, value))
        raw = raw[:size]
    return raw.ljust(size, b"\0")


def decode(fmt, data, at=0):
    """Values of a format, flat, in order: floats, ints, texts."""
    out = []
    for count, code in tokens(fmt):
        if code == "s":
            out.append(_text_out(data[at:at + count]))
            at += count
            continue
        size = struct.calcsize("<" + code)
        for _ in range(count):
            if code == "f":
                out.append(_float_out(data[at:at + 4]))
            else:
                out.append(struct.unpack_from("<" + code, data, at)[0])
            at += size
    return out, at


def encode(fmt, values):
    out = bytearray()
    it = iter(values)
    for count, code in tokens(fmt):
        if code == "s":
            out += _text_in(next(it), count)
            continue
        for _ in range(count):
            v = next(it)
            out += _float_in(v) if code == "f" else struct.pack("<" + code, v)
    rest = list(it)
    if rest:
        raise ValueError("%d values too many for %s" % (len(rest), fmt))
    return bytes(out)


def _field_out(fmt, data, at):
    values, at = decode(fmt, data, at)
    return (values[0] if len(values) == 1 else values), at


def _field_in(fmt, value):
    n = sum(1 if c == "s" else k for k, c in tokens(fmt))
    return encode(fmt, [value] if n == 1 else value)


# --- records ----------------------------------------------------------------

def body_layout(cls, body):
    if cls == "cSpline":
        count = struct.unpack_from("<i", body, 0x38)[0]
        return [("closed", "i"), ("count", "i")], "If" + "7fI" * count
    return CLASSES.get(cls)


def parse(data):
    if data[:4] != b"RC2W":
        raise ValueError("not a world file (no RC2W)")
    world = {"format": "lr2 world 1",
             "comment": "Written by tools/modding/lr2mod.py world-to-json. rotation: quaternion x y z w. "
                        "Texts may carry 'pad': bytes after their end, kept for an exact round trip.",
             "version": struct.unpack_from("<I", data, 4)[0], "records": []}
    at = 8
    while at < len(data):
        if data[at:at + 4] != b"OBMG":
            raise ValueError("record without OBMG at 0x%x" % at)
        cls_value = _text_out(data[at + 4:at + 0x20])
        cls = cls_value if isinstance(cls_value, str) else cls_value["text"]
        size = struct.unpack_from("<I", data, at + 0x20)[0]
        body = data[at + 0x24:at + 0x24 + size]
        rec = {"class": cls_value}
        rec["flags"] = "0x%08x" % struct.unpack_from("<I", body, 0)[0]
        rec["name"] = _text_out(body[4:0x1c])
        rec["name2"] = _text_out(body[0x1c:0x34])
        layout = body_layout(cls, body)
        if layout is not None:
            named, rest = layout
            pos = 0x34
            for name, fmt in named:
                rec[name], pos = _field_out(fmt, body, pos)
            if rest:
                rec["values"], pos = decode(rest, body, pos)
            if pos != size:
                layout = None  # an unexpected size: keep the bytes
                rec = {k: rec[k] for k in ("class", "flags", "name", "name2")}
        if layout is None:
            rec["body_hex"] = body[0x34:].hex()
        world["records"].append(rec)
        at += 0x24 + size
    return world


def build(world):
    out = bytearray(b"RC2W" + struct.pack("<I", world.get("version", 11)))
    for rec in world["records"]:
        cls_value = rec["class"]
        cls = cls_value if isinstance(cls_value, str) else cls_value["text"]
        body = bytearray(struct.pack("<I", int(rec["flags"], 0)))
        body += _text_in(rec["name"], 0x18) + _text_in(rec.get("name2", ""), 0x18)
        if "body_hex" in rec:
            body += bytes.fromhex(rec["body_hex"])
        else:
            if cls == "cSpline":
                segments = rec["values"][2:]
                rec = dict(rec, count=len(segments) // 8)
                named, rest = [("closed", "i"), ("count", "i")], "If" + "7fI" * (len(segments) // 8)
            else:
                named, rest = CLASSES[cls]
            for name, fmt in named:
                body += _field_in(fmt, rec[name])
            if rest:
                body += encode(rest, rec["values"])
        out += b"OBMG" + _text_in(cls_value, 0x1c) + struct.pack("<I", len(body)) + body
    return bytes(out)


def to_json(data):
    """JSON text, one record per line."""
    world = parse(data)
    lines = ["{"]
    for key in ("format", "comment", "version"):
        lines.append("  %s: %s," % (json.dumps(key), json.dumps(world[key])))
    lines.append('  "records": [')
    recs = world["records"]
    for i, rec in enumerate(recs):
        lines.append("    " + json.dumps(rec) + ("," if i + 1 < len(recs) else ""))
    lines.append("  ]")
    lines.append("}")
    return "\n".join(lines) + "\n"


def from_json(text):
    return build(json.loads(text))
