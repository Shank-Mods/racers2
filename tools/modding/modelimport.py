"""Wavefront OBJ -> .MD2 (the game's model format), with a new collision block.

The template is the original model the new one replaces: its header,
textures (bitmaps), materials and primitive settings are kept, the geometry
comes from the OBJ, and the COLD chunk (collision) is generated:

  box   one box around the new geometry (as 549 retail models have: the
        CollisionBox record, centre, axes, half sizes), the default;
  mesh  the triangles themselves (a compound triangle block with a spatial
        tree, as 204 retail models have);
  keep  the template's block unchanged;
  none  no collision (as 230 retail models).

OBJ materials pick the texture: a material named as model-to-obj names them
(tex_<texture file name without extension>) uses that bitmap of the
template; texture coordinates and normals come from the OBJ (normals are
computed when missing). The Z axis is mirrored back (model-to-obj mirrors
it), so an exported and re-imported model is where it was. Skinned models
(SKN0) are not supported; the shadow volume (SHA0) is dropped.

COLD layout (CollisionResource as stored; CollisionResource::Relocate,
physics/collision/collisionresource.h): a 0x50 header (u32 0x82, compound /
simple / sphere / box pointers used as flags, sphere and box counts, f32
radius about the origin, f32[3] minimum and maximum, children: none here),
then the compound record (0x100: index count, triangle and vertex pointers
from the writer's address space, counts, centre, half sizes; the rest is
recomputed at load by RebuildBounds), boxes (15 f32), the u16 index tree,
triangles (0x1c: three vertex pointers, f32[3] normal, f32 n.v0) and
vertices (f32[3] position, f32[3] normal).
"""
import math
import os
import struct

try:
    from . import models
except ImportError:
    import models

VERTEX_BASE = 0x10000000  # the "writer's" address of the vertex array
LEAF_TRIANGLES = 24
MAX_DEPTH = 6


def material_name(path):
    return "tex_%s" % os.path.splitext(os.path.basename((path or "none").replace("\\", "/")))[0].replace(" ", "_")


# --- OBJ ---------------------------------------------------------------------

def parse_obj(text):
    """(positions, uvs, normals, [(material, [(v, vt, vn) x 3])])."""
    pos, uv, nrm = [], [], []
    faces = []
    material = None
    for line in text.splitlines():
        parts = line.split()
        if not parts or parts[0].startswith("#"):
            continue
        key = parts[0]
        if key == "v":
            pos.append(tuple(float(x) for x in parts[1:4]))
        elif key == "vt":
            uv.append((float(parts[1]), float(parts[2]) if len(parts) > 2 else 0.0))
        elif key == "vn":
            nrm.append(tuple(float(x) for x in parts[1:4]))
        elif key == "usemtl":
            material = parts[1] if len(parts) > 1 else None
        elif key == "f":
            corners = []
            for item in parts[1:]:
                bits = item.split("/")

                def index(k, count):
                    if len(bits) <= k or not bits[k]:
                        return None
                    i = int(bits[k])
                    return i - 1 if i > 0 else count + i

                corners.append((index(0, len(pos)), index(1, len(uv)), index(2, len(nrm))))
            for k in range(1, len(corners) - 1):  # fan for polygons
                faces.append((material, [corners[0], corners[k], corners[k + 1]]))
    return pos, uv, nrm, faces


# --- geometry ----------------------------------------------------------------

def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _norm(a):
    length = math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2])
    return (a[0] / length, a[1] / length, a[2] / length) if length > 1e-12 else (0.0, 1.0, 0.0)


def obj_to_game(pos, uv, nrm, faces):
    """Faces in game axes: [(material, [(position, uv, normal) x 3])], with
    Z mirrored back and the winding restored."""
    out = []
    for material, corners in faces:
        game = []
        for v, t, n in (corners[0], corners[2], corners[1]):
            p = pos[v]
            gp = (p[0], p[1], -p[2])
            gt = (uv[t][0], 1.0 - uv[t][1]) if t is not None else (0.0, 0.0)
            gn = (nrm[n][0], nrm[n][1], -nrm[n][2]) if n is not None else None
            game.append((gp, gt, gn))
        if any(c[2] is None for c in game):
            face_n = _norm(_cross(_sub(game[1][0], game[0][0]), _sub(game[2][0], game[0][0])))
            game = [(p, t, n if n is not None else face_n) for p, t, n in game]
        out.append((material, game))
    return out


# --- collision ---------------------------------------------------------------

def bounds(points):
    lo = tuple(min(p[k] for p in points) for k in range(3))
    hi = tuple(max(p[k] for p in points) for k in range(3))
    return lo, hi


def _header(compound, boxes, lo, hi):
    radius = math.sqrt(max(sum(c * c for c in (x, y, z)) for x in (lo[0], hi[0]) for y in (lo[1], hi[1])
                           for z in (lo[2], hi[2])))
    return struct.pack("<5I2if6f5II", 0x82, 0x01000000 if compound else 0, 0, 0, 0x02000000 if boxes else 0,
                       0, boxes, radius, *lo, *hi, 0, 0, 0, 0, 0, 0)


def collision_box(points):
    lo, hi = bounds(points)
    centre = tuple((lo[k] + hi[k]) / 2 for k in range(3))
    half = tuple((hi[k] - lo[k]) / 2 for k in range(3))
    box = struct.pack("<15f", *centre, 1, 0, 0, 0, 1, 0, 0, 0, 1, *half)
    return _header(False, 1, lo, hi) + box


def _axis_mask(half):
    """The tree shape RebuildBounds will choose (0x00508ee0)."""
    largest = max(half)
    mask = 0
    for bit, h in ((4, half[0]), (2, half[1]), (1, half[2])):
        if h > 0 and largest / h < 6.0:
            mask |= bit
    if mask in (1, 2, 4, 7, 0):
        return 7
    return mask


def _tree(tris, boxes, centre, half, mask, leaf=LEAF_TRIANGLES):
    """u16 words of the index tree (CollectCompoundVolumeTriangles,
    CollectCompoundAreaTriangles): a leaf is [0, count, triangle ...], a node
    [child mask, word offset of each present child from the node]."""
    if mask == 7:
        axes = (0, 1, 2)
    else:
        first = 1 if mask == 3 else 0
        second = 1 if mask == 6 else 2
        axes = (first, second)
    words = []

    def build(indices, c, h, depth):
        at = len(words)
        if len(indices) <= leaf or depth >= MAX_DEPTH:
            words.extend([0, len(indices)] + indices)
            return at
        children = []
        for child in range(1 << len(axes)):
            cc = list(c)
            ch = list(h)
            for bit, axis in enumerate(axes):
                ch[axis] = h[axis] / 2
                cc[axis] = c[axis] + (ch[axis] if child >> bit & 1 else -ch[axis])
            inside = []
            for i in indices:
                lo, hi = boxes[i]
                if all(lo[a] <= cc[a] + ch[a] and hi[a] >= cc[a] - ch[a] for a in axes):
                    inside.append(i)
            children.append((child, inside, cc, ch))
        present = [c_ for c_ in children if c_[1]]
        if all(len(c_[1]) == len(indices) for c_ in present):
            words.extend([0, len(indices)] + indices)  # splitting does not help
            return at
        mask_bits = 0
        for child, inside, _, _ in present:
            mask_bits |= 1 << child
        words.append(mask_bits)
        slots = len(words)
        words.extend([0] * len(present))
        for k, (child, inside, cc, ch) in enumerate(present):
            words[slots + k] = build(inside, tuple(cc), tuple(ch), depth + 1) - at
        return at

    build(list(range(len(tris))), centre, half, 0)
    if len(words) > 0xFFFF or max(words) > 0xFFFF:
        raise ValueError("collision tree too large; use --collision box")
    return words


def collision_mesh(triangles):
    """A compound triangle block for [(p0, p1, p2)] in game axes."""
    verts = []
    index = {}
    tri_idx = []
    for tri in triangles:
        ids = []
        for p in tri:
            key = tuple(struct.unpack("<3f", struct.pack("<3f", *p)))
            if key not in index:
                index[key] = len(verts)
                verts.append(key)
            ids.append(index[key])
        tri_idx.append(ids)
    if len(tri_idx) > 0xFFFF:
        raise ValueError("too many triangles for a collision mesh")
    normals = [[0.0, 0.0, 0.0] for _ in verts]
    records = bytearray()
    boxes = []
    for a, b, c in tri_idx:
        n = _norm(_cross(_sub(verts[b], verts[a]), _sub(verts[c], verts[a])))
        d = n[0] * verts[a][0] + n[1] * verts[a][1] + n[2] * verts[a][2]
        records += struct.pack("<3I4f", *(VERTEX_BASE + 0x18 * k for k in (a, b, c)), *n, d)
        for k in (a, b, c):
            for j in range(3):
                normals[k][j] += n[j]
        boxes.append(bounds([verts[a], verts[b], verts[c]]))
    vertex_bytes = b"".join(struct.pack("<6f", *v, *_norm(tuple(normals[i]))) for i, v in enumerate(verts))
    lo, hi = bounds(verts)
    centre = tuple((lo[k] + hi[k]) / 2 for k in range(3))
    half = tuple(max((hi[k] - lo[k]) / 2, 1e-3) for k in range(3))
    mask = _axis_mask(half)
    for leaf in (LEAF_TRIANGLES, 48, 96, 192, 384):
        try:
            words = _tree(tri_idx, boxes, centre, half, mask, leaf)
            break
        except ValueError:
            continue
    else:
        raise ValueError("collision tree too large; use --collision box")
    if len(words) & 1:
        words.append(0)  # keep the triangles 4-byte aligned (retail trees are even)
    compound = bytearray(0x100)
    struct.pack_into("<IiIIii", compound, 0, 0x01000100, len(words), 0x01000200, VERTEX_BASE, len(verts), len(tri_idx))
    struct.pack_into("<3f3f", compound, 0x18, *centre, *half)
    return (_header(True, 0, lo, hi) + bytes(compound) + struct.pack("<%dH" % len(words), *words) + bytes(records)
            + vertex_bytes)


# --- the model ---------------------------------------------------------------

def from_obj(obj_text, template_data, collision="box"):
    m = models.parse(template_data)
    if m.signature != models.MDL2:
        raise ValueError("the template must be an MDL2 model (most retail models are)")
    if any(tag == "SKN0" for tag, _ in m.chunks):
        raise ValueError("skinned models (SKN0) are not supported")
    pos, uv, nrm, faces = parse_obj(obj_text)
    game = obj_to_game(pos, uv, nrm, faces)
    if not game:
        raise ValueError("the OBJ has no faces")

    # bitmap per material name, and a template primitive per bitmap
    by_name = {}
    for i, b in enumerate(m.bitmaps):
        by_name.setdefault(material_name(b["path"]), i)
    template_prims = [p for g in m.groups for p in g["primitives"]]
    prim_for_bitmap = {}
    for p in template_prims:
        for slot in p.slots[:max(0, p.slot_count)]:
            if slot["texture"] >= 0:
                prim_for_bitmap.setdefault(slot["texture"], p)
    groups = {}
    for material, tri in game:
        if material not in by_name and material is not None and material != "tex_none":
            raise ValueError("material %r is none of the template's textures (%s)" % (
                material, ", ".join(sorted(by_name))))
        groups.setdefault(by_name.get(material, -1), []).append(tri)

    prims = []
    for bitmap, tris in groups.items():
        base = prim_for_bitmap.get(bitmap, template_prims[0])
        verts = []
        lookup = {}
        indices = []
        for tri in tris:
            for p, t, n in tri:
                key = (p, t, n)
                if key not in lookup:
                    lookup[key] = len(verts)
                    verts.append(key)
                indices.append(lookup[key])
        if len(verts) > 0xFFFF:
            raise ValueError("more than 65535 vertices with one texture")
        with_color = bool(base.attributes & 4)
        stride = 36 if with_color else 32
        vbytes = bytearray()
        for p, t, n in verts:
            vbytes += struct.pack("<3f3f", *p, *n)
            if with_color:
                vbytes += struct.pack("<I", 0xFFFFFFFF)
            vbytes += struct.pack("<2f", *t)
        prim = models.Primitive()
        record = bytearray(base.record)
        struct.pack_into("<HH", record, 0, len(indices) // 3, len(verts))
        if bitmap >= 0:
            struct.pack_into("<h", record, 0x18, 1)
            struct.pack_into("<ihBB", record, 0x1C, 0, bitmap, 0, base.slots[0]["flags"] if base.slot_count else 3)
        prim.record = bytes(record)
        desc = bytearray(base.description)
        struct.pack_into("<IIIIiiHH", desc, 0, 0, 12, 24 if with_color else 0x80000000, 28 if with_color else 24,
                         stride, 1, 15 if with_color else 11, len(verts))
        prim.description = bytes(desc)
        prim.vertices = bytes(vbytes)
        prim.index_info = struct.pack("<iii", 1, 0, len(indices))  # retail: 1, list, count
        prim.indices = tuple(indices)
        prims.append(prim)

    group = {"record": bytearray(m.groups[0]["record"]) if m.groups and m.groups[0]["record"] else bytearray(0x14),
             "vectors": None, "primitives": prims}
    struct.pack_into("<IIiI", group["record"], 0, 1, struct.unpack_from("<I", group["record"], 4)[0], len(prims), 0)
    group["record"] = bytes(group["record"])
    m.groups = [group]
    m.packets = None

    points = [p for _, tri in game for p, _, _ in tri]
    lo, hi = bounds(points)
    if m.bounds_present:
        m.bounds = {"min": lo, "max": hi, "origin": (0.0, 0.0, 0.0), "yaw": 0.0}

    chunks = []
    for tag, body in m.chunks:
        if tag == "COLD":
            if collision == "keep":
                chunks.append((tag, body))
            elif collision == "box":
                chunks.append((tag, collision_box(points)))
            elif collision == "mesh":
                chunks.append((tag, collision_mesh([[p for p, _, _ in tri] for _, tri in game])))
            elif collision == "none":
                chunks.append((tag, b""))
            else:
                raise ValueError("collision: box, mesh, keep or none")
        elif tag == "SHA0":
            continue
        else:
            chunks.append((tag, body))
    m.chunks = chunks

    # GEO1 chunk size: from after its header to the end of the geometry.
    geometry = bytearray(struct.pack("<i", 1))
    geometry += group["record"]
    for p in prims:
        geometry += p.record + p.description + p.vertices + p.index_info + struct.pack("<%dH" % len(p.indices),
                                                                                       *p.indices)
    m.geometry_chunk = (models.GEO1, len(geometry))
    return models.build(m)
