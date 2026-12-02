"""Extract one file from the LR2 GTC archive: gtc_extract.py <name substring> <out path>"""
import struct, sys
GAME = r"C:\Program Files (x86)\LEGO Media\LEGO Racers 2"
fl = open(GAME + r"\FILELIST.INF", "rb").read()
ci = open(GAME + r"\COMPRESS.INF", "rb").read()
gtc = open(GAME + r"\GAMEDATA.GTC", "rb")
records = [struct.unpack_from("<5I", ci, i) for i in range(0, len(ci), 20)]
cache = {}


def decompress(src, pos):
    dst = bytearray()
    def ctl():
        nonlocal pos
        w = struct.unpack_from("<I", src, pos)[0]; pos += 4; return w
    control = ctl(); remaining = 32
    def adv():
        nonlocal control, remaining
        remaining -= 1; control >>= 1
        if remaining == 0:
            control = ctl(); remaining = 32
    while True:
        if control & 1 == 0:
            dst.append(src[pos]); pos += 1
        else:
            adv()
            if control & 1:
                d = src[pos] | (src[pos + 1] << 8); pos += 2
                m = len(dst) + (d >> 3) - 0x2000
                count = d & 7
                if count == 0:
                    count = src[pos]; pos += 1
                    if count & 0x80:
                        m -= 0x2000
                    count &= 0x7f
                    if count == 1:
                        return bytes(dst)
                    if count == 0:
                        count = src[pos] | (src[pos + 1] << 8); pos += 2
                    else:
                        count += 2
                else:
                    count += 2
                for _ in range(count):
                    dst.append(dst[m]); m += 1
            else:
                m = len(dst) + src[pos] - 256; pos += 1
                dst.append(dst[m]); dst.append(dst[m + 1]); m += 2
                adv()
                if control & 1:
                    dst.append(dst[m]); dst.append(dst[m + 1]); m += 2
                adv()
                if control & 1:
                    dst.append(dst[m])
        adv()


def block(i):
    if i not in cache:
        off, srcoff, stored, _, _ = records[i]
        gtc.seek(off)
        if stored < 0x20000:
            data = gtc.read(stored)
            out = decompress(data, stored - srcoff)
        else:
            out = gtc.read(0x20000)
        cache[i] = out
    return cache[i]


def read(offset, size):
    out = bytearray()
    while size > 0:
        b = block(offset >> 17); o = offset & 0x1ffff
        n = min(size, 0x20000 - o)
        out += b[o:o + n]; size -= n; offset += n
    return bytes(out)


entries = []
for i in range(0, len(fl), 0x88):
    name = fl[i:i + 128].split(b"\0")[0].decode("latin1")
    off, size = struct.unpack_from("<II", fl, i + 128)
    entries.append((name, off, size))
if __name__ == "__main__":
    hits = [e for e in entries if sys.argv[1].upper() in e[0].upper()]
    for e in hits:
        print(e)
    if len(sys.argv) > 2 and hits:
        open(sys.argv[2], "wb").write(read(hits[0][1], hits[0][2]))
