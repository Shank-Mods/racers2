"""Minimal PNG reader and writer (standard library only).

Image = (width, height, mode, pixels, palette)
  mode 'RGBA': pixels = bytes, 4 per pixel, rows top to bottom
  mode 'RGB' : 3 per pixel
  mode 'P'   : 1 index per pixel; palette = list of (r, g, b, a)
read() accepts every non-interlaced PNG (all colour types and bit depths;
16-bit samples are reduced to 8) and returns 'P' only for palette images.
"""
import struct
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"


def _chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def write(path, width, height, mode, pixels, palette=None, text=None):
    with open(path, "wb") as f:
        f.write(encode(width, height, mode, pixels, palette, text))


def encode(width, height, mode, pixels, palette=None, text=None):
    channels = {"RGBA": 4, "RGB": 3, "P": 1}[mode]
    color_type = {"RGBA": 6, "RGB": 2, "P": 3}[mode]
    stride = width * channels
    if len(pixels) != stride * height:
        raise ValueError("pixel data size does not match %dx%d %s" % (width, height, mode))
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        raw += pixels[y * stride:(y + 1) * stride]
    out = bytearray(SIGNATURE)
    out += _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0))
    if mode == "P":
        out += _chunk(b"PLTE", b"".join(bytes(c[:3]) for c in palette))
        alphas = bytes(c[3] for c in palette)
        last = len(alphas)
        while last > 0 and alphas[last - 1] == 255:
            last -= 1
        if last:
            out += _chunk(b"tRNS", alphas[:last])
    for key, value in (text or {}).items():
        out += _chunk(b"tEXt", key.encode("latin-1") + b"\0" + value.encode("latin-1"))
    out += _chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    out += _chunk(b"IEND", b"")
    return bytes(out)


def _paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def _unfilter(data, height, row_bytes, bpp):
    out = bytearray()
    prev = bytearray(row_bytes)
    pos = 0
    for _ in range(height):
        ftype = data[pos]
        row = bytearray(data[pos + 1:pos + 1 + row_bytes])
        pos += 1 + row_bytes
        if ftype == 1:
            for i in range(bpp, row_bytes):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ftype == 2:
            for i in range(row_bytes):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:
            for i in range(row_bytes):
                left = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(row_bytes):
                left = row[i - bpp] if i >= bpp else 0
                upleft = prev[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + _paeth(left, prev[i], upleft)) & 0xFF
        elif ftype != 0:
            raise ValueError("bad PNG filter %d" % ftype)
        out += row
        prev = row
    return out


def read(path):
    with open(path, "rb") as f:
        return decode(f.read())


def decode(data):
    if data[:8] != SIGNATURE:
        raise ValueError("not a PNG file")
    pos = 8
    idat = bytearray()
    palette = None
    trns = None
    header = None
    while pos < len(data):
        length, kind = struct.unpack_from(">I4s", data, pos)
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            palette = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif kind == b"tRNS":
            trns = body
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
    width, height, depth, color_type, _, _, interlace = header
    if interlace:
        raise ValueError("interlaced PNG files are not supported; save without interlacing")
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color_type]
    bits = depth * channels
    row_bytes = (width * bits + 7) // 8
    raw = _unfilter(zlib.decompress(bytes(idat)), height, row_bytes, max(1, bits // 8))

    # Samples, 8 bits each.
    if depth == 16:
        samples = raw[0::2]
    elif depth == 8:
        samples = raw
    else:
        samples = bytearray()
        per_byte = 8 // depth
        mask = (1 << depth) - 1
        for y in range(height):
            row = raw[y * row_bytes:(y + 1) * row_bytes]
            count = 0
            for byte in row:
                for k in range(per_byte):
                    if count == width * channels:
                        break
                    samples.append((byte >> (8 - depth * (k + 1))) & mask)
                    count += 1
        if color_type == 0:
            scale = 255 // mask
            samples = bytearray(s * scale for s in samples)

    if color_type == 3:
        alphas = trns or b""
        pal = [tuple(c) + ((alphas[i] if i < len(alphas) else 255),) for i, c in enumerate(palette)]
        return width, height, "P", bytes(samples), pal
    if color_type == 6:
        return width, height, "RGBA", bytes(samples), None
    out = bytearray()
    if color_type == 2:
        key = None
        if trns is not None:
            key = bytes(trns[0::2][:3]) if depth == 16 else bytes(trns[1::2][:3])
        for i in range(0, len(samples), 3):
            px = bytes(samples[i:i + 3])
            out += px + (b"\0" if key is not None and px == key else b"\xff")
    elif color_type == 0:
        key = trns[1] if trns is not None else None
        for s in samples:
            out += bytes((s, s, s, 0 if key is not None and s == key else 255))
    elif color_type == 4:
        for i in range(0, len(samples), 2):
            s, a = samples[i], samples[i + 1]
            out += bytes((s, s, s, a))
    return width, height, "RGBA", bytes(out), None


def to_rgba(image):
    width, height, mode, pixels, palette = image
    if mode == "RGBA":
        return pixels
    if mode == "RGB":
        out = bytearray()
        for i in range(0, len(pixels), 3):
            out += pixels[i:i + 3] + b"\xff"
        return bytes(out)
    table = [bytes(c) for c in palette]
    return b"".join(table[i] for i in pixels)
