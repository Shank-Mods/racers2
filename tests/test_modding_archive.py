"""The archive tools (tools/modding/gtc.py, archive.py)."""
import filecmp
import os
import random
import shutil
import struct
import tempfile
import unittest

from modding_common import game_archive, game_folder

import archive  # noqa: E402
import gtc  # noqa: E402


def sample_data():
    rnd = random.Random(2)
    words = [b"LEGO", b"Racers", b"\x00\x00\x00\x00", b"brick", bytes(range(40))]
    out = bytearray()
    while len(out) < 300000:
        out += rnd.choice(words) if rnd.random() < 0.7 else bytes([rnd.randrange(256)])
    return bytes(out)


def make_archive(folder, files):
    """A small archive laid out as the original: 2048-byte aligned files,
    0xc7 garbage between them."""
    entries = []
    stream = bytearray()
    for name, data in files:
        entries.append(gtc.Entry(name, len(stream), len(data)))
        stream += data
        stream += b"\xc7" * ((-len(stream)) % gtc.SECTOR)
    stream += b"\xc7" * ((-len(stream)) % gtc.BLOCK)
    records = []
    body = bytearray()
    for i in range(0, len(stream), gtc.BLOCK):
        (length, stored, a, b), data = gtc.store_block(stream[i:i + gtc.BLOCK])
        records.append(gtc.Record(len(body), length, stored, 3, 1))
        body += data
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, gtc.FILELIST), "wb") as f:
        f.write(gtc.build_filelist(entries))
    with open(os.path.join(folder, gtc.COMPRESS), "wb") as f:
        f.write(gtc.build_compress(records))
    with open(os.path.join(folder, gtc.GAMEDATA), "wb") as f:
        f.write(body)


class CompressionTest(unittest.TestCase):
    def roundtrip(self, block):
        (length, stored, _, _), data = gtc.store_block(block)
        self.assertEqual(len(data), min(stored, gtc.BLOCK))
        self.assertEqual(gtc.unpack_block(gtc.Record(0, length, stored, 0, 0), data), block)
        return length

    def test_patterns(self):
        self.roundtrip(bytes(gtc.BLOCK))
        self.roundtrip(sample_data()[:gtc.BLOCK])
        self.roundtrip((b"ab" * gtc.BLOCK)[:gtc.BLOCK])
        rnd = random.Random(5)
        noise = bytes(rnd.randrange(256) for _ in range(gtc.BLOCK))
        length = self.roundtrip(noise)
        self.assertEqual(length, gtc.BLOCK)  # stored as is

    def test_every_token_form(self):
        # Long runs (u16 counts), far matches (> 0x2000), short matches.
        rnd = random.Random(9)
        part = bytes(rnd.randrange(256) for _ in range(0x2800))
        block = (part + bytes(3000) + part[:500] + b"xyxyxyxyxy" + part + part[100:200])
        block = (block * 8)[:gtc.BLOCK]
        trace = []
        (length, stored, _, _), data = gtc.store_block(block)
        gtc.decompress(data, stored - length, trace)
        forms = {t[0] + (t[3] if t[0] == "M" else "") for t in trace}
        self.assertTrue({"L", "S", "Mw", "Mc", "Mx", "E"} <= forms, forms)
        self.assertEqual(gtc.unpack_block(gtc.Record(0, length, stored, 0, 0), data), block)


class SmallArchiveTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="lr2mod-")
        data = sample_data()
        self.files = [("GAME DATA\\A.TXT", b"hello"), ("GAME DATA\\SUB\\B.BIN", data[:200000]),
                      ("GAME DATA\\EMPTY", b""), ("GAME DATA\\C.BIN", data[1000:5000])]
        self.game = os.path.join(self.tmp, "game")
        make_archive(self.game, self.files)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def same(self, a, b):
        for name in (gtc.FILELIST, gtc.COMPRESS, gtc.GAMEDATA):
            if not filecmp.cmp(os.path.join(a, name), os.path.join(b, name), shallow=False):
                return False
        return True

    def test_identical_repack(self):
        folder = os.path.join(self.tmp, "x")
        archive.extract(self.game, folder, 2, log=lambda *a: None)
        out = os.path.join(self.tmp, "out")
        archive.pack(folder, out, self.game, jobs=2, log=lambda *a: None)
        self.assertTrue(self.same(self.game, out))
        # Without the reference everything is recompressed: other bytes,
        # same contents.
        out2 = os.path.join(self.tmp, "out2")
        archive.pack(folder, out2, None, jobs=2, log=lambda *a: None)
        arc = gtc.Archive(out2)
        for name, data in self.files:
            self.assertEqual(arc.read(name), data)

    def test_modified_files(self):
        folder = os.path.join(self.tmp, "x")
        archive.extract(self.game, folder, 2, log=lambda *a: None)
        with open(os.path.join(folder, "GAME DATA", "A.TXT"), "wb") as f:
            f.write(b"bye")  # fits in place
        with open(os.path.join(folder, "GAME DATA", "C.BIN"), "wb") as f:
            f.write(b"z" * 9000)  # grows: moves to the end
        with open(os.path.join(folder, "GAME DATA", "new.txt"), "wb") as f:
            f.write(b"a new file")
        out = os.path.join(self.tmp, "out")
        archive.pack(folder, out, self.game, jobs=2, log=lambda *a: None)
        arc = gtc.Archive(out)
        self.assertEqual(arc.read("GAME DATA\\A.TXT"), b"bye")
        self.assertEqual(arc.read("GAME DATA\\C.BIN"), b"z" * 9000)
        self.assertEqual(arc.read("game data\\NEW.TXT"), b"a new file")
        self.assertEqual(arc.read("GAME DATA\\SUB\\B.BIN"), self.files[1][1])
        self.assertEqual(arc.by_name["GAME DATA\\A.TXT"].offset, 0)
        for e in arc.entries:
            self.assertEqual(e.offset % gtc.SECTOR, 0)
        # Relayout packs the same contents back to back.
        out2 = os.path.join(self.tmp, "out2")
        archive.pack(folder, out2, self.game, relayout=True, jobs=2, log=lambda *a: None)
        arc2 = gtc.Archive(out2)
        for e in arc.entries:
            self.assertEqual(arc2.read(e.name), arc.read(e.name))


@unittest.skipUnless(game_folder(), "needs the installed game (reccmp-user.yml)")
class RetailArchiveTest(unittest.TestCase):
    def test_index_files_rebuild_identically(self):
        for name, parse, build in ((gtc.FILELIST, gtc.parse_filelist, gtc.build_filelist),
                                   (gtc.COMPRESS, gtc.parse_compress, gtc.build_compress)):
            with open(os.path.join(game_folder(), name), "rb") as f:
                data = f.read()
            self.assertEqual(build(parse(data)), data)

    def test_layout_facts(self):
        arc = game_archive()
        self.assertEqual(len(arc.entries), 5767)
        end = 0
        for e in arc.entries:
            self.assertEqual(e.offset % gtc.SECTOR, 0)
            self.assertGreaterEqual(e.offset, end)
            end = e.offset + e.size
        position = 0
        for r in arc.records:
            self.assertEqual(r.position, position)
            self.assertEqual(r.stored % gtc.SECTOR, 0)
            position += min(r.stored, gtc.BLOCK)

    def test_recompress_retail_blocks(self):
        arc = game_archive()
        for index in (0, 5, 700, len(arc.records) - 1):
            block = arc.block(index)
            self.assertEqual(len(block), gtc.BLOCK)
            (length, stored, _, _), data = gtc.store_block(block)
            self.assertEqual(gtc.unpack_block(gtc.Record(0, length, stored, 0, 0), data), block)

    @unittest.skipUnless(os.environ.get("LR2_MODDING_FULL"), "set LR2_MODDING_FULL=1 (30 s, 600 MB of disk)")
    def test_full_identical_repack(self):
        tmp = tempfile.mkdtemp(prefix="lr2mod-full-", dir=os.environ.get("LR2_WORK_DIR"))
        try:
            folder = os.path.join(tmp, "x")
            out = os.path.join(tmp, "out")
            archive.extract(game_folder(), folder, log=lambda *a: None)
            archive.pack(folder, out, game_folder(), log=lambda *a: None)
            for name in (gtc.FILELIST, gtc.COMPRESS, gtc.GAMEDATA):
                self.assertTrue(filecmp.cmp(os.path.join(game_folder(), name), os.path.join(out, name), shallow=False))
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
