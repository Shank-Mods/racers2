"""Sound effects (.AIF) and music (game data\\music\\<world>.<n>) to WAV and back.

Sound effects: AIFF (FORM/AIFF, COMM, SSND), big-endian 16-bit PCM, read by
ParseAiffAudioData. Every retail file (325) is mono, 16-bit, 11025, 22050
or 44100 Hz, COMM then SSND with offset and block size 0, so build_aiff()
writes them back byte for byte; new sounds may be stereo and any rate.

Music: RIFF WAVE, MS-ADPCM (4-bit, stereo, 22050 Hz, 1024-byte blocks of
1012 frames), on the CD (<CD>\\game data\\music, not in the archive).
Decoded as the game decodes it (tools/fork/music_to_wav.py, a port of
DecodeAdpcmBlock). encode_music() writes a new file in the template's
format (its fmt, fact and LIST chunks); an unchanged picture of the
template's decoded PCM gives the template's bytes back.
"""
import math
import os
import struct
import sys
import wave

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fork"))
import music_to_wav  # noqa: E402


# --- WAV ---------------------------------------------------------------------

def read_wav(path):
    """(channels, rate, interleaved int16 samples) of a 16-bit PCM WAV."""
    with wave.open(path, "rb") as w:
        if w.getsampwidth() != 2:
            raise ValueError("%s: only 16-bit PCM WAV files are supported" % path)
        frames = w.readframes(w.getnframes())
        return w.getnchannels(), w.getframerate(), list(struct.unpack("<%dh" % (len(frames) // 2), frames))


def write_wav(path, channels, rate, samples):
    with wave.open(path, "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(struct.pack("<%dh" % len(samples), *samples))


# --- AIFF --------------------------------------------------------------------

def _extended_to_float(raw):
    exponent, mantissa = struct.unpack(">HQ", raw)
    sign = -1 if exponent & 0x8000 else 1
    exponent &= 0x7FFF
    if exponent == 0 and mantissa == 0:
        return 0.0
    return sign * mantissa * 2.0 ** (exponent - 16383 - 63)


def _float_to_extended(value):
    if value <= 0:
        return bytes(10)
    exponent = int(math.floor(math.log2(value)))
    mantissa = int(round(value / 2.0 ** (exponent - 63)))
    if mantissa >= 1 << 64:
        mantissa >>= 1
        exponent += 1
    return struct.pack(">HQ", exponent + 16383, mantissa)


def parse_aiff(data):
    """(channels, rate, interleaved int16 samples, rate bytes)."""
    if data[:4] != b"FORM" or data[8:12] != b"AIFF":
        raise ValueError("not an AIFF file")
    pos = 12
    channels = frames = bits = None
    rate_raw = None
    samples = None
    while pos + 8 <= len(data):
        tag = data[pos:pos + 4]
        size = struct.unpack(">I", data[pos + 4:pos + 8])[0]
        body = data[pos + 8:pos + 8 + size]
        if tag == b"COMM":
            channels, frames, bits = struct.unpack(">hIh", body[:8])
            rate_raw = body[8:18]
        elif tag == b"SSND":
            offset = struct.unpack(">I", body[:4])[0]
            pcm = body[8 + offset:]
            if bits != 16:
                raise ValueError("only 16-bit AIFF is supported (this one: %s)" % bits)
            count = channels * frames
            samples = list(struct.unpack(">%dh" % count, pcm[:2 * count]))
        pos += 8 + size + (size & 1)
    if samples is None:
        raise ValueError("no COMM/SSND chunks")
    return channels, _extended_to_float(rate_raw), samples, rate_raw


def build_aiff(channels, rate, samples):
    frames = len(samples) // channels
    comm = struct.pack(">hIh", channels, frames, 16) + _float_to_extended(rate)
    ssnd = struct.pack(">II", 0, 0) + struct.pack(">%dh" % len(samples), *samples)
    body = b"AIFF" + b"COMM" + struct.pack(">I", len(comm)) + comm
    body += b"SSND" + struct.pack(">I", len(ssnd)) + ssnd + (b"\0" if len(ssnd) & 1 else b"")
    return b"FORM" + struct.pack(">I", len(body)) + body


def aiff_to_wav(data, path):
    channels, rate, samples, _ = parse_aiff(data)
    write_wav(path, channels, int(round(rate)), samples)


def wav_to_aiff(path):
    channels, rate, samples = read_wav(path)
    return build_aiff(channels, rate, samples)


# --- music (MS-ADPCM) --------------------------------------------------------

ADAPT = music_to_wav.ADAPTATION
C1 = music_to_wav.COEFFICIENT1
C2 = music_to_wav.COEFFICIENT2


def decode_music(data):
    """(channels, rate, interleaved samples) as the game plays one pass."""
    m = music_to_wav.MusicFile(data)
    return m.channels, m.sample_rate, music_to_wav.decode(m)


def _encode_channel(samples, start_delta):
    """Codes for one channel of one block (after its two raw samples), the
    predictor index and the starting delta, minimising squared error over a
    few starting deltas and all predictors (first 64 samples)."""
    best = None
    probe = samples[:66]
    for p in range(7):
        for delta in start_delta:
            err = _run(probe, p, delta, None)
            if best is None or err < best[0]:
                best = (err, p, delta)
    _, p, delta = best
    codes = []
    _run(samples, p, delta, codes)
    return p, delta, codes


def _run(samples, p, delta, codes):
    s2, s1 = samples[0], samples[1]
    c1, c2 = C1[p], C2[p]
    err = 0
    for x in samples[2:]:
        pred = (s1 * c1 + s2 * c2) >> 8
        diff = x - pred
        code = int(round(diff / delta)) if delta else 0
        if code > 7:
            code = 7
        elif code < -8:
            code = -8
        value = pred + code * delta
        if value > 32767:
            value = 32767
        elif value < -32768:
            value = -32768
        err += (x - value) * (x - value)
        nib = code & 15
        if codes is not None:
            codes.append(nib)
        delta = (ADAPT[nib] * delta) >> 8
        if delta < 16:
            delta = 16
        s2, s1 = s1, value
    return err


def _encode_block(args):
    frames, channels = args  # frames: list of per-channel sample lists
    chans = []
    for ch in range(channels):
        s = frames[ch]
        spread = max(16, abs(s[2] - s[1]) if len(s) > 2 else 16)
        chans.append(_encode_channel(s, (16, spread, spread * 2, 64, 256, 1024)))
    if channels == 2:
        head = struct.pack("<BBhhhhhh", chans[0][0], chans[1][0], chans[0][1], chans[1][1],
                           frames[0][1], frames[1][1], frames[0][0], frames[1][0])
    else:
        head = struct.pack("<Bhhh", chans[0][0], chans[0][1], frames[0][1], frames[0][0])
    interleaved = []
    n = len(chans[0][2])
    for i in range(n):
        for ch in range(channels):
            interleaved.append(chans[ch][2][i])
    if len(interleaved) & 1:
        interleaved.append(0)
    body = bytes((interleaved[i] << 4) | interleaved[i + 1] for i in range(0, len(interleaved), 2))
    return head + body


def _chunks(data):
    pos = 12
    out = []
    while pos + 8 <= len(data):
        tag = data[pos:pos + 4]
        size = struct.unpack("<I", data[pos + 4:pos + 8])[0]
        out.append((tag, data[pos + 8:pos + 8 + size]))
        pos += 8 + size + (size & 1)
    return out


def encode_music(channels, rate, samples, template, jobs=None):
    """A music file with these samples in the template's ADPCM format."""
    tch, trate, tsamples = decode_music(template)
    if (channels, rate, samples) == (tch, trate, tsamples):
        return template
    m = music_to_wav.MusicFile(template)
    if channels != m.channels:
        if channels == 1 and m.channels == 2:
            samples = [s for s in samples for _ in (0, 1)]
            channels = 2
        else:
            raise ValueError("the music needs %d channel(s)" % m.channels)
    per_block = m.samples_per_block
    frame_count = len(samples) // channels
    work = []
    for start in range(0, frame_count, per_block):
        n = min(per_block, frame_count - start)
        if n < 2:
            break
        work.append(([[samples[(start + i) * channels + ch] for i in range(n)] for ch in range(channels)], channels))
    if len(work) > 8:
        import multiprocessing

        with multiprocessing.Pool(jobs) as pool:
            encoded = pool.map(_encode_block, work, chunksize=16)
    else:
        encoded = [_encode_block(w) for w in work]
    data = b"".join(encoded)
    fmt = None
    out_chunks = []
    for tag, body in _chunks(template):
        if tag == b"fmt ":
            fmt = bytearray(body)
            struct.pack_into("<I", fmt, 4, rate)
            struct.pack_into("<I", fmt, 8, rate * m.block_align // per_block)
            out_chunks.append((tag, bytes(fmt)))
        elif tag == b"fact":
            out_chunks.append((tag, struct.pack("<I", sum(len(b[0][0]) for b in work))))
        elif tag == b"data":
            out_chunks.append((tag, data))
        else:
            out_chunks.append((tag, body))
    body = b"WAVE"
    for tag, chunk in out_chunks:
        body += tag + struct.pack("<I", len(chunk)) + chunk + (b"\0" if len(chunk) & 1 else b"")
    return b"RIFF" + struct.pack("<I", len(body)) + body
