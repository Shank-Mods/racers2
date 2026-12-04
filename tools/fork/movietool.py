"""The game's movie files: describe them, or decode them for the test backend.

    python tools/fork/movietool.py probe <file.mpg>...
    python tools/fork/movietool.py decode --out <folder> [--ffmpeg <ffmpeg.exe>]
                                   [--seconds N] <file.mpg>...

probe reads the headers itself (no decoder needed): the MPEG system stream
(pack and system headers), the video sequence header (size, picture rate,
bit rate, MPEG-1 or MPEG-2) and the first Layer I/II/III audio frame header
(rate, bit rate, mode). Files are only read.

decode writes, for the portable player's test backend (LR2_HOST_MOVIE_RAW,
src/platform/host/hostmovieraw.cpp), <name>.info, <name>.bgra and <name>.s16
into --out, using an ffmpeg that is already installed (it is not part of
the build; see docs/movie-port.md). Point the game at the folder with the
environment variable LR2_MOVIE_RAW_DIR. Movies are large decoded (512x384x4
bytes per picture: about 20 MB per second), hence --seconds.
"""
import argparse
import os
import pathlib
import subprocess
import sys

PICTURE_RATES = {1: (24000, 1001), 2: (24, 1), 3: (25, 1), 4: (30000, 1001), 5: (30, 1), 6: (50, 1),
                 7: (60000, 1001), 8: (60, 1)}
LAYER2_KBPS = [0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384]
AUDIO_RATES = {3: [44100, 48000, 32000], 2: [22050, 24000, 16000], 0: [11025, 12000, 8000]}
MODES = ["stereo", "joint stereo", "dual channel", "mono"]


def pes_payload(data, start):
    """Offset of the payload of the MPEG-1 PES packet whose start code is at start."""
    k = start + 6
    while data[k] == 0xff:  # stuffing
        k += 1
    if (data[k] & 0xc0) == 0x40:  # STD buffer size
        k += 2
    if (data[k] & 0xf0) == 0x20:  # PTS
        k += 5
    elif (data[k] & 0xf0) == 0x30:  # PTS and DTS
        k += 10
    elif data[k] == 0x0f:
        k += 1
    return k


def probe(path, head=4 * 1024 * 1024):
    with open(path, "rb") as f:
        data = f.read(head)
    info = {"file": os.path.basename(path), "bytes": os.path.getsize(path)}
    pack = data.find(b"\x00\x00\x01\xba")
    if pack >= 0:
        b = data[pack + 4]
        info["system"] = "MPEG-1" if (b >> 4) == 2 else ("MPEG-2" if (b >> 6) == 1 else "unknown")
    seq = data.find(b"\x00\x00\x01\xb3")
    if seq >= 0:
        info["width"] = (data[seq + 4] << 4) | (data[seq + 5] >> 4)
        info["height"] = ((data[seq + 5] & 15) << 8) | data[seq + 6]
        info["picture_rate"] = PICTURE_RATES.get(data[seq + 7] & 15)
        info["video_bps"] = ((data[seq + 8] << 10) | (data[seq + 9] << 2) | (data[seq + 10] >> 6)) * 400
        ext = data.find(b"\x00\x00\x01\xb5", seq, seq + 256)
        info["video"] = "MPEG-2" if ext >= 0 else "MPEG-1"
    audio = data.find(b"\x00\x00\x01\xc0")
    if audio >= 0:
        k = pes_payload(data, audio)
        while k + 4 < len(data) and not (data[k] == 0xff and (data[k + 1] & 0xe0) == 0xe0):
            k += 1
        h = data[k:k + 4]
        version = (h[1] >> 3) & 3
        layer = 4 - ((h[1] >> 1) & 3)
        info["audio"] = "MPEG-%s Layer %s" % ({3: "1", 2: "2", 0: "2.5"}.get(version, "?"), "I" * layer)
        info["audio_rate"] = AUDIO_RATES.get(version, [0, 0, 0, 0])[(h[2] >> 2) & 3]
        if layer == 2 and version == 3:
            info["audio_kbps"] = LAYER2_KBPS[h[2] >> 4]
        info["audio_mode"] = MODES[h[3] >> 6]
    streams = set()
    p = 0
    while True:
        p = data.find(b"\x00\x00\x01", p)
        if p < 0 or p + 3 >= len(data):
            break
        if data[p + 3] >= 0xbd:
            streams.add("0x%02x" % data[p + 3])
        p += 3
    info["streams"] = sorted(streams)
    return info


def decode(path, out, ffmpeg, seconds):
    info = probe(path)
    name = pathlib.Path(path).stem
    out = pathlib.Path(out)
    out.mkdir(parents=True, exist_ok=True)
    num, den = info["picture_rate"]
    channels = 1 if info.get("audio_mode") == "mono" else 2
    rate = info.get("audio_rate", 0)
    limit = ["-t", str(seconds)] if seconds else []
    subprocess.run([ffmpeg, "-v", "error", "-y", "-i", path] + limit
                   + ["-an", "-f", "rawvideo", "-pix_fmt", "bgra", str(out / (name + ".bgra"))], check=True)
    if rate:
        subprocess.run([ffmpeg, "-v", "error", "-y", "-i", path] + limit
                       + ["-vn", "-f", "s16le", "-acodec", "pcm_s16le", "-ar", str(rate), "-ac", str(channels),
                          str(out / (name + ".s16"))], check=True)
    (out / (name + ".info")).write_text("%d %d %d %d %d\n" % (
        info["width"], info["height"], num * 1000 // den, rate, channels if rate else 0))
    return out / (name + ".info")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("probe")
    p.add_argument("files", nargs="+")
    d = sub.add_parser("decode")
    d.add_argument("--out", required=True)
    d.add_argument("--ffmpeg", default="ffmpeg")
    d.add_argument("--seconds", type=float, default=0)
    d.add_argument("files", nargs="+")
    args = parser.parse_args()
    for f in args.files:
        if args.command == "probe":
            print(probe(f))
        else:
            print("wrote", decode(f, args.out, args.ffmpeg, args.seconds))
    return 0


if __name__ == "__main__":
    sys.exit(main())
