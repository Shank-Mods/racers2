"""Convert the game's music files ("game data\\music\\<world>.<n>") to PCM WAV.

    python tools/fork/music_to_wav.py <music file> <output.wav> [more pairs...]
    python tools/fork/music_to_wav.py --info <music file> [...]
    python tools/fork/music_to_wav.py --crosscheck <music file> [blocks]

--crosscheck builds tools/fork/music_decoder_harness.cpp with the rebuild's
audiomusiccontroller.cpp (VC6 toolchain of the main checkout, output in
build/workers/music-harness) and compares its samples with this port's
(the first `blocks` ADPCM blocks, or the whole file).

The music files are RIFF/WAVE MS-ADPCM (4-bit, stereo, 22050 Hz, 1024-byte
blocks of 1012 frames). This is a line-by-line port of the rebuild's decoder,
not a generic ADPCM decoder:

- DigitalMusicController::OpenWaveFile (0x004f14e0) for the chunk walk and
  the block arithmetic (m_blockHeaderBytes, m_samplesPerBlockTwice,
  m_dataBlockCount, m_decodedSampleLimit);
- DecodeAdpcmBlock (0x004f1d70) for one block, decoded in place in the PCM
  buffer;
- CopyDecodedSamples (0x004f1fa0) with looping off: the blocks' PCM buffers
  are played back to back, already interleaved, until m_decodedSampleLimit;
- RestoreDigitalMusicOutput (0x004f1c00) for the output format: 16-bit PCM
  with the file's channel count and sample rate.

The game loops the track (OpenWaveFile is given loop = 1 by
StartDigitalMusicTrack, 0x004ef3b0) by restarting at the data chunk; there
are no loop points or markers, so one pass is the whole track. The files
carry no other chunks the game reads (only `fmt `, `fact`, `data`, `LIST`).

Quirks kept from the C++: unknown chunks are not skipped (only their tag is
consumed), an odd ADPCM data size is rounded up, the step read from the block
header is sign-extended a second time, the adaptation and the prediction use
the built-in coefficient tables (not the file's), and all arithmetic wraps
like 32-bit C. The block arithmetic assumes stereo (samples per block x 2);
mono files would overrun the C++ buffers, and this port reproduces the same
sample counts without the overrun. Every file on the disc is stereo.
"""
import struct
import sys
import wave

ADAPTATION = (230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230)
COEFFICIENT1 = (256, 512, 0, 192, 240, 460, 392)
COEFFICIENT2 = (0, -256, 0, 64, 0, -208, -232)


def s32(value):
    value &= 0xFFFFFFFF
    return value - 0x100000000 if value & 0x80000000 else value


def u32(value):
    return value & 0xFFFFFFFF


class MusicFile:
    """The fields OpenWaveFile fills, read from a byte string."""

    def __init__(self, data):
        self.data = data
        self.position = 0  # m_filePosition
        # m_waveFormat .. m_coefficients (0x34 bytes), cleared before the read.
        self.format = bytes(0x34)
        self.format_extension = b""
        self.fact_sample_count = 0
        self.data_offset = 0
        self.data_bytes = 0
        self._open()

    # ReadFileBytes (0x004f2070): all or nothing.
    def read(self, count):
        chunk = self.data[self.position : self.position + count]
        if len(chunk) != count:
            self.position = min(self.position + count, len(self.data))
            return None
        self.position += count
        return chunk

    def read_u32(self):
        chunk = self.read(4)
        return None if chunk is None else struct.unpack("<I", chunk)[0]

    def _open(self):
        if self.read(4) != b"RIFF":
            raise ValueError("not a RIFF file")
        self.read(4)
        if self.read(4) != b"WAVE":
            raise ValueError("not a WAVE file")
        found = 0
        tag = self.read(4)
        while tag is not None:
            if tag == b"fmt ":
                size = self.read_u32()
                if size > 0xE:
                    if size < 0x34:
                        self.format = self.read(size) + bytes(0x34 - size)
                        extension = 0
                    else:
                        self.format = self.read(0x34)
                        extension = size - 0x34
                    if s32(extension) > 0:
                        self.format_extension = self.read(extension)
                    if self.bits_per_sample != 4 or not 1 <= self.channels <= 2:
                        raise ValueError("only 4-bit mono or stereo ADPCM is supported")
                    # m_coefficientCount is clamped to 7; the decoder never reads it.
                elif size == 0xE:
                    self.format = self.read(0xE) + bytes(0x34 - 0xE)
                else:
                    self.position += size
                found |= 1
            elif tag == b"data":
                self.data_bytes = self.read_u32()
                if self.format_tag == 2 and s32(self.data_bytes) % 2 != 0:
                    self.data_bytes = u32(self.data_bytes + 1)
                self.data_offset = self.position
                found |= 2
                if found == 3:
                    break
                self.position += self.data_bytes
            elif tag == b"fact":
                size = self.read_u32()
                if size == 4:
                    self.fact_sample_count = self.read_u32()
                else:
                    self.position += size
            # Retail does not skip the body of other chunks.
            if found == 3:
                break
            tag = self.read(4)
        if found != 3:
            raise ValueError("no `fmt ` and `data` chunks")

        block_align = self.block_align
        samples_per_block = self.samples_per_block
        self.block_header_bytes = u32(block_align - samples_per_block)  # m_blockHeaderBytes
        self.samples_per_block_twice = u32(samples_per_block * 2)  # m_samplesPerBlockTwice
        data_bytes = s32(self.data_bytes)
        # C division and remainder truncate toward zero; data_bytes is positive here.
        self.data_block_count = data_bytes // block_align
        if data_bytes % block_align != 0:
            self.data_block_count += 1
        self.decoded_sample_limit = u32(
            (data_bytes - self.data_block_count * s32(self.block_header_bytes)) * 2
        )  # m_decodedSampleLimit: interleaved 16-bit samples in one pass

    def _word(self, offset):
        return struct.unpack_from("<H", self.format, offset)[0]

    format_tag = property(lambda self: self._word(0))
    channels = property(lambda self: self._word(2))
    sample_rate = property(lambda self: struct.unpack_from("<I", self.format, 4)[0])
    block_align = property(lambda self: self._word(12))
    bits_per_sample = property(lambda self: self._word(14))
    samples_per_block = property(lambda self: self._word(18))


def decode_block(block, channels, sample_count):
    """DecodeAdpcmBlock after the read: one block's bytes -> interleaved PCM.

    `block` holds the block's bytes (blockBytes of them); `sample_count` is the
    number of interleaved samples the C++ decodes from it.
    """
    channel_mask = channels - 1
    two_frames_back = 2 * channels
    pcm = [0] * max(sample_count, 4)
    if channels == 1:
        predictor = [block[0], 0]
        delta = [struct.unpack_from("<h", block, 1)[0], 0]
        pcm[1] = struct.unpack_from("<h", block, 3)[0]  # newer sample
        pcm[0] = struct.unpack_from("<h", block, 5)[0]  # older sample
        header_bytes = 7
    else:
        predictor = [block[0], block[1]]
        delta = [struct.unpack_from("<h", block, 2)[0], struct.unpack_from("<h", block, 4)[0]]
        pcm[2] = struct.unpack_from("<h", block, 6)[0]
        pcm[3] = struct.unpack_from("<h", block, 8)[0]
        pcm[0] = struct.unpack_from("<h", block, 10)[0]
        pcm[1] = struct.unpack_from("<h", block, 12)[0]
        header_bytes = 14
    # Retail sign-extends the already signed steps a second time.
    for channel in (0, 1):
        if delta[channel] & 0x8000:
            delta[channel] -= 0x10000

    # Each byte becomes two 16-bit codes, high nibble first.
    index = channels * 2
    for value in block[header_bytes:]:
        if index + 1 >= len(pcm):
            pcm.extend([0] * (index + 2 - len(pcm)))
        pcm[index] = value >> 4
        pcm[index + 1] = value & 0x0F
        index += 2

    for i in range(channels * 2, sample_count):
        channel = i & channel_mask
        code = pcm[i]
        step = delta[channel]
        adapted = s32(ADAPTATION[code] * step) >> 8
        delta[channel] = 16 if adapted < 16 else adapted
        if code & 8:
            code -= 16
        p = predictor[channel]
        value = s32(
            (s32(pcm[i - two_frames_back] * COEFFICIENT2[p] + pcm[i - channels] * COEFFICIENT1[p]) >> 8)
            + s32(step * code)
        )
        if value > 32767:
            value = 32767
        elif value < -32768:
            value = -32768
        pcm[i] = value
    return pcm[:sample_count]


def decode(music):
    """CopyDecodedSamples with looping off: one pass, interleaved samples."""
    out = []
    position = 0  # m_fileSamplePosition
    file_position = music.data_offset
    block_buffer = bytearray(music.block_align)  # m_adpcmBlock keeps stale bytes
    while position < music.decoded_sample_limit:
        sample_count = s32(music.samples_per_block_twice)
        remaining = s32(music.decoded_sample_limit - position)
        if sample_count >= remaining:
            sample_count = remaining
        block_bytes = int(sample_count / music.channels) + s32(music.block_header_bytes)
        chunk = music.data[file_position : file_position + block_bytes]
        file_position += block_bytes
        if len(block_buffer) < block_bytes:
            block_buffer.extend(bytes(block_bytes - len(block_buffer)))
        block_buffer[: len(chunk)] = chunk
        out.extend(decode_block(bytes(block_buffer[:block_bytes]), music.channels, sample_count))
        position += sample_count
    return out


def write_wav(path, music, samples):
    with wave.open(path, "wb") as w:
        w.setnchannels(music.channels)
        w.setsampwidth(2)
        w.setframerate(music.sample_rate)
        w.writeframes(struct.pack("<%dh" % len(samples), *samples))


def describe(path, music):
    frames = music.decoded_sample_limit // music.channels
    print(
        "%s: format %d, %d ch, %d Hz, block %d (%d frames), data %d bytes, %d blocks, "
        "fact %d, %d frames = %.3f s"
        % (
            path,
            music.format_tag,
            music.channels,
            music.sample_rate,
            music.block_align,
            music.samples_per_block,
            music.data_bytes,
            music.data_block_count,
            music.fact_sample_count,
            frames,
            frames / float(music.sample_rate),
        )
    )


def build_harness(root, out_dir):
    """Compile the rebuild's controller with music_decoder_harness.cpp (VC6)."""
    import json
    import os
    import subprocess

    main_checkout = r"C:\Users\lab2\Documents\Claude\LR2 Decomp\racers2"
    toolchain = os.path.join(main_checkout, ".tools", "msvc6-sp5")
    with open(os.path.join(main_checkout, "build", "msvc", "incremental-flags.txt"), encoding="utf-8") as f:
        flags = [line.strip() for line in f if line.strip().startswith("/")]
    flags = [fl.replace(main_checkout, root) if fl.startswith("/I") else fl for fl in flags if not fl.startswith("/Fo")]
    config_path = os.path.join(main_checkout, "build", "config", "directx8", "directx8-config.json")
    with open(config_path, encoding="utf-8") as f:
        config = json.load(f)
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join(
        [os.path.join(toolchain, "VC98", "Bin"), os.path.join(toolchain, "Common", "MSDev98", "Bin"), env["PATH"]]
    )
    env["INCLUDE"] = ";".join(config["include_dirs"] + [os.path.join(toolchain, "VC98", "Include")])
    env["LIB"] = os.path.join(toolchain, "VC98", "Lib")
    for name in ("CL", "_CL_"):
        env.pop(name, None)
    os.makedirs(out_dir, exist_ok=True)
    sources = [
        os.path.join(root, "LEGO Racers 2", "src", "audio", "music", "audiomusiccontroller.cpp"),
        os.path.join(root, "tools", "fork", "music_decoder_harness.cpp"),
    ]
    bin_dir = os.path.join(toolchain, "VC98", "Bin")
    subprocess.run([os.path.join(bin_dir, "cl.exe")] + flags + ["/Fo" + out_dir + "\\"] + sources, env=env, check=True)
    objects = [os.path.join(out_dir, os.path.splitext(os.path.basename(s))[0] + ".obj") for s in sources]
    exe = os.path.join(out_dir, "music_decoder_harness.exe")
    subprocess.run(
        [os.path.join(bin_dir, "link.exe"), "/nologo", "/subsystem:console", "/out:" + exe]
        + objects
        + ["kernel32.lib", "user32.lib"],
        env=env,
        check=True,
    )
    return exe


def crosscheck(path, blocks):
    """Decode the first `blocks` blocks (0: all) with this port and with the C++."""
    import os
    import subprocess
    import tempfile

    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    exe = build_harness(root, os.path.join(root, "build", "workers", "music-harness"))
    music = MusicFile(open(path, "rb").read())
    samples = decode(music)
    count = len(samples) if blocks <= 0 else min(len(samples), blocks * music.samples_per_block_twice)
    raw = os.path.join(tempfile.mkdtemp(prefix="lr2-music-"), "cpp.raw")
    subprocess.run([exe, path, raw, str(count)], check=True)
    with open(raw, "rb") as f:
        expected = list(struct.unpack("<%dh" % count, f.read()))
    mismatches = [i for i in range(count) if expected[i] != samples[i]]
    print("%s: %d samples compared, %d differ" % (path, count, len(mismatches)))
    if mismatches:
        i = mismatches[0]
        print("first difference at sample %d: C++ %d, Python %d" % (i, expected[i], samples[i]))
    return 1 if mismatches else 0


def main(argv):
    if argv[:1] == ["--crosscheck"]:
        return crosscheck(argv[1], int(argv[2]) if len(argv) > 2 else 0)
    if argv[:1] == ["--info"]:
        for path in argv[1:]:
            describe(path, MusicFile(open(path, "rb").read()))
        return 0
    if not argv or len(argv) % 2:
        print(__doc__)
        return 2
    for source, target in zip(argv[0::2], argv[1::2]):
        music = MusicFile(open(source, "rb").read())
        describe(source, music)
        write_wav(target, music, decode(music))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
