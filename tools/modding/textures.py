"""Textures: .MIP (a TGA with an AIF1 block and its whole mip chain) and .TGA.

Layout (BitmapImage::LoadFile, docs/data-formats.md):
    18-byte TGA header (no RLE: image type 1 palette, 2 true colour)
    ID: 20 bytes in a .MIP: "AIF1", u32 mip levels, u32 recommend
        compression, u32 allow compression, u32 alpha channel
    palette: 256 x BGRA (or BGR) for 8-bit images
    pixels of every mip level, bottom row first (descriptor bit 5 clear),
    each level half the size of the previous one down to a side of 1
    (8-bit indices, 24-bit BGR, 32-bit BGRA)
    anything after the pixels is kept (two retail .TGA files end with a
    26-byte TGA 2.0 footer).

In retail every smaller level is the previous one shrunk 2 x 2 -> 1 with
the channels averaged and rounded down; for 8-bit images that average is
matched to the nearest palette colour (checked: 32-bit all, 8-bit 99.96% of
pixels). make_mips() does the same.
"""
import struct

try:
    from . import pngio
except ImportError:
    import pngio


class Texture:
    def __init__(self):
        self.header = None  # list of the 12 TGA header fields
        self.image_id = b""
        self.palette = b""
        self.levels = []  # (width, height, raw bytes as stored, bottom-up)
        self.trailer = b""

    # header fields
    @property
    def width(self):
        return self.header[8]

    @property
    def height(self):
        return self.header[9]

    @property
    def bpp(self):
        return self.header[10]

    @property
    def palette_entry_bytes(self):
        return self.header[5] // 8

    @property
    def top_down(self):
        return bool(self.header[11] & 0x20)

    @property
    def aif(self):
        if len(self.image_id) == 20 and self.image_id[:4] == b"AIF1":
            return list(struct.unpack_from("<IIII", self.image_id, 4))
        return None

    def palette_rgba(self):
        n = self.palette_entry_bytes
        out = []
        for i in range(0, len(self.palette), n):
            b, g, r = self.palette[i:i + 3]
            a = self.palette[i + 3] if n == 4 else 255
            out.append((r, g, b, a))
        return out


HEADER = "<BBBHHBHHHHBB"


def level_sizes(width, height, count):
    out = []
    for _ in range(count):
        out.append((width, height))
        width = max(1, width // 2)
        height = max(1, height // 2)
    return out


def full_chain_count(width, height):
    n = 1
    while width > 1 and height > 1:
        width //= 2
        height //= 2
        n += 1
    return n


def parse(data):
    t = Texture()
    t.header = list(struct.unpack_from(HEADER, data, 0))
    id_length, cmap_type, image_type = t.header[0:3]
    if image_type not in (1, 2, 3):
        raise ValueError("unsupported TGA image type %d (RLE is not used by the game)" % image_type)
    pos = 18
    t.image_id = data[pos:pos + id_length]
    pos += id_length
    cmap_bytes = t.header[4] * t.header[5] // 8 if cmap_type else 0
    t.palette = data[pos:pos + cmap_bytes]
    pos += cmap_bytes
    aif = t.aif
    count = aif[0] if aif else 1
    pixel_bytes = t.bpp // 8
    for w, h in level_sizes(t.width, t.height, count):
        n = w * h * pixel_bytes
        if pos + n > len(data):
            raise ValueError("file too short for its mip chain")
        t.levels.append((w, h, data[pos:pos + n]))
        pos += n
    t.trailer = data[pos:]
    return t


def build(t):
    out = bytearray(struct.pack(HEADER, *t.header))
    out += t.image_id + t.palette
    for _, _, raw in t.levels:
        out += raw
    out += t.trailer
    return bytes(out)


# --- pixels ------------------------------------------------------------------

def _flip_rows(raw, width, height, pixel_bytes):
    stride = width * pixel_bytes
    return b"".join(raw[(height - 1 - y) * stride:(height - y) * stride] for y in range(height))


def level_rgba(t, index=0):
    """Level `index` as top-down RGBA bytes."""
    w, h, raw = t.levels[index]
    if not t.top_down:
        raw = _flip_rows(raw, w, h, t.bpp // 8)
    if t.bpp == 8:
        table = [bytes(c) for c in t.palette_rgba()]
        return b"".join(table[i] for i in raw)
    out = bytearray(w * h * 4)
    if t.bpp == 32:
        out[0::4] = raw[2::4]
        out[1::4] = raw[1::4]
        out[2::4] = raw[0::4]
        out[3::4] = raw[3::4]
    elif t.bpp == 24:
        out[0::4] = raw[2::3]
        out[1::4] = raw[1::3]
        out[2::4] = raw[0::3]
        out[3::4] = b"\xff" * (w * h)
    else:
        raise ValueError("%d-bit pixels are not supported" % t.bpp)
    return bytes(out)


def to_png(t, level=0, opaque=False):
    """PNG bytes of one level: palette images stay palette images."""
    w, h, raw = t.levels[level]
    if t.bpp == 8:
        indices = raw if t.top_down else _flip_rows(raw, w, h, 1)
        pal = t.palette_rgba()
        if opaque:
            pal = [c[:3] + (255,) for c in pal]
        return pngio.encode(w, h, "P", indices, pal)
    rgba = level_rgba(t, level)
    if t.bpp == 24:
        rgb = bytearray(w * h * 3)
        rgb[0::3] = rgba[0::4]
        rgb[1::3] = rgba[1::4]
        rgb[2::3] = rgba[2::4]
        return pngio.encode(w, h, "RGB", bytes(rgb))
    if opaque:
        rgba = bytearray(rgba)
        rgba[3::4] = b"\xff" * (w * h)
    return pngio.encode(w, h, "RGBA", bytes(rgba))


def _nearest_factory(palette):
    cache = {}
    pal = list(palette)

    def nearest(c):
        hit = cache.get(c)
        if hit is None:
            r, g, b, a = c
            best = 0
            best_d = 1 << 30
            for i, (pr, pg, pb, pa) in enumerate(pal):
                d = (pr - r) * (pr - r) + (pg - g) * (pg - g) + (pb - b) * (pb - b) + (pa - a) * (pa - a)
                if d < best_d:
                    best_d = d
                    best = i
                    if d == 0:
                        break
            cache[c] = hit = best
        return hit

    return nearest


def _shrink(rgba, w, h):
    w2, h2 = max(1, w // 2), max(1, h // 2)
    out = bytearray(w2 * h2 * 4)
    for y in range(h2):
        y0 = min(2 * y, h - 1)
        y1 = min(2 * y + 1, h - 1)
        for x in range(w2):
            x0 = min(2 * x, w - 1)
            x1 = min(2 * x + 1, w - 1)
            pts = {(x0, y0), (x1, y0), (x0, y1), (x1, y1)}
            for c in range(4):
                s = sum(rgba[(py * w + px) * 4 + c] for px, py in pts)
                out[(y * w2 + x) * 4 + c] = s // len(pts)
    return bytes(out), w2, h2


def quantize(rgba, max_colors=256):
    """(palette as RGBA tuples, indices) for top-down RGBA pixels: exact
    when the image has few enough colours, otherwise median cut."""
    pixels = [tuple(rgba[i:i + 4]) for i in range(0, len(rgba), 4)]
    unique = sorted(set(pixels))
    if len(unique) <= max_colors:
        index = {c: i for i, c in enumerate(unique)}
        return unique, bytes(index[p] for p in pixels)
    counts = {}
    for p in pixels:
        counts[p] = counts.get(p, 0) + 1
    boxes = [list(counts.items())]
    while len(boxes) < max_colors:
        # split the box with the widest channel range (weighted by size)
        best = None
        for bi, box in enumerate(boxes):
            if len(box) < 2:
                continue
            for c in range(4):
                lo = min(col[c] for col, _ in box)
                hi = max(col[c] for col, _ in box)
                score = (hi - lo) * len(box)
                if best is None or score > best[0]:
                    best = (score, bi, c)
        if best is None or best[0] == 0:
            break
        _, bi, c = best
        box = sorted(boxes.pop(bi), key=lambda e: e[0][c])
        total = sum(n for _, n in box)
        acc = 0
        cut = 1
        for k, (_, n) in enumerate(box):
            acc += n
            if acc >= total / 2:
                cut = max(1, min(len(box) - 1, k + 1))
                break
        boxes.append(box[:cut])
        boxes.append(box[cut:])
    palette = []
    for box in boxes:
        total = sum(n for _, n in box)
        palette.append(tuple(sum(col[c] * n for col, n in box) // total for c in range(4)))
    nearest = _nearest_factory(palette)
    return palette, bytes(nearest(p) for p in pixels)


def from_png(png_data, template):
    """A texture in the template's format (bit depth, palette size, AIF1
    flags) with the PNG's picture. Returns the template's own bytes when the
    picture is unchanged, so an unedited round trip is exact."""
    image = pngio.decode(png_data)
    w, h, mode, pixels, png_palette = image
    rgba = pngio.to_rgba(image)
    t = template
    same_size = (w, h) == (t.width, t.height)
    if same_size and rgba == level_rgba(t, 0):
        return build(t)
    if w & (w - 1) or h & (h - 1):
        raise ValueError("%dx%d: texture sides must be powers of two" % (w, h))
    out = Texture()
    out.header = list(t.header)
    out.header[8], out.header[9] = w, h
    out.image_id = t.image_id
    out.trailer = t.trailer
    aif = t.aif
    count = 1
    if aif:
        count = aif[0] if same_size else (full_chain_count(w, h) if aif[0] > 1 else 1)
        out.image_id = t.image_id[:4] + struct.pack("<IIII", count, aif[1], aif[2], aif[3]) + t.image_id[20:]
    flip = not t.top_down

    def store(raw, lw, lh, nbytes):
        return _flip_rows(raw, lw, lh, nbytes) if flip else raw

    if t.bpp == 8:
        if mode == "P" and len(png_palette) <= 256:
            palette = list(png_palette)
            indices = pixels
        else:
            palette, indices = quantize(rgba, t.header[4] or 256)
        entries = t.header[4] or 256
        palette = palette + [(0, 0, 0, 0)] * (entries - len(palette))
        nb = t.palette_entry_bytes
        out.palette = b"".join(bytes((b, g, r, a)[:nb]) for r, g, b, a in palette)
        nearest = _nearest_factory(palette)
        levels = [(w, h, store(indices, w, h, 1))]
        cur = b"".join(bytes(palette[i]) for i in indices)
        lw, lh = w, h
        for _ in range(count - 1):
            cur, lw, lh = _shrink(cur, lw, lh)
            idx = bytes(nearest(tuple(cur[i:i + 4])) for i in range(0, len(cur), 4))
            cur = b"".join(bytes(palette[i]) for i in idx)
            levels.append((lw, lh, store(idx, lw, lh, 1)))
        out.levels = levels
        return build(out)

    nb = t.bpp // 8
    out.palette = t.palette

    def pack(px, lw, lh):
        raw = bytearray(lw * lh * nb)
        raw[0::nb] = px[2::4]
        raw[1::nb] = px[1::4]
        raw[2::nb] = px[0::4]
        if nb == 4:
            raw[3::4] = px[3::4]
        return store(bytes(raw), lw, lh, nb)

    levels = [(w, h, pack(rgba, w, h))]
    cur, lw, lh = rgba, w, h
    for _ in range(count - 1):
        cur, lw, lh = _shrink(cur, lw, lh)
        levels.append((lw, lh, pack(cur, lw, lh)))
    out.levels = levels
    return build(out)


def make_mips_like(t):
    """Rebuilds levels 1.. of t from level 0 as the retail tools did (used to
    check the rule on retail files)."""
    w, h, _ = t.levels[0]
    rgba = level_rgba(t, 0)
    pal = t.palette_rgba() if t.bpp == 8 else None
    nearest = _nearest_factory(pal) if pal else None
    result = [t.levels[0]]
    cur, lw, lh = rgba, w, h
    for _ in range(len(t.levels) - 1):
        cur, lw, lh = _shrink(cur, lw, lh)
        if pal:
            idx = bytes(nearest(tuple(cur[i:i + 4])) for i in range(0, len(cur), 4))
            cur = b"".join(bytes(pal[i]) for i in idx)
            raw = idx if t.top_down else _flip_rows(idx, lw, lh, 1)
        else:
            nb = t.bpp // 8
            raw = bytearray(lw * lh * nb)
            raw[0::nb] = cur[2::4]
            raw[1::nb] = cur[1::4]
            raw[2::nb] = cur[0::4]
            if nb == 4:
                raw[3::4] = cur[3::4]
            raw = bytes(raw) if t.top_down else _flip_rows(bytes(raw), lw, lh, nb)
        result.append((lw, lh, raw))
    return result
