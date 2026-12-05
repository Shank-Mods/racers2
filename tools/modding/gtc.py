"""The game archive: GAMEDATA.GTC with its two index files.

FILELIST.INF   5767 x 0x88: char[0x80] upper-case path, u32 offset, u32 size
               (offsets in the uncompressed stream, in file order, each file
               starting on a 2048-byte boundary).
COMPRESS.INF   one 0x14 record per 128 KiB block of the uncompressed stream:
               u32 position in GAMEDATA.GTC, u32 length of the compressed
               data, u32 stored length (a multiple of 2048; 0x20000 means
               the block is stored as is), u32, u32 (not read by the game).
GAMEDATA.GTC   the blocks back to back. A compressed block is stored as
               (stored - length) padding bytes, then the LZ data, so that the
               data ends at the end of the game's 0x20040-byte work buffer.

Readers: FileManager::Initialize, GtcBlockCache::LoadBlock and
DecompressGtcBlock (0x004e7bb0) in the game; see docs/data-formats.md.
"""
import struct

BLOCK = 0x20000
SECTOR = 0x800
ENTRY = 0x88
RECORD = 0x14

FILELIST = "FILELIST.INF"
COMPRESS = "COMPRESS.INF"
GAMEDATA = "GAMEDATA.GTC"


class Entry:
    __slots__ = ("name", "offset", "size")

    def __init__(self, name, offset, size):
        self.name = name  # str, as stored (upper case, backslashes)
        self.offset = offset
        self.size = size

    def __repr__(self):
        return "Entry(%r, 0x%x, %d)" % (self.name, self.offset, self.size)


class Record:
    __slots__ = ("position", "length", "stored", "unk0c", "unk10")

    def __init__(self, position, length, stored, unk0c, unk10):
        self.position = position
        self.length = length
        self.stored = stored
        self.unk0c = unk0c
        self.unk10 = unk10

    @property
    def compressed(self):
        return self.stored < BLOCK

    def pack(self):
        return struct.pack("<5I", self.position, self.length, self.stored, self.unk0c, self.unk10)


def parse_filelist(data):
    if len(data) % ENTRY:
        raise ValueError("FILELIST.INF size %d is not a multiple of 0x88" % len(data))
    entries = []
    for at in range(0, len(data), ENTRY):
        raw = data[at:at + 0x80]
        name = raw.split(b"\0", 1)[0].decode("latin-1")
        offset, size = struct.unpack_from("<II", data, at + 0x80)
        entries.append(Entry(name, offset, size))
    return entries


def build_filelist(entries):
    out = bytearray()
    for e in entries:
        name = e.name.encode("latin-1")
        if len(name) >= 0x80:
            raise ValueError("path too long for the archive (127 characters at most): %s" % e.name)
        out += name.ljust(0x80, b"\0") + struct.pack("<II", e.offset, e.size)
    return bytes(out)


def parse_compress(data):
    if len(data) % RECORD:
        raise ValueError("COMPRESS.INF size %d is not a multiple of 0x14" % len(data))
    return [Record(*struct.unpack_from("<5I", data, at)) for at in range(0, len(data), RECORD)]


def build_compress(records):
    return b"".join(r.pack() for r in records)


# --- the LZ format ---------------------------------------------------------
#
# Control words: u32, read bit 0 first; a new word is read (from the current
# source position, between the other bytes) as soon as the previous one's
# 32 bits are used, *including* after the last token's bit.
#
#   0                literal byte
#   1 0  b  x  y     short match: distance 256 - b (1..256), 2 bytes,
#                    then 2 more if x, then 1 more if y
#   1 1  w           long match, w = u16: distance 0x2000 - (w >> 3),
#                    length (w & 7) + 2 for w & 7 = 1..7;
#                    w & 7 = 0: next byte c; c & 0x80 adds 0x2000 to the
#                    distance; c & 0x7f: 1 ends the block, 0 a u16 length
#                    follows, else length (c & 0x7f) + 2


def decompress(src, pos=0, trace=None):
    """Decompresses one block starting at src[pos]. Returns bytes. With a
    list as `trace`, appends one token per step: ('L',) literal,
    ('S', dist, len), ('M', dist, len, form) with form 'w' (3 bit count),
    'c' (count byte), 'x' (u16 count), and ('E', far) at the end."""
    dst = bytearray()
    control = src[pos] | src[pos + 1] << 8 | src[pos + 2] << 16 | src[pos + 3] << 24
    pos += 4
    remaining = 32
    while True:
        if control & 1:
            remaining -= 1
            control >>= 1
            if remaining == 0:
                control = src[pos] | src[pos + 1] << 8 | src[pos + 2] << 16 | src[pos + 3] << 24
                pos += 4
                remaining = 32
            if not control & 1:
                dist = 256 - src[pos]
                pos += 1
                length = 2
                for extra in (2, 1):
                    remaining -= 1
                    control >>= 1
                    if remaining == 0:
                        control = src[pos] | src[pos + 1] << 8 | src[pos + 2] << 16 | src[pos + 3] << 24
                        pos += 4
                        remaining = 32
                    if control & 1:
                        length += extra
                if trace is not None:
                    trace.append(("S", dist, length))
            else:
                word = src[pos] | src[pos + 1] << 8
                pos += 2
                dist = 0x2000 - (word >> 3)
                length = word & 7
                form = "w"
                if length == 0:
                    c = src[pos]
                    pos += 1
                    if c & 0x80:
                        dist += 0x2000
                    length = c & 0x7F
                    if length == 1:
                        if trace is not None:
                            trace.append(("E", dist))
                        return bytes(dst)
                    if length == 0:
                        length = src[pos] | src[pos + 1] << 8
                        pos += 2
                        form = "x"
                    else:
                        length += 2
                        form = "c"
                else:
                    length += 2
                if trace is not None:
                    trace.append(("M", dist, length, form))
            start = len(dst) - dist
            if start < 0:
                raise ValueError("match before the block start")
            if dist >= length:
                dst += dst[start:start + length]
            else:
                for i in range(length):
                    dst.append(dst[start + i])
        else:
            dst.append(src[pos])
            pos += 1
            if trace is not None:
                trace.append(("L",))
        remaining -= 1
        control >>= 1
        if remaining == 0:
            control = src[pos] | src[pos + 1] << 8 | src[pos + 2] << 16 | src[pos + 3] << 24
            pos += 4
            remaining = 32


class _Writer:
    """Emits tokens in the order DecompressGtcBlock reads them: a control
    word's slot is reserved exactly where the decoder reads the next word
    (right after the step that used the previous word's 32nd bit)."""

    def __init__(self):
        self.out = bytearray(4)
        self.slot = 0
        self.word = 0
        self.used = 0

    def bit(self, value):
        if value:
            self.word |= 1 << self.used
        self.used += 1

    def advance(self):
        if self.used == 32:
            struct.pack_into("<I", self.out, self.slot, self.word)
            self.slot = len(self.out)
            self.out += b"\0\0\0\0"
            self.word = 0
            self.used = 0

    def literal(self, byte):
        self.bit(0)
        self.out.append(byte)
        self.advance()

    def match(self, dist, length):
        self.bit(1)
        self.advance()
        if dist <= 256 and length <= 5:
            self.bit(0)
            self.out.append(256 - dist)
            self.advance()
            self.bit(length >= 4)
            self.advance()
            self.bit(length in (3, 5))
            self.advance()
            return
        self.bit(1)
        far = dist > 0x2000
        if far:
            dist -= 0x2000
        word = (0x2000 - dist) << 3
        if 3 <= length <= 9 and not far:
            self.out += struct.pack("<H", word | (length - 2))
        elif 4 <= length <= 129:
            self.out += struct.pack("<HB", word, (0x80 if far else 0) | (length - 2))
        elif length <= 0xFFFF:
            self.out += struct.pack("<HBH", word, 0x80 if far else 0, length)
        else:
            raise ValueError("match too long")
        self.advance()

    def finish(self):
        self.bit(1)
        self.advance()
        self.bit(1)
        self.out += b"\0\0\x01"
        struct.pack_into("<I", self.out, self.slot, self.word)
        return bytes(self.out)


MAX_DIST = 0x4000
MAX_CHAIN = 48


def compress(data):
    """Compresses one block (normally exactly 128 KiB) in the game's LZ
    format. Not the original compressor (its choices are not reproduced
    exactly), but any output decodes identically in the game."""
    n = len(data)
    w = _Writer()
    heads = {}  # 3-byte key -> list of positions (ascending)
    last2 = {}  # 2-byte key -> most recent position
    mv = bytes(data)

    def longest(p):
        best_len = 0
        best_dist = 0
        limit = min(0xFFFF, n - p)
        if limit < 2:
            return 0, 0
        if limit >= 3:
            chain = heads.get(mv[p:p + 3])
            if chain:
                steps = 0
                for q in reversed(chain):
                    dist = p - q
                    if dist > MAX_DIST or steps >= MAX_CHAIN:
                        break
                    steps += 1
                    if best_len >= 3 and mv[q + best_len] != mv[p + best_len]:
                        continue
                    k = 3
                    while k < limit and mv[q + k] == mv[p + k]:
                        k += 1
                    if k > best_len and (dist <= 0x2000 or k >= 4):
                        best_len, best_dist = k, dist
                        if k >= limit:
                            break
        if best_len < 2:
            q = last2.get(mv[p:p + 2])
            if q is not None and p - q <= 256:
                best_len, best_dist = 2, p - q
        return best_len, best_dist

    def insert(p):
        if p + 3 <= n:
            key = mv[p:p + 3]
            chain = heads.get(key)
            if chain is None:
                heads[key] = [p]
            else:
                chain.append(p)
                if len(chain) > 4 * MAX_CHAIN:
                    del chain[:2 * MAX_CHAIN]
        if p + 2 <= n:
            last2[mv[p:p + 2]] = p

    p = 0
    pending = None
    while p < n:
        if pending is not None:
            length, dist = pending
            pending = None
        else:
            length, dist = longest(p)
        if length >= 2 and p + 1 < n:
            insert(p)
            nl, nd = longest(p + 1)
            if nl > length + 1:
                w.literal(mv[p])
                p += 1
                pending = (nl, nd)
                continue
            w.match(dist, length)
            for k in range(1, length):
                insert(p + k)
            p += length
        elif length >= 2:
            w.match(dist, length)
            p += length
        else:
            insert(p)
            w.literal(mv[p])
            p += 1
    return w.finish()


def store_block(data):
    """(record fields, stored bytes) for one 128 KiB block of the stream:
    compressed when that saves space, as the original does."""
    if len(data) != BLOCK:
        raise ValueError("a block is 0x20000 bytes")
    packed = compress(data)
    stored = -(-len(packed) // SECTOR) * SECTOR
    if stored >= BLOCK:
        return (BLOCK, BLOCK, 0, 0), bytes(data)
    return (len(packed), stored, 0, 0), bytes(stored - len(packed)) + packed


class Archive:
    """Read access to an installed archive (the three files in `folder`)."""

    def __init__(self, folder):
        import os

        self.folder = folder
        with open(os.path.join(folder, FILELIST), "rb") as f:
            self.entries = parse_filelist(f.read())
        with open(os.path.join(folder, COMPRESS), "rb") as f:
            self.records = parse_compress(f.read())
        self.path = os.path.join(folder, GAMEDATA)
        self._file = None
        self._cache = {}
        self.by_name = {e.name.upper(): e for e in self.entries}

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def __del__(self):
        self.close()

    def close(self):
        if getattr(self, "_file", None):
            self._file.close()
            self._file = None

    def stored_block(self, index):
        """The block's bytes as stored in GAMEDATA.GTC (padding included)."""
        if self._file is None:
            self._file = open(self.path, "rb")
        r = self.records[index]
        self._file.seek(r.position)
        return self._file.read(min(r.stored, BLOCK))

    def block(self, index):
        if index not in self._cache:
            if len(self._cache) > 64:
                self._cache.clear()
            self._cache[index] = unpack_block(self.records[index], self.stored_block(index))
        return self._cache[index]

    def read_stream(self, offset, size):
        out = bytearray()
        while size > 0:
            b = self.block(offset // BLOCK)
            o = offset % BLOCK
            n = min(size, BLOCK - o)
            out += b[o:o + n]
            size -= n
            offset += n
        return bytes(out)

    def read(self, name):
        e = self.by_name[name.upper().replace("/", "\\")]
        return self.read_stream(e.offset, e.size)


def unpack_block(record, stored):
    if not record.compressed:
        return bytes(stored[:BLOCK])
    data = decompress(stored, record.stored - record.length)
    if len(data) != BLOCK:
        # Only the last block may be shorter; the game's buffer is 128 KiB anyway.
        pass
    return data
