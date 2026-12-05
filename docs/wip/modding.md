# Modding data toolkit: status

Roadmap step 2 (developer tools for modding), data side. User guide:
`docs/modding.md`. Started 2026-12-05 on branch
`worktree-agent-ad06537f883e3c8a1` (based on `work/thiscall-windows`
f08f92c5).

## Done

| Piece | Where | Verified |
| --- | --- | --- |
| Archive read/write, LZ compressor | `tools/modding/gtc.py` | every retail block decompresses to 0x20000 bytes; own compressor round-trips every retail block (slightly smaller output than the original) |
| Extract / pack | `tools/modding/archive.py`, `lr2mod.py extract/pack/verify` | extract + pack with `--reference` gives `FILELIST.INF`, `COMPRESS.INF`, `GAMEDATA.GTC` byte for byte (30 s); a full recompression without reference gives the identical uncompressed stream (25 s) |
| Strings | `tools/modding/strings.py` | all 9 languages: parse/build and text round trips exact |
| Cars | `tools/modding/cars.py` | all 46 `.CCD`: JSON round trip exact; brick types are lines of `UNIQUEBRICKS.TXT` (every chassis names its car) |
| Textures | `tools/modding/textures.py`, `pngio.py` | all 3507 `.MIP`/`.TGA`: parse/build exact, PNG round trip exact; regenerated mip chains identical for 3132 of 3467 multi-level files (the rest differ in a few pixels) |
| Models | `tools/modding/models.py` | all 1021 `.MD2` parse and rebuild byte for byte; OBJ/glTF/preview export (checked by eye on the brown pickup chassis and the Sandy Island fire station) |
| Worlds | `tools/modding/worlds.py`, `lr2mod.py world-to-json/json-to-world` | all 5 `.WRL` (13016 records, 61 classes): JSON round trip exact, no record left as raw bytes; in game: Sandy Bay start gantry raised 6 units, visible in a `/capture` shot, race runs |
| Sounds, music | `tools/modding/audio.py` (uses `tools/fork/music_to_wav.py`) | all 325 `.AIF`: AIFF -> samples -> AIFF exact; music: an unchanged decode re-encodes to the original bytes, own MS-ADPCM encoder about 25 dB SNR; in game: `HORIZONT.AIF` replaced by a 1 kHz tone (portable mixer build, `/moddir`, `LR2_AUDIO_CAPTURE`) plays the tone (correlation 0.99) |
| Model import | `tools/modding/modelimport.py`, `collisioncheck.py`, `lr2mod.py obj-to-model` | exported and re-imported retail models keep their triangles; generated collision trees checked with a port of the game's tree walk (no touching triangle missed); in game: a scaled road-works barrier with box or mesh collision is knocked away by the cars, with none they drive through |
| `/moddir DIR` | `io/files/forkmodfolder.cpp`, `winfile.cpp`, `filemanager.cpp` (all under `LR2_PLATFORM_LAYER`) | portable VC6 build: menu shows the modded string and texture, Sandy Bay race runs |
| `lr2mod.py play` | runs `quick_test.py` with a packed folder as working folder | matching build: modded menu (screenshot), Sandy Bay race 40 s |
| Tests | `tests/test_modding_archive.py`, `tests/test_modding_formats.py` | 21 tests, 10 s; `LR2_MODDING_FULL=1` adds the full byte-identical repack |

Matching build after the C++ change: `objcmp.py` 0 objects with different
code or data (4 with only `.bss` size noise, known); `compare.py` 2276
exact, 23 near; `portable_check.py` clean (clang-cl 572/575, the 3
DirectShow SDK-header units as before; avr32 0 game-code failures); full
parallel regression 29 of 29 passed (8.8 min); all 152 unit tests pass.

## Format findings (added to what `docs/data-formats.md` had)

- Files in the archive stream start on 2048-byte boundaries, in
  `FILELIST.INF` order. The gaps between files and the stream's tail hold
  the original packer's buffer garbage (mostly 0xc7), kept by `extract`
  in `_lr2archive.pad` so a repack is identical.
- `COMPRESS.INF`: the stored size is a multiple of 2048; the stored block is
  `stored - length` zero bytes, then the LZ data (field 04 is the LZ data's
  length). Stored (uncompressed) blocks have length = stored = 0x20000 and
  word 0c = 0. Words 0c and 10 (unread) look like packer statistics; new
  blocks get 0, 0.
- LZ stream: a new control word is read right after the step that used the
  previous word's 32nd bit (also after the last literal), and the block
  ends with a long match word 0000 and count byte 01. The original packer
  is a lazy matcher (takes a literal when the next position has a clearly
  longer match), nearest distance among equal lengths, never a 3-byte match
  beyond 0x2000. Not reproduced exactly (first difference after ~550
  tokens of block 5: it sometimes prefers a short near match to a longer far
  one); not needed, since unchanged blocks are copied.
- Strings: the `u32[N + 2]` "unknown" is the font's character table:
  lowest and highest character code, then N `{u16 char, u16 glyph}` pairs
  sorted by character (glyph = position in the table).
- Car brick type = index of the model line in `UNIQUEBRICKS.TXT` (comment
  and blank lines skipped). Unused brick slots hold stale bricks.
- Textures: mip level n+1 = level n shrunk 2 x 2 with each channel averaged
  and rounded down; 8-bit: the average of the four palette colours, then the
  nearest palette entry (squared RGBA distance, lowest index on ties).
- Models: index type 0 list, 1 strip, 2 fan, 3 line list, 4 line strip,
  5 points (`k_drawPacketPrimitiveTypes`); retail uses lists (5486
  primitives) and strips (7). Vertex attribute bits: 1 position, 2 normal,
  4/0x10 colour, 8 texture coordinates; the colour offset holds garbage when
  bit 4 is clear.

## Next

- Model import: glTF input, new materials and textures without a template,
  skinned models, shadow volumes (`SHA0`), vertex colours from the OBJ.
- New music in game: needs a copy of the CD's music folder and `CDpath`
  pointing at it (not tried).
- `/moddir` for the matching build would need a hook in `WinFile::Open`
  (retail code); left out to keep that build byte-identical.
- Reproducing the original LZ packer exactly (optional: only to rebuild a
  byte-identical archive without the original).
