import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools", "fork"))

import music_to_wav  # noqa: E402

# Stereo block header: predictors L=0 (256, 0) and R=1 (512, -256), steps
# L=16 and R=100, newer samples 1000/-200, older samples 900/-100, then two
# bytes of codes 7, 15 (-1), 8 (-8), 10 (-6) for L, R, L, R.
BLOCK = struct.pack("<BBhhhhhh", 0, 1, 16, 100, 1000, -200, 900, -100) + bytes([0x7F, 0x8A])

# Worked by hand from DecodeAdpcmBlock (0x004f1d70):
#   out[0..3] = older L, older R, newer L, newer R
#   i=4 L: (0*900 + 256*1000)>>8 = 1000, + 16*7 = 1112; step -> 614*16>>8 = 38
#   i=5 R: (-256*-100 + 512*-200)>>8 = -300, + 100*-1 = -400; step -> 230*100>>8 = 89
#   i=6 L: (256*1112)>>8 = 1112, + 38*-8 = 808
#   i=7 R: (-256*-200 + 512*-400)>>8 = -600, + 89*-6 = -1134
EXPECTED = [900, -100, 1000, -200, 1112, -400, 808, -1134]


def music_file(data, extra_chunks=b""):
    fmt = struct.pack("<HHIIHHHHH", 2, 2, 22050, 22311, 1024, 4, 32, 1012, 7)
    fmt += struct.pack("<14h", 256, 0, 512, -256, 0, 0, 192, 64, 240, 0, 460, -208, 392, -232)
    body = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt
    body += b"fact" + struct.pack("<I", 4) + struct.pack("<I", 0)
    body += extra_chunks + b"data" + struct.pack("<I", len(data)) + data
    return b"RIFF" + struct.pack("<I", len(body)) + body


class MusicToWavTest(unittest.TestCase):
    def test_block_by_hand(self):
        self.assertEqual(music_to_wav.decode_block(BLOCK, 2, 8), EXPECTED)

    def test_clamp(self):
        # Predictor 1 doubles the slope: 2*32000 - 32000 = 32000, + 1000*7 clips.
        block = struct.pack("<BBhhhhhh", 1, 1, 1000, 1000, 32000, -32000, 32000, -32000) + bytes([0x77])
        self.assertEqual(music_to_wav.decode_block(block, 2, 6), [32000, -32000, 32000, -32000, 32767, -25000])

    def test_header_arithmetic(self):
        # One full block and a 168-byte tail, as at the end of ARCTIC.5.
        music = music_to_wav.MusicFile(music_file(bytes(1024 + 168)))
        self.assertEqual((music.channels, music.sample_rate, music.block_align), (2, 22050, 1024))
        self.assertEqual(music.block_header_bytes, 12)  # 1024 - 1012
        self.assertEqual(music.samples_per_block_twice, 2024)
        self.assertEqual(music.data_block_count, 2)
        self.assertEqual(music.decoded_sample_limit, (1192 - 2 * 12) * 2)

    def test_decode_file(self):
        music = music_to_wav.MusicFile(music_file(BLOCK))
        self.assertEqual(music.decoded_sample_limit, 8)
        self.assertEqual(music_to_wav.decode(music), EXPECTED)

    def test_unknown_chunk_body_is_not_skipped(self):
        # OpenWaveFile consumes only the tag of an unknown chunk, so its size
        # field is read as the next tag; a "data" tag in the body is found.
        extra = b"junk" + b"data" + struct.pack("<I", len(BLOCK)) + BLOCK
        music = music_to_wav.MusicFile(music_file(bytes(4), extra))
        self.assertEqual(music_to_wav.decode(music), EXPECTED)


if __name__ == "__main__":
    unittest.main()
