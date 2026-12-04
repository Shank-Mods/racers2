"""Measure a capture of the software audio mixer and compare it with the music
files it should contain (docs/platform-layer.md, stage 4).

A portable build that uses the mixer (on Windows: tools/build.py --define
LR2_PORTABLE --define LR2_HOST_AUDIO_DSOUND=0) writes what it mixes to a
WAVE file when LR2_AUDIO_CAPTURE names one in the game's environment
(src/platform/host/hostaudionull.cpp).

    python tools/fork/audiocheck.py capture.wav ["<install>/game data/music/menu.1" ...]

Prints the level per second (RMS of left and right, in dBFS) and, for each
music file (MS-ADPCM WAVE, as the game's DigitalMusicController decodes it),
where its loudness envelope matches the capture best and how well
(Pearson correlation of 1024-frame RMS envelopes, both at 44100 Hz)."""
import math
import struct
import sys

ADAPT = [230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230]
COEF1 = [256, 512, 0, 192, 240, 460, 392]
COEF2 = [0, -256, 0, 64, 0, -208, -232]


def read_wav(path):
    data = open(path, "rb").read()
    assert data[:4] == b"RIFF" and data[8:12] == b"WAVE"
    pos = 12
    fmt = None
    pcm = None
    while pos + 8 <= len(data):
        tag, size = data[pos:pos + 4], struct.unpack_from("<I", data, pos + 4)[0]
        body = data[pos + 8:pos + 8 + size]
        if tag == b"fmt ":
            fmt = body
        elif tag == b"data":
            pcm = body
            break
        pos += 8 + size + (size & 1)
    return fmt, pcm


def decode_adpcm(fmt, data, seconds):
    tag, channels, rate, _, align, bits = struct.unpack_from("<HHIIHH", fmt, 0)
    assert tag == 2 and bits == 4
    spb = struct.unpack_from("<H", fmt, 18)[0]
    out = []
    limit = int(seconds * rate)
    for block_start in range(0, len(data) - align + 1, align):
        block = data[block_start:block_start + align]
        pred = list(block[0:channels])
        o = channels
        delta = list(struct.unpack_from("<%dh" % channels, block, o)); o += 2 * channels
        s1 = list(struct.unpack_from("<%dh" % channels, block, o)); o += 2 * channels
        s2 = list(struct.unpack_from("<%dh" % channels, block, o)); o += 2 * channels
        frames = [s2[:], s1[:]]
        nibbles = []
        for byte in block[o:]:
            nibbles.append(byte >> 4)
            nibbles.append(byte & 15)
        n = 0
        for _ in range(spb - 2):
            frame = []
            for c in range(channels):
                code = nibbles[n]; n += 1
                step = delta[c]
                value = ((s1[c] * COEF1[pred[c]] + s2[c] * COEF2[pred[c]]) >> 8) + (code - 16 if code & 8 else code) * step
                value = max(-32768, min(32767, value))
                delta[c] = max(16, (ADAPT[code] * step) >> 8)
                s2[c] = s1[c]
                s1[c] = value
                frame.append(value)
            frames.append(frame)
        out.extend(frames)
        if len(out) >= limit:
            break
    return rate, channels, out[:limit]


def envelope_from_frames(frames, rate, block=1024):
    """RMS of the mono mix per `block` frames at 44100 Hz."""
    step = rate / 44100.0
    env = []
    count = int(len(frames) / step)
    for start in range(0, count - block, block):
        acc = 0.0
        for i in range(start, start + block, 4):  # every 4th frame is enough
            f = frames[int(i * step)]
            v = sum(f) / len(f)
            acc += v * v
        env.append(math.sqrt(acc / (block / 4)))
    return env


def correlate(a, b):
    n = min(len(a), len(b))
    if n < 4:
        return 0.0
    a, b = a[:n], b[:n]
    ma, mb = sum(a) / n, sum(b) / n
    va = math.sqrt(sum((x - ma) ** 2 for x in a))
    vb = math.sqrt(sum((x - mb) ** 2 for x in b))
    if va == 0 or vb == 0:
        return 0.0
    return sum((x - ma) * (y - mb) for x, y in zip(a, b)) / (va * vb)


def main():
    fmt, pcm = read_wav(sys.argv[1])
    channels, rate = struct.unpack_from("<HI", fmt, 2)
    count = len(pcm) // 4
    samples = struct.unpack("<%dh" % (count * 2), pcm[:count * 4])
    frames = [(samples[2 * i], samples[2 * i + 1]) for i in range(count)]
    print("capture: %.1f s at %d Hz" % (count / rate, rate))
    line = []
    for second in range(count // rate):
        part = samples[second * rate * 2:(second + 1) * rate * 2]
        left = math.sqrt(sum(x * x for x in part[0::2]) / rate) or 1e-9
        right = math.sqrt(sum(x * x for x in part[1::2]) / rate) or 1e-9
        line.append("%3d:%4.0f/%4.0f" % (second, 20 * math.log10(left / 32768), 20 * math.log10(right / 32768)))
    for i in range(0, len(line), 6):
        print("  " + "  ".join(line[i:i + 6]))
    capture_env = envelope_from_frames(frames, rate)
    for path in sys.argv[2:]:
        mfmt, mdata = read_wav(path)
        mrate, mch, mframes = decode_adpcm(mfmt, mdata, 40)
        music_env = envelope_from_frames(mframes, mrate)
        window = music_env[:400]  # about 9 s from the start of the track
        best = (-2.0, 0)
        for lag in range(0, max(1, len(capture_env) - len(window))):
            c = correlate(window, capture_env[lag:lag + len(window)])
            if c > best[0]:
                best = (c, lag)
        print("%s: %d Hz %d ch; best envelope match r=%.3f at %.1f s of the capture" % (
            path, mrate, mch, best[0], best[1] * 1024 / 44100.0))


if __name__ == "__main__":
    main()
