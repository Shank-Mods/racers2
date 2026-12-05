"""Reads a COLD block's triangle tree the way the game walks it, to check
generated (and retail) collision blocks: every triangle a query box touches
must come back as a candidate.

Ports of CollectCompoundVolumeTriangles (0x0050a8b0, three axes) and
CollectCompoundAreaTriangles (0x0050a470, two axes) for the candidate
search; RebuildBounds (0x00508ee0) for the tree shape.
"""
import struct


def parse_compound(cold):
    sig, compound = struct.unpack_from("<2I", cold, 0)
    if sig != 0x82 or not compound:
        return None
    boxes = struct.unpack_from("<i", cold, 0x18)[0]
    spheres = struct.unpack_from("<i", cold, 0x14)[0]
    c = 0x50
    index_count, _, vptr, vcount, tcount = struct.unpack_from("<iIIii", cold, c + 4)
    centre = struct.unpack_from("<3f", cold, c + 0x18)
    half = struct.unpack_from("<3f", cold, c + 0x24)
    at = c + 0x100 + 0x14 * spheres + 0x3c * boxes
    words = struct.unpack_from("<%dH" % index_count, cold, at)
    at += 2 * index_count
    tris = []
    for k in range(tcount):
        a, b, cc = struct.unpack_from("<3I", cold, at + 0x1c * k)
        tris.append(tuple((p - vptr) // 0x18 for p in (a, b, cc)))
    at += 0x1c * tcount
    verts = [struct.unpack_from("<3f", cold, at + 0x18 * k) for k in range(vcount)]
    return {"words": words, "centre": centre, "half": half, "tris": tris, "verts": verts}


def tree_mask(half):
    largest = max(half)
    mask = 0
    for bit, h in ((4, half[0]), (2, half[1]), (1, half[2])):
        if h > 0 and largest / h < 6.0:
            mask |= bit
    return 7 if mask in (0, 1, 2, 4, 7) else mask


def candidates(t, lo, hi):
    """Triangle indices the game would test for the box lo..hi."""
    words, half = t["words"], t["half"]
    out = set()
    if words[0] == 0:
        return set(words[2:2 + words[1]])
    mask = tree_mask(half)
    if mask == 7:
        axes = (0, 1, 2)
    else:
        axes = (1 if mask == 3 else 0, 1 if mask == 6 else 2)
    queue = [(0, 1, tuple(t["centre"]))]
    while queue:
        at, scale, centre = queue.pop()
        node = words[at:]
        if node[0] == 0:
            out.update(node[2:2 + node[1]])
            continue
        offset = 1
        for child in range(1 << len(axes)):
            if not node[0] >> child & 1:
                continue
            word = node[offset]
            offset += 1
            # the child is visited when the box reaches its side of the split
            reach = True
            for bit, axis in enumerate(axes):
                high = child >> bit & 1
                if high and hi[axis] < centre[axis]:
                    reach = False
                if not high and lo[axis] > centre[axis]:
                    reach = False
            if not reach:
                continue
            c = list(centre)
            for bit, axis in enumerate(axes):
                step = half[axis] / (scale * 2)
                c[axis] += step if child >> bit & 1 else -step
            queue.append((at + word, scale * 2, tuple(c)))
    return out


def missing(t, lo, hi):
    """Triangles that touch the box but are not candidates (should be none)."""
    found = candidates(t, lo, hi)
    out = []
    for i, tri in enumerate(t["tris"]):
        pts = [t["verts"][k] for k in tri]
        tlo = [min(p[a] for p in pts) for a in range(3)]
        thi = [max(p[a] for p in pts) for a in range(3)]
        if all(tlo[a] <= hi[a] and thi[a] >= lo[a] for a in range(3)) and i not in found:
            out.append(i)
    return out
