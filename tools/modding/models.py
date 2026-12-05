"""Models (.MD2, the game's own chunked format; not Quake's) to OBJ / glTF.

Parsed as ReadModelResourceGeometry (0x004a8140) reads them; see
docs/data-formats.md "Models". parse() keeps every byte (build() gives the
file back), so the structure can be inspected and edited in code; the
converters write viewable copies:

  to_obj()   Wavefront OBJ + MTL: positions, normals, the first texture
             coordinate set, vertex colours (as 'v x y z r g b'), one
             material per texture, the textures as PNG next to it.
  to_gltf()  glTF 2.0 (one .gltf with the buffer embedded): the same, plus
             vertex colours with alpha.

The game uses Direct3D's left-handed axes; both converters mirror Z (and
the triangle winding) so the model looks right in right-handed viewers.
Triangle lists, strips and fans are exported; line and point primitives
are skipped. Not converted back (yet): edit geometry in code with parse()
and build(), or keep the original file.
"""
import base64
import json
import os
import struct

MDL0 = 0x304C444D
LDL1 = 0x314C444C
MDL1 = 0x314C444D
MDL2 = 0x324C444D
GEO0 = 0x304F4547
GEO1 = 0x314F4547
P2G0 = 0x30473250

PRIMITIVE_TYPES = {0: "triangle list", 1: "triangle strip", 2: "triangle fan", 3: "line list", 4: "line strip",
                   5: "point list"}


class Reader:
    def __init__(self, data):
        self.data = data
        self.pos = 0

    def take(self, n):
        if self.pos + n > len(self.data):
            raise ValueError("file ends early (at 0x%x, %d bytes wanted)" % (self.pos, n))
        out = self.data[self.pos:self.pos + n]
        self.pos += n
        return out

    def u32(self):
        return struct.unpack("<I", self.take(4))[0]

    def s32(self):
        return struct.unpack("<i", self.take(4))[0]


class Primitive:
    pass


class Model:
    pass


def parse(data):
    r = Reader(data)
    m = Model()
    m.signature = r.u32()
    if m.signature not in (MDL0, MDL1, MDL2, LDL1):
        raise ValueError("not an MD2 model (signature %r)" % struct.pack("<I", m.signature))
    m.legacy = r.u32() if m.signature > LDL1 else None
    m.origin = struct.unpack("<3f", r.take(12))
    m.unk08 = r.u32()
    m.bounds = None
    if m.signature >= MDL1:
        m.unk24 = r.u32()
        present = r.u32()
        m.bounds_present = present
        if present:
            box = struct.unpack("<9f", r.take(36))
            m.bounds = {"min": box[0:3], "max": box[3:6], "origin": box[6:9], "yaw": struct.unpack("<f", r.take(4))[0]}
        m.unused_colors = r.take(64)
    count = r.s32()
    m.bitmaps = []
    for _ in range(count):
        raw = r.take(0x108)
        path = raw[:0x100].split(b"\0", 1)[0].decode("latin-1")
        kind, source = struct.unpack_from("<II", raw, 0x100)
        m.bitmaps.append({"path": path, "kind": kind, "source": source, "raw": raw})
    count = r.s32()
    m.materials = []
    for _ in range(count):
        if m.signature < MDL2:
            raw = r.take(28)
            mode, c0, c1, c2, f0, f1, f2 = struct.unpack("<IIIIfff", raw)
            m.materials.append({"raw": raw, "mode": mode, "diffuse": _unpack_color(c0)})
        else:
            raw = r.take(0x58)
            v = struct.unpack_from("<16f2fI8s", raw)
            m.materials.append({"raw": raw, "diffuse": v[0:4], "ambient": v[4:8], "specular": v[8:12],
                                "emissive": v[12:16], "power": v[16], "mode": v[18],
                                "name": v[19].split(b"\0")[0].decode("latin-1")})
    m.packets = None
    if m.signature < MDL1:
        geometry = GEO0
        m.geometry_chunk = None
    else:
        geometry = r.u32()
        size = r.u32()
        if geometry == P2G0:
            m.packets = r.take(size)
            geometry = r.u32()
            size = r.u32()
        m.geometry_chunk = (geometry, size)
    m.groups = []
    if geometry in (GEO0, GEO1):
        groups = r.s32()
        for _ in range(groups):
            g = {"primitives": []}
            if geometry == GEO1:
                g["record"] = r.take(0x14)
                gtype, unk, count, vectors, _ = struct.unpack("<IIiII", g["record"])
                g["vectors"] = r.take(12 * count) if vectors else None
            else:
                count = r.s32()
                g["record"] = None
            for _ in range(count):
                g["primitives"].append(_parse_primitive(r, m.signature))
            m.groups.append(g)
    m.geometry_end = r.pos
    m.chunks = []
    while r.pos + 8 <= len(data):
        tag, size = struct.unpack_from("<4sI", data, r.pos)
        if tag == b"\0\0\0\0" or r.pos + 8 + size > len(data):
            break
        r.pos += 8
        m.chunks.append((tag.decode("latin-1"), r.take(size)))
    m.tail = data[r.pos:]
    m.data = data
    return m


def _unpack_color(c):
    return ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, ((c >> 24) & 255) / 255.0


def _parse_primitive(r, signature):
    p = Primitive()
    p.record = r.take(0x3C)
    p.primitive_count, p.vertex_count, p.material, p.flags = struct.unpack_from("<HHhH", p.record, 0)
    p.special = struct.unpack_from("<I", p.record, 0x14)[0]
    p.slot_count = struct.unpack_from("<h", p.record, 0x18)[0]
    p.slots = []
    for i in range(4):
        kind, texture, coord, flags = struct.unpack_from("<ihBB", p.record, 0x1C + 8 * i)
        p.slots.append({"kind": kind, "texture": texture, "coordinate_set": coord, "flags": flags})
    p.description = r.take(0x28)
    (p.pos_off, p.normal_off, p.color_off, p.tex_off, p.stride, p.tex_count, p.attributes,
     p.desc_vertex_count) = struct.unpack_from("<IIIIiiHH", p.description, 0)
    p.vertices = r.take(p.desc_vertex_count * p.stride)
    if signature < MDL1:
        p.index_info = r.take(4)
        p.index_type = struct.unpack("<i", p.index_info)[0]
        n = p.primitive_count
        p.index_count = {0: n * 3, 1: n + 2, 2: n + 2, 3: n * 2, 4: n + 1}.get(p.index_type, n)
    else:
        p.index_info = r.take(12)
        _, p.index_type, p.index_count = struct.unpack("<iii", p.index_info)
    p.indices = struct.unpack("<%dH" % p.index_count, r.take(2 * p.index_count))
    return p


def build(m):
    """The model's bytes from the parsed pieces (identical when unedited)."""
    out = bytearray(struct.pack("<I", m.signature))
    if m.legacy is not None:
        out += struct.pack("<I", m.legacy)
    out += struct.pack("<3fI", *m.origin, m.unk08)
    if m.signature >= MDL1:
        out += struct.pack("<II", m.unk24, m.bounds_present)
        if m.bounds_present:
            b = m.bounds
            out += struct.pack("<9ff", *b["min"], *b["max"], *b["origin"], b["yaw"])
        out += m.unused_colors
    out += struct.pack("<i", len(m.bitmaps)) + b"".join(b["raw"] for b in m.bitmaps)
    out += struct.pack("<i", len(m.materials)) + b"".join(x["raw"] for x in m.materials)
    if m.signature >= MDL1:
        if m.packets is not None:
            out += struct.pack("<II", P2G0, len(m.packets)) + m.packets
        out += struct.pack("<II", *m.geometry_chunk)
    if m.signature < MDL1 or m.geometry_chunk[0] in (GEO0, GEO1):
        out += struct.pack("<i", len(m.groups))
        for g in m.groups:
            if g["record"] is not None:
                out += g["record"]
                if g["vectors"] is not None:
                    out += g["vectors"]
            else:
                out += struct.pack("<i", len(g["primitives"]))
            for p in g["primitives"]:
                out += p.record + p.description + p.vertices + p.index_info
                out += struct.pack("<%dH" % len(p.indices), *p.indices)
    for tag, body in m.chunks:
        out += tag.encode("latin-1") + struct.pack("<I", len(body)) + body
    out += m.tail
    return bytes(out)


# --- geometry for the converters --------------------------------------------

def vertex(p, i):
    """(position, normal or None, colour (r, g, b, a) bytes or None, uv or None)."""
    base = i * p.stride
    v = p.vertices
    pos = struct.unpack_from("<3f", v, base + p.pos_off)
    normal = struct.unpack_from("<3f", v, base + p.normal_off) if p.attributes & 2 else None
    color = None
    if p.attributes & 0x14:
        c = struct.unpack_from("<I", v, base + p.color_off)[0]
        color = ((c >> 16) & 255, (c >> 8) & 255, c & 255, (c >> 24) & 255)
    uv = struct.unpack_from("<2f", v, base + p.tex_off) if (p.attributes & 8) and p.tex_count > 0 else None
    return pos, normal, color, uv


def triangles(p):
    idx = p.indices
    if p.index_type == 0:
        return [tuple(idx[i:i + 3]) for i in range(0, len(idx) - 2, 3)]
    if p.index_type == 1:
        out = []
        for i in range(len(idx) - 2):
            a, b, c = idx[i], idx[i + 1], idx[i + 2]
            if a == b or b == c or a == c:
                continue
            out.append((a, b, c) if i % 2 == 0 else (b, a, c))
        return out
    if p.index_type == 2:
        return [(idx[0], idx[i], idx[i + 1]) for i in range(1, len(idx) - 1)]
    return []


def texture_of(m, p):
    """The bitmap path of the primitive's first texture slot, or None."""
    for slot in p.slots[:max(0, p.slot_count)]:
        t = slot["texture"]
        if 0 <= t < len(m.bitmaps):
            return m.bitmaps[t]["path"]
    return None


def find_texture_file(root, path):
    """The .MIP (or .TGA) in an extracted folder for a model's bitmap path."""
    if not root or not path:
        return None
    rel = path.replace("/", "\\")
    base, _ = os.path.splitext(rel)
    for candidate in (base + ".MIP", rel, base + ".TGA"):
        full = os.path.join(root, *candidate.upper().split("\\"))
        if os.path.exists(full):
            return full
    return None


def _export_textures(m, root, out_dir, stem):
    """PNG copies of the model's textures: {bitmap path: png file name}."""
    try:
        from . import textures
    except ImportError:
        import textures
    names = {}
    for b in m.bitmaps:
        path = b["path"]
        if path in names:
            continue
        source = find_texture_file(root, path)
        if source is None:
            continue
        name = "%s_%s.png" % (stem, os.path.splitext(os.path.basename(path.replace("\\", "/")))[0].replace(" ", "_"))
        with open(source, "rb") as f:
            t = textures.parse(f.read())
        with open(os.path.join(out_dir, name), "wb") as f:
            f.write(textures.to_png(t))
        names[path] = name
    return names


def to_obj(m, obj_path, texture_root=None):
    out_dir = os.path.dirname(os.path.abspath(obj_path))
    os.makedirs(out_dir, exist_ok=True)
    stem = os.path.splitext(os.path.basename(obj_path))[0]
    pngs = _export_textures(m, texture_root, out_dir, stem) if texture_root else {}
    mtl_name = stem + ".mtl"
    lines = ["# LEGO Racers 2 model, converted by tools/modding/lr2mod.py model-to-obj", "mtllib " + mtl_name]
    materials = {}
    base = 1
    for gi, g in enumerate(m.groups):
        for pi, p in enumerate(g["primitives"]):
            tris = triangles(p)
            if not tris:
                continue
            texture = texture_of(m, p)
            mat = "tex_%s" % os.path.splitext(os.path.basename((texture or "none").replace("\\", "/")))[0].replace(" ", "_")
            materials[mat] = texture
            lines.append("o group%d_primitive%d" % (gi, pi))
            has_uv = has_n = False
            for i in range(p.desc_vertex_count):
                pos, normal, color, uv = vertex(p, i)
                x, y, z = pos
                if color:
                    lines.append("v %.6g %.6g %.6g %.4g %.4g %.4g" % (x, y, -z, color[0] / 255.0, color[1] / 255.0, color[2] / 255.0))
                else:
                    lines.append("v %.6g %.6g %.6g" % (x, y, -z))
                if uv:
                    has_uv = True
                    lines.append("vt %.6g %.6g" % (uv[0], 1.0 - uv[1]))
                if normal:
                    has_n = True
                    lines.append("vn %.6g %.6g %.6g" % (normal[0], normal[1], -normal[2]))
            lines.append("usemtl " + mat)
            for a, b, c in tris:
                face = []
                for k in (a, c, b):  # mirrored Z: reverse the winding
                    n = base + k
                    if has_uv and has_n:
                        face.append("%d/%d/%d" % (n, n, n))
                    elif has_uv:
                        face.append("%d/%d" % (n, n))
                    elif has_n:
                        face.append("%d//%d" % (n, n))
                    else:
                        face.append("%d" % n)
                lines.append("f " + " ".join(face))
            base += p.desc_vertex_count
    with open(obj_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    mtl = []
    for mat, texture in materials.items():
        mtl += ["newmtl " + mat, "Kd 1 1 1"]
        if texture in pngs:
            mtl.append("map_Kd " + pngs[texture])
        mtl.append("")
    with open(os.path.join(out_dir, mtl_name), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(mtl))
    return obj_path


def to_gltf(m, gltf_path, texture_root=None):
    out_dir = os.path.dirname(os.path.abspath(gltf_path))
    os.makedirs(out_dir, exist_ok=True)
    stem = os.path.splitext(os.path.basename(gltf_path))[0]
    pngs = _export_textures(m, texture_root, out_dir, stem) if texture_root else {}
    buf = bytearray()
    accessors, views, meshes_prims, materials, images, textures_ = [], [], [], [], [], []
    material_index = {}

    def add_view(data, target):
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": len(data), "target": target})
        buf.extend(data)
        return len(views) - 1

    def add_accessor(view, ctype, count, kind, extra=None):
        a = {"bufferView": view, "componentType": ctype, "count": count, "type": kind}
        if extra:
            a.update(extra)
        accessors.append(a)
        return len(accessors) - 1

    for g in m.groups:
        for p in g["primitives"]:
            tris = triangles(p)
            if not tris:
                continue
            n = p.desc_vertex_count
            verts = [vertex(p, i) for i in range(n)]
            pos = b"".join(struct.pack("<3f", v[0][0], v[0][1], -v[0][2]) for v in verts)
            lo = [min(v[0][k] * (-1 if k == 2 else 1) for v in verts) for k in range(3)]
            hi = [max(v[0][k] * (-1 if k == 2 else 1) for v in verts) for k in range(3)]
            attrs = {"POSITION": add_accessor(add_view(pos, 34962), 5126, n, "VEC3", {"min": lo, "max": hi})}
            if verts[0][1] is not None:
                attrs["NORMAL"] = add_accessor(add_view(b"".join(
                    struct.pack("<3f", v[1][0], v[1][1], -v[1][2]) for v in verts), 34962), 5126, n, "VEC3")
            if verts[0][2] is not None:
                attrs["COLOR_0"] = add_accessor(add_view(b"".join(bytes(v[2]) for v in verts), 34962), 5121, n,
                                                "VEC4", {"normalized": True})
            if verts[0][3] is not None:
                attrs["TEXCOORD_0"] = add_accessor(add_view(b"".join(
                    struct.pack("<2f", *v[3]) for v in verts), 34962), 5126, n, "VEC2")
            idx = b"".join(struct.pack("<3H", a, c, b) for a, b, c in tris)
            prim = {"attributes": attrs, "indices": add_accessor(add_view(idx, 34963), 5123, 3 * len(tris), "SCALAR"),
                    "mode": 4}
            texture = texture_of(m, p)
            if texture not in material_index:
                mat = {"name": texture or "untextured", "pbrMetallicRoughness": {"metallicFactor": 0.0,
                                                                                 "roughnessFactor": 1.0},
                       "doubleSided": False}
                if texture in pngs:
                    images.append({"uri": pngs[texture]})
                    textures_.append({"source": len(images) - 1})
                    mat["pbrMetallicRoughness"]["baseColorTexture"] = {"index": len(textures_) - 1}
                    mat["alphaMode"] = "MASK"
                materials.append(mat)
                material_index[texture] = len(materials) - 1
            prim["material"] = material_index[texture]
            meshes_prims.append(prim)
    gltf = {
        "asset": {"version": "2.0", "generator": "LEGO Racers 2 modding toolkit (tools/modding)"},
        "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": stem}],
        "meshes": [{"primitives": meshes_prims, "name": stem}],
        "buffers": [{"byteLength": len(buf),
                     "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode("ascii")}],
        "bufferViews": views, "accessors": accessors, "materials": materials,
    }
    if images:
        gltf["images"] = images
        gltf["textures"] = textures_
    with open(gltf_path, "w", encoding="utf-8") as f:
        json.dump(gltf, f)
    return gltf_path


def summary(m):
    sig = struct.pack("<I", m.signature).decode("latin-1")
    lines = ["%s, %d bitmaps, %d materials, %d groups, chunks: %s" % (
        sig, len(m.bitmaps), len(m.materials), len(m.groups), " ".join(t for t, _ in m.chunks) or "none")]
    for b in m.bitmaps:
        lines.append("  bitmap %s (kind %d, source %d)" % (b["path"], b["kind"], b["source"]))
    for gi, g in enumerate(m.groups):
        for pi, p in enumerate(g["primitives"]):
            lines.append("  group %d primitive %d: %d vertices, %d indices (%s), texture %s" % (
                gi, pi, p.desc_vertex_count, p.index_count, PRIMITIVE_TYPES.get(p.index_type, p.index_type),
                texture_of(m, p)))
    return "\n".join(lines)


def render_preview(m, texture_root=None, size=512, yaw=35.0, pitch=25.0):
    """A small software rendering (z-buffer, textures, simple light) of the
    model, as PNG bytes: a quick look without a 3D viewer."""
    import math

    try:
        from . import pngio, textures
    except ImportError:
        import pngio
        import textures
    tex_cache = {}

    def texture_pixels(path):
        if path not in tex_cache:
            source = find_texture_file(texture_root, path)
            if source is None:
                tex_cache[path] = None
            else:
                with open(source, "rb") as f:
                    t = textures.parse(f.read())
                rgba = textures.level_rgba(t, 0)
                if not any(rgba[3::4]):
                    # alpha all zero: a texture without alpha (drawn opaque)
                    rgba = bytearray(rgba)
                    rgba[3::4] = b"\xff" * (len(rgba) // 4)
                tex_cache[path] = (t.width, t.height, rgba)
        return tex_cache[path]

    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))

    def view(p):
        # Game axes (left-handed, y up); camera looks along +z after the turn.
        x, y, z = p
        x, z = x * cy - z * sy, x * sy + z * cy
        y, z = y * cp - z * sp, y * sp + z * cp
        return x, y, z

    tris = []
    for g in m.groups:
        for p in g["primitives"]:
            verts = [vertex(p, i) for i in range(p.desc_vertex_count)]
            tex = texture_pixels(texture_of(m, p)) if texture_root else None
            # Slot flags 0 (packed atlases, some glass): alpha not tested.
            alpha_test = bool(p.slots[0]["flags"]) if p.slot_count > 0 else False
            for a, b, c in triangles(p):
                tris.append(([view(verts[k][0]) for k in (a, b, c)], [verts[k][3] for k in (a, b, c)],
                             [verts[k][2] for k in (a, b, c)], tex, alpha_test))
    try:
        from . import pngio as png
    except ImportError:
        import pngio as png
    if not tris:
        return png.encode(1, 1, "RGBA", b"\0\0\0\0")
    xs = [v[0] for t in tris for v in t[0]]
    ys = [v[1] for t in tris for v in t[0]]
    span = max(max(xs) - min(xs), max(ys) - min(ys)) or 1.0
    scale = (size - 16) / span
    ox = (size - (max(xs) - min(xs)) * scale) / 2 - min(xs) * scale
    oy = (size - (max(ys) - min(ys)) * scale) / 2 - min(ys) * scale
    zbuf = [float("inf")] * (size * size)
    img = bytearray(b"\x30\x30\x38\xff" * (size * size))
    light = (0.4, 0.8, -0.45)
    for pts, uvs, cols, tex, alpha_test in tris:
        s = [(x * scale + ox, size - 1 - (y * scale + oy), z) for x, y, z in pts]
        (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = s
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(area) < 1e-9:
            continue
        ux, uy, uz = [pts[1][k] - pts[0][k] for k in range(3)]
        vx, vy, vz = [pts[2][k] - pts[0][k] for k in range(3)]
        nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        nl = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
        shade = 0.45 + 0.55 * abs(nx * light[0] + ny * light[1] + nz * light[2]) / nl
        minx, maxx = max(0, int(min(x0, x1, x2))), min(size - 1, int(max(x0, x1, x2)) + 1)
        miny, maxy = max(0, int(min(y0, y1, y2))), min(size - 1, int(max(y0, y1, y2)) + 1)
        for py in range(miny, maxy + 1):
            for px in range(minx, maxx + 1):
                fx, fy = px + 0.5, py + 0.5
                w0 = ((x1 - fx) * (y2 - fy) - (x2 - fx) * (y1 - fy)) / area
                w1 = ((x2 - fx) * (y0 - fy) - (x0 - fx) * (y2 - fy)) / area
                w2 = 1.0 - w0 - w1
                if w0 < 0 or w1 < 0 or w2 < 0:
                    continue
                z = w0 * z0 + w1 * z1 + w2 * z2
                at = py * size + px
                if z >= zbuf[at]:
                    continue
                r = gr = b = 200
                if tex and uvs[0] is not None:
                    tw, th, tp = tex
                    u = w0 * uvs[0][0] + w1 * uvs[1][0] + w2 * uvs[2][0]
                    v = w0 * uvs[0][1] + w1 * uvs[1][1] + w2 * uvs[2][1]
                    i = ((int(v * th) % th) * tw + int(u * tw) % tw) * 4
                    if alpha_test and tp[i + 3] < 64:
                        continue
                    r, gr, b = tp[i], tp[i + 1], tp[i + 2]
                elif cols[0] is not None:
                    r, gr, b = [int(w0 * cols[0][k] + w1 * cols[1][k] + w2 * cols[2][k]) for k in range(3)]
                zbuf[at] = z
                img[at * 4:at * 4 + 3] = bytes((min(255, int(r * shade)), min(255, int(gr * shade)),
                                                min(255, int(b * shade))))
    return png.encode(size, size, "RGBA", bytes(img))
