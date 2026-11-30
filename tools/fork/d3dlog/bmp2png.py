"""Convert the 24-bit BMPs d3dlog writes to PNG (no Pillow needed).

    python bmp2png.py FILE.bmp [...]     writes FILE.png beside each
"""
import struct
import sys
import zlib


def convert(path):
    data = open(path, "rb").read()
    off = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    stride = (w * 3 + 3) & ~3
    rows = []
    for y in range(h):
        src = data[off + (h - 1 - y) * stride: off + (h - 1 - y) * stride + w * 3]
        rgb = bytearray(w * 3)
        rgb[0::3] = src[2::3]
        rgb[1::3] = src[1::3]
        rgb[2::3] = src[0::3]
        rows.append(b"\0" + bytes(rgb))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(rows), 6)) + chunk(b"IEND", b"")
    out = path[:-4] + ".png"
    open(out, "wb").write(png)
    return out


if __name__ == "__main__":
    for p in sys.argv[1:]:
        print(convert(p))
