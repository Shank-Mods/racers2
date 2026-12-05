# The game's data files

Written 2026-12-03 for the big-endian port (the Wii; `docs/platform-layer.md`
stage 8), useful for modders too. It lists every file the game reads, the
code that reads it, and each format's layout as far as the loaders reveal it.
Status of the big-endian work: `docs/wip/platform-layer.md`.

Paths are relative to `LEGO Racers 2/src` or `LEGO Racers 2/include`.
Offsets are hexadecimal bytes. Types: `u8/s8`, `u16/s16`, `u32/s32` (integers),
`f32` (IEEE single), `char[n]` (bytes, usually a NUL-terminated name).
"Checked" means the statement was confirmed on the retail files (2026-12-03).

## Byte order in one paragraph

Every binary file is **little-endian**, except the sound effects (AIFF, which
is big-endian and parsed byte by byte). The loaders do not parse fields one by
one: they read a whole file or a whole record into memory and use it as a C
structure. A big-endian build must therefore convert each record once, right
after it is read, according to its layout (and convert a copy back before
writing a file the game saves). The switch is `LR2_BIG_ENDIAN` / `LR2_SWAP_ON_LOAD`
(`util/portable.h`), the helpers are in `util/byteorder.h`, and the layouts of
the converted formats are in `io/files/filebyteorder.h` (records, saves,
strings) and `io/files/assetbyteorder.h` (assets). Byte data (names,
paths, 8-bit pixels, colour bytes, voxel bytes, 2-bit visibility codes) is
never swapped.

## Overview

| Format | Files | Loader | How it is read | Big-endian |
| --- | --- | --- | --- | --- |
| Archive index | `FILELIST.INF`, `COMPRESS.INF` | `io/files/filemanager.cpp`: `FileManager::Initialize`, `GtcBlockCache::GtcBlockCache` | whole file into an array of records | **converted** |
| Archive data | `GAMEDATA.GTC` | `GtcBlockCache::LoadBlock`, `ReadCompressedData`, `io/compression/gtccompression.cpp` `DecompressGtcBlock` | bytes; the decompressor reads its words byte by byte | nothing to do |
| Display config | `<user>\Saved Games\LR2.cfg` | `core/application/application.cpp`: `Application::LoadDisplayConfig` / `SaveDisplayConfig` | one 0x10 record, read and written | **converted** |
| Saved game | `<user>\Saved Games\GameSave` | `frontend/secondary/secondarymanagerlifecycle.cpp`: `SecondaryManager::LoadSavedGame`, `ValidateSavedGame`, `PrepareSavedGame`, `UpdateSpecialMode` (write) | one 0x9df0 record, read and written; byte checksums | **converted** |
| Built cars | `Game Data\Car Builder\...\*.ccd`, `saved.ccd` | `game/session/gamecontrollerplayers.cpp` `LoadDefaultPlayerCar`; `frontend/preview/secondarycarselector.cpp` `StoreSecondaryBuiltCar` (write) | one 0x2f4 record | **converted** |
| Language strings | `Game Data\Text\Lego Strings.<dan,dut,bri,ame,fre,ger,ita,spa,swe>` | `io/localization/localizedstringloading.cpp`: `LocalizedStringTable::Load`, `SelectLanguage`; raw copies held by `SecondaryManager::LoadLocalizedMenuResources` | whole file, cast, offsets relocated in place | **converted** |
| Models | `*.MD2` (the game's own chunked format, not Quake's) | `render/models/modelresourceloading.cpp` `LoadModelResource`, `render/models/modelresourceparser.cpp` `ReadModelResourceGeometry`, `modelshadow.cpp`, `modelskin.cpp`, `physics/collision/collisionresource.cpp` | fields, raw structures, raw vertex/index blobs, an in-place relocated collision blob | **converted** |
| Skeletons | `*.BSB` | `scene/objects/foyertemplateinstance.cpp` `FoyerTemplateInstance::Initialize`, `scene/animation/foyeranimationcontroller.cpp` `LoadTracks`, `scene/animation/foyerskeleton.cpp` | whole file, read at offsets | **converted** |
| Animations | `*.BSA` | `scene/animation/foyeranimationmaster.cpp` `FoyerAnimationMasterCache::Retain`, `foyeranimationplayer.cpp` `FoyerAnimationPlayer::Update` | header + raw body read every frame | **converted** |
| Textures | `*.MIP`, `*.tga` (and `.BIF`/`.IFL` text lists) | `render/bitmap/bitmapimage.cpp` `BitmapImage::LoadTga`; `render/resources/renderertexturecallbacks.cpp`, `renderertextureloading.cpp` | header bytes, then raw pixels | **converted** (and the little-endian-only pixel code, the TGA writer) |
| Worlds | `Game Data\Saved Worlds\<sandy,arctic,dino,mars,carcraze>.wrl` | `game/world/legoworld.cpp` `InitializeLegoWorld`; per class `GameObjectFactoryRegistry::ConstructByClassName` | whole file; each record body is a class's template structure, kept and re-read by the objects | **converted** (all 61 classes) |
| Terrain | `<terrain dir>\TerrData.tdf` | `scene/terrain/terrainobject.cpp` `TerrainObject::ReadTerrainData`, `CreateMip4Accels` | header field by field, then raw blocks with pointer fix-ups | **converted** (load and save) |
| Terrain heights | `<terrain dir>\ModData.hmd` | `TerrainObject::ApplyOffsetHeights` (editor: `terraineditor.cpp` writes) | raw `s16` array | **converted** (load and the editor's save) |
| Occlusion | `<terrain dir>\Occlusion Data` | `scene/terrain/terrainocclusion.cpp` `TerrainOcclusion::Load` | 3 fields, then raw blocks | **converted** (load and save) |
| Brick collision | `*.BCD` next to each brick model | `frontend/secondary/secondarymanagerlifecycle.cpp` `LoadSecondaryCarCollisionStore`; read in `secondarycarselector.cpp` | whole file, bytes | nothing to do |
| Sound effects | `*.aif` (the code names them `.vag`; `audio/sources/audiochannelcache.cpp` rewrites the extension) | `audio/output/audioformat.cpp` `ParseAiffAudioData` | byte by byte; AIFF is big-endian | skip the PC's PCM swap (`ConvertBigEndianPcm`) on big-endian |
| Music | `<CD>game data\music\<world>.<n>` (RIFF WAVE, MS-ADPCM) | `audio/music/audiomusiccontroller.cpp` `DigitalMusicController::OpenWaveFile`, `DecodeAdpcmBlock` | Win32 reads into `u32` tags and a `WAVEFORMATEX` | to do with the audio stage (stage 4) |
| Commentary | Ogg Vorbis | `audio/streaming/audiocommentary*.cpp` (libogg/libvorbis) | endian-safe libraries; apparently never started | nothing to do |
| Movies | `Game Data\Movies\*.mpg` | DirectShow (`video/moviedirectshow.cpp`) | not parsed by the game | the port's own decoder (stage 6) |
| Input recording | `ControlData.dat` (`/savecontroldata`, `/loadcontroldata`) | `input/controller/inputcontrollermanager.cpp` `SaveControlData` / `LoadControlData` | `u32` header, raw blocks | ready patch (the file is in `input/`, owned by another branch) |
| Text files | HUD positions, body-part lists, unique bricks, scene scripts, `.IFL`, `.BIF` | tokenizers (`io/text/token.cpp` and others) | text | nothing to do |

Written by the game at run time: `GameSave`, `LR2.cfg`, `saved.ccd`, `.MIP`
sidecars and `_NM.TGA` normal maps (texture pipeline, when missing),
`ModData.hmd` (editor), `Occlusion Data` (fork's `/generateocclusion`),
`ControlData.dat`, screenshots (BMP). The big-endian build keeps the first
three little-endian; the texture writers would need the same treatment or
should be disabled on the console (the archive ships the `.MIP` files).

## Archive: GAMEDATA.GTC, FILELIST.INF, COMPRESS.INF

`FileManager` (storage mode 3) serves every game file from the archive.

**FILELIST.INF**: an array of 0x88-byte entries, no header (5767 entries in
retail, checked):

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `char[0x80]` | path, e.g. `GAME DATA\TEXT\LEGO STRINGS.BRI`, NUL-padded; upper-cased at load |
| 80 | `u32` | offset in the uncompressed archive stream |
| 84 | `u32` | size in bytes |

Lookup compares the whole 128-byte upper-cased name (word by word; this is
byte-order neutral).

**COMPRESS.INF**: an array of 0x14-byte records, one per 128 KiB (0x20000)
block of the uncompressed stream:

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `u32` | block's position in `GAMEDATA.GTC` |
| 04 | `u32` | where the compressed data starts, counted back from the end of the 0x20040-byte work buffer |
| 08 | `u32` | stored size; 0x20000 or more means the block is stored uncompressed |
| 0c, 10 | `u32` | unknown, unused (packer statistics?; 0c is 0 for stored blocks) |

**GAMEDATA.GTC**: the blocks. A compressed block is an LZ stream:
32-bit control words (bit 0 first) select a literal byte or a match; a match
is either one byte (distance - 256, copy 2 to 5 bytes) or a 16-bit word
(`distance - 0x2000` in the high 13 bits, count in the low 3, extended by
following bytes); count byte 1 ends the block. `DecompressGtcBlock` reads all
of it byte by byte. `tools/fork/gtc_extract.py` is a Python version.

Layout details (checked 2026-12-05, `tools/modding/gtc.py`): files start on
2048-byte boundaries in `FILELIST.INF` order; the gaps and the stream's tail
hold the original packer's buffer garbage (mostly 0xc7). A stored block is
`stored - length` zero bytes and then the LZ data (`length` = field 04), the
stored size a multiple of 2048. The decoder reads the next control word right
after the step that used the 32nd bit; a block ends with match word 0000 and
count byte 01. `tools/modding/` extracts and repacks the archive (byte for
byte when unchanged) and has its own compressor; see `docs/modding.md`.

## LR2.cfg (display settings)

0x10 bytes, written on exit, read at start-up (size must be exactly 0x10):

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `u32` | marker 0xc0f1c0f1 |
| 04 | `s32` | width |
| 08 | `s32` | height |
| 0c | `s32` | bit depth |

## Built cars (.ccd)

0x2f4 bytes (`SecondaryBuiltCar`, `frontend/preview/secondarycarselector.cpp`).
The 46 default cars are in the archive (`Game Data\Car Builder\<world>\*.ccd`);
the builder writes `Game Data\Car Builder\saved.ccd`. The same record appears
40 times in the saved settings and 10 times in the saved Adventure session.

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `s32` | brick count (the chassis is the last brick) |
| 04 | `u32` | version, always 0x13 (checked on all 46) |
| 08 | `s32` | chassis preset (index into the character part presets) |
| 0c | `f32[3]` | bounding box minimum |
| 18 | `f32[3]` | bounding box maximum |
| 24 | 36 x 0x14 | bricks: `f32[3]` position relative to the chassis, `u32` brick type (index into the brick pool: the model lines of `Game Data\Objects\Bricks\UniqueBricks.txt` in order, checked on all 46 cars), `u32` rotation (quarter turns) |

## GameSave

0x9df0 bytes in `<Documents>\Games\LEGO Racers 2\Saved Games\GameSave`; the
loader insists on the exact size.

| Offset | Size | Content |
| --- | --- | --- |
| 0000 | 0x7fb4 | settings: a copy of `GameController` +0x130 .. +0x80e4 (`game/controller/gamecontroller.h`, `gamecontrollerconfig.h`) |
| 7fb4 | 4 | `u32` cookie 0xf00cf00c |
| 7fb8 | 4 | `u32` settings checksum over bytes 0000..7fb7 (cookie included) |
| 7fbc | 0x1e30 | Adventure session (`StorySession`, `game/session/storysession.h`, without its last word) |
| 9dec | 4 | `u32` session checksum over the session bytes |

Checksum (`ComputeSecondarySaveChecksum`, 0x00428620): the sum, modulo 2^32,
of `byte[i] * byte[i+1]` for each pair of neighbouring bytes. It is computed
over **bytes**, so it depends on byte order: the big-endian build checks it on
the file's bytes before converting and computes it on the converted copy it
writes.

Settings (offsets within the save; GameController offset = save offset + 0x130):

| Offset | Type | Field |
| --- | --- | --- |
| 000 | `f32` | version (the application's) |
| 004 | 2 x name | player names |
| 02c | `u32[25]` | defaults (2, 3, 3, 3, 0, ...), meaning unknown |
| 090, 094 | `u32` | unknown |
| 098 | `f32` | music volume |
| 09c | `f32` | effects volume |
| 0a0 | `u32` | audio quality |
| 0a4, 0a8, 0ac | `u32` | unknown (0a4: a menu option) |
| 0b0 | `s32` | language (0..8) |
| 0b4 | 2 x 0xac | controller bindings per player: `u32` index, `u32` enabled, `u32`, then 2 + 9 + 9 pairs of `u32` |
| 20c | `u32` | graphics quality |
| 210..21c | `u32[4]` | graphics options (defaults 8, 3, 0, 0); 21c texture quality |
| 220 | `s32[8]` | unlocked worlds, tracks and rewards (bit sets) |
| 240 | `u32` | unknown |
| 244 | 75 x 0x18 | best times, 3 x 25: name, `f32` time |
| 94c | 40 x 0x2f4 | the garage: built cars (above) |
| 7f6c | `u32[8]` | block state |
| 7f8c | `u32[4]`, `u32`, `u32[5]` | unknown |

A name is 0x14 bytes: `u16[9]` UTF-16 text, then 2 padding bytes.

Session (offsets within the session):

| Offset | Type | Field |
| --- | --- | --- |
| 0000 | `u32` | active |
| 0004 | `s32` | player count |
| 0008 | 2 x name | names |
| 0030 | `u32[2][4]` | characters |
| 0050 | `u32[2]` | character kinds |
| 0058 | 10 x 0x2f4 | built cars, five per player |
| 1de0 | `u32`, `s32`, `s32` mode, `u32`, `u32`, `u32[2]`, `u32`, `u32` | progress (meanings partly unknown) |
| 1e04 | `s32[8]` | track locks |
| 1e24 | `u32` | unknown |
| 1e28 | `f32` | session scale addition |
| 1e2c | `u32` | magic 0xb00bface |

Everything except the names is a 4-byte field.

## Language strings (Lego Strings.*)

One file per language; `Lego Strings.TXT` in the archive is a text version
not read by the game.

| Offset | Type | Field |
| --- | --- | --- |
| 0 | `u32` | N |
| 4 | `u32[N + 2]` | the font's character table: lowest and highest character code, then N `{u16 char, u16 glyph}` sorted by character (glyph = position) |
| 4 (N + 3) | `u32` | string count C |
| 4 (N + 4) | C x 0x10 | entries: `char[12]` key (sorted with `strcmp` at load), `u32` offset of the text, counted in bytes from this field |
| ... | `u16` | UTF-16 text, NUL-terminated strings |

`SelectLanguage` relocates each offset in place into a `u16` index into the
text (`offset -= (C - i) * 0x10; offset = (offset + 12) >> 1`), so the
big-endian build converts the file before that.

## Models (.MD2)

The game's own format; 1021 files in retail (checked: 1003 `MDL2`, 14 `MDL0`,
4 `MDL1`). Parsed by `ReadModelResourceGeometry` then `LoadModelResource`.
The version is the first `u32`, compared **numerically** as a little-endian
four-character code (`MDL0` 0x304c444d < `LDL1` 0x314c444c < `MDL1`
0x314c444d < `MDL2` 0x324c444d), so it must be converted before comparing.

Header, in order:

| Type | Field | When |
| --- | --- | --- |
| `u32` | signature | always |
| `u32` | discarded | signature > `LDL1` |
| `f32[3]` | origin | always |
| `u32` | unknown | always |
| `u32` | unknown | >= `MDL1` |
| `u32` | bounds present | >= `MDL1` |
| `f32[9]` + `f32` | box minimum, maximum, origin; yaw | >= `MDL1` and bounds present |
| `f32[16]` | colours, read and discarded | >= `MDL1` |
| `s32` + n x 0x108 | bitmaps: `char[0x100]` path, `u32` resource kind, `u32` source index (equal to its own index: a new texture; otherwise the index of an earlier one) | always |
| `s32` + materials | before `MDL2`: `u32` mode, 3 packed colours (`u32`), 3 `f32`; from `MDL2`: 0x58 bytes: `f32[4]` x 4 colours, `f32` power, `f32` mode factor, `u32` mode, `char[8]` name, 4 bytes (a pointer in the writer, ignored) | always |

Geometry: before `MDL1` implicitly `GEO0`; otherwise a `{u32 tag, u32 size}`
chunk. `P2G0` (PS2 packet geometry, present in 925 files) is skipped by its
size on the PC; then `GEO0` or `GEO1` follows. Then `s32` group count; per
group (`GEO1`) a 0x14 record (`u32` type, `u32`, `s32` primitive count, a
non-zero word if `f32[3]` x primitive count follow, an ignored word), or
(`GEO0`) just `s32` primitive count; then per primitive:

- a 0x3c record: `u16` primitive count, `u16` vertex count, `s16` material,
  `u16` flags, three ignored pointers, `u32` flags (bit 3: special), `s16`
  slot count, `u8`, `u8`, then 4 slots of {`s32` resource kind, `s16`
  texture, `u8` coordinate set, `u8` flags};
- a 0x28 vertex description: `u32` offsets of position, normal, colour and
  texture coordinates within a vertex, `s32` stride, `s32` texture coordinate
  count, `u16` attributes (1 position, 2 normal, 0x04/0x10 colour, 8 texture
  coordinates), `u16` vertex count, 4 bytes, two ignored pointers;
- vertex count x stride bytes of vertices: `f32[3]` position, `f32[3]`
  normal, `u32` colour (D3DCOLOR, 0xAARRGGBB), `f32[2]` per texture stage;
  every field is 4 bytes wide;
- before `MDL1`: `s32` index type; from `MDL1`: `s32` unknown, `s32` index
  type, `s32` index count;
- index count x `u16` indices.

The vertex and index data are copied straight into Direct3D buffers when the
layouts agree (`RendererVertexBuffer::CopyFromVertexData`,
`RendererIndexBuffer::ReadIndices`); a big-endian build must convert them on
the way.

After the geometry, chunks `{u32 tag, u32 size}` until the end or a zero tag:

- `SHA0` (shadow volume, 11 files): `u32` face count, `f32[3]` per face;
  `u32` edge count, 0x24 per edge: `f32[3]` x 2, `u16[2]` directions,
  `s16[2]` faces, `u32` face count.
- `SKN0` (skin, 19 files): `u32` blend vertex count B; `u32` n (= 0x30 B)
  and the blend vertices; `s32` group count (= the model's primitive count),
  per group `s32` vertex count V (= that primitive's vertex count), `u32` n
  (= 2 V) and V `u16` lookups (the blend vertex of each primitive vertex).
  A blend vertex (0x30) is two influences of {`f32[3]` position in the
  bone's space, `u16` weight in 1/256 (the used weights add up to 256),
  `u16` bone index (at most 63: the skeleton's bones)}, 12 unused bytes
  (exporter memory), `u16` influence count (1 or 2; 13328 and 388 in
  retail), 2 bytes padding; an unused second influence holds exporter
  memory. Worked out from the data (checked on all 19 files: every count,
  weight sum and lookup range as described); the recovered code does not
  read inside the blobs yet (the skinning functions are not recovered).
- `COLD` (collision, all files): read only when the caller asks for collision
  (`LoadModelResource(..., 1, ...)`), as one blob relocated in place by
  `CollisionResource::Relocate`: a 0x50 header (`u32` 0x82, geometry with
  pointers used as flags, counts, `f32` radius, bounds; children), compound
  triangles (0x100: pointers, counts, `f32` boxes and corners), simple
  triangles, spheres (5 `f32`), boxes (15 `f32`), a `u16` index tree,
  triangles (0x1c: three vertex **pointers** from the writer's address space,
  `f32[3]` normal, `f32` distance) and vertices (`f32[6]`), then children
  recursively. Every pointer is a `u32` in the file; convert before the
  relocation, and only on file load (`Relocate` also runs on blocks built in
  memory). Checked: all 1021 files have a `COLD` chunk, 230 of them empty;
  the other 791 are one resource each without simple meshes or children:
  204 have a compound triangle block and 587 only spheres and/or boxes
  (549 a single box; corrected 2026-12-05, the earlier note said "one
  compound block each"), and the walk above ends exactly at the chunk end.
  The compound record's last 0x24 bytes are exporter memory. No index tree
  has an odd length, so the triangles stay 4-byte aligned. Records
  (2026-12-05, `tools/modding/modelimport.py`): the header's radius is the
  bounding radius about the origin and its minimum/maximum the model's
  bounds; a box is `f32[3]` centre, `f32[3][3]` axes (rows), `f32[3]` half
  sizes; a triangle's last float is normal . first vertex; a vertex is
  `f32[3]` position and `f32[3]` (averaged) normal; the compound centre and
  half sizes span the triangles. Index tree (walked by
  `CollectCompoundVolumeTriangles` / `CollectCompoundAreaTriangles`,
  shape chosen by `RebuildBounds` from the half sizes): a leaf is `{0,
  count, triangle...}`, a node `{child mask, word offset of each present
  child from the node}`, child bit 0 the high side of the first axis; each
  level halves the box. Retail trees put a triangle in fewer children than
  it touches (about 1% of touching triangles are not candidates in a
  random-box test); the generator puts it in every child it touches.
  Static objects (`cGeneralStatic`) get no collision proxy; mobile ones
  (`cGeneralMobile`) do (`GameObject::Initialize`).

Converted (2026-12-03): every scalar as it is read, and the records with
`SwapModelBitmaps`, `SwapModelMaterial` (the MDL2 material's last word, the
writer's callback pointer, is 0 in all 1543 materials), `SwapModelGroup`,
`SwapModelPrimitive`, `SwapModelVertexDescription`, `SwapModelVertices`,
indices in `RendererIndexBuffer::ReadIndices`, chunk tags and sizes in
`LoadModelResource`, `SwapModelShadowEdges`, `SwapModelBlendVertices`,
`SwapCollisionResource` (all in `io/files/assetbyteorder.h`). The `P2G0`
packets stay skipped, as on the PC. After the swap the vertex colour is a
host-order `u32` 0xAARRGGBB, as D3D expects; a GX backend reads it as a
number.

## Skeletons (.BSB) and animations (.BSA)

Both start with an 8-byte magic, a `u32` version (2) and the `u32` file size
(checked on all 20 and 150 files: `SKELBIN\0` / `ANIMBIN\0`, and the size
equals the file's).

BSB (20 files): read from a whole-file buffer at fixed offsets.

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `char[8]` | `SKELBIN` |
| 08 | `u32` | version 2 |
| 0c | `u32` | file size |
| 10 | `s32` | bone count |
| 14 | `u32` | offset of the bones (from the file start) |
| 18 | `s32` | track count |
| 1c | `u32` | offset of the tracks |
| 20 | `s32` | attachment bone |
| 24 | 12 bytes | uninitialised exporter memory (text fragments, 0xc7 fill) |

Bones start at 0x30 in every retail file, tracks after them. A bone is 0x20 bytes: `s16` index, `s16` parent, `f32[4]` orientation
(quaternion), `f32[3]` position. A track is 0x20 bytes: a `char` name (the
`.bsa` file name without extension) padded with exporter garbage; the
last 8 bytes are not read. Converted: the seven header words and the bones
(`SwapSkeletonFile`, in `FoyerTemplateInstance::Initialize` and, when it
reads the file itself, `FoyerAnimationController::LoadTracks`).

BSA (150 files): a 0x20 header then frames.

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `char[8]` | `ANIMBIN` |
| 08 | `u32` | version 2 |
| 0c | `u32` | file size |
| 10 | `s16` | frame count |
| 12 | `s16` | flags (bit 0: the root track is a velocity) |
| 14 | `f32` | frames per second |
| 18 | `u32` | quaternions per frame |
| 1c | `f32` | unknown |

Each frame: `f32[3]` position, `f32[3]` velocity, then a `f32[4]` quaternion
per bone. The body is all floats, read in place every frame by
`FoyerAnimationPlayer::Update`, so a big-endian build converts it once as an
array of 4-byte words (`SwapAnimationHeader`, `SwapAnimationBody` in
`FoyerAnimationMasterCache::Retain`). Checked: every file is exactly
0x20 + frames x (0x18 + 16 x quaternions) bytes.

## Textures (.MIP, .tga)

A `.MIP` is a TGA whose 20-byte image ID holds `AIF1` metadata, followed by
the whole mip chain (checked: 3504 files: 3022 8-bit with a palette, 123
24-bit, 359 32-bit; all with the `AIF1` block).
`BitmapImage::LoadTga` is the only parser. Rows are stored bottom first; each
mip level is the previous one shrunk 2 x 2 with the channels averaged and
rounded down (8-bit: the four palette colours averaged, then the nearest
palette entry), down to a side of 1 (checked 2026-12-05 with
`tools/modding/textures.py`: identical for 3132 of 3467 multi-level files,
a few pixels off in the rest).

| Offset | Field |
| --- | --- |
| 0 | ID length (20 in a `.MIP`) |
| 2 | image type 1, 2 or 3 (no RLE) |
| 5 | colour-map length (`u16`) |
| 7 | colour-map entry size (24 or 32) |
| 0c, 0e | width, height (`u16`) |
| 10 | bits per pixel (8, 16, 24, 32) |
| 12 | ID: `u32` `AIF1` (0x31464941), `u32` mip levels, `u32` recommend compression, `u32` allow compression, `u32` alpha channel |

The header's 16-bit fields are assembled from bytes (already portable). The
five ID words are `u32`. Then the palette (BGR or BGRA bytes), then all mip
levels' pixels: bytes for 8/24/32 bits; 16-bit pixels are `u16` ARGB1555 read
natively. Byte-order-dependent code beyond the file: 24-to-32-bit expansion
through an unaligned `u32` (`PrepareBitmapImageForTexture`), the palette
entry 255 test, `GetPixel`, a byte read of the `u16` image flags
(`UpdateTextureRecordFormatImpl`), and `WriteBitmapTgaFile`. Texture upload is
replaced by the GX/GL backends anyway.

Converted (2026-12-03): the AIF1 words and 16-bit pixels on load
(`SwapTgaImageId`, `SwapTgaPixels`); the palette test compares bytes;
24-to-32-bit expansion by bytes and 16-to-32-bit results stored as
little-endian words, so **32-bit pixels are B, G, R, A bytes in memory on
every host** (the backends must read them as bytes); `GetPixel` returns the
same little-endian value on any host and `GetPixelColor` stores it back
little-endian; the alpha flag is read from the `u16`; `WriteBitmapTgaFile`
writes little-endian (header `u16`, AIF1 words, 16-bit pixels swapped around
the write). `BitmapImage`'s flag bitfields (`m_paletteEntries : 9`, ...) are
also read as a `u16` mask (`& 0x1ff`, bits 9 to 11): big-endian GCC
allocates bitfields from the most significant bit, so `bitmapimage.h` lists
them in reverse under `LR2_BIG_ENDIAN` (checked with avr32-g++: palette
entries 1 and bit 11 give 0x0801). Checked on retail: 3504 `.MIP` (all with
AIF1) and 3 `.TGA`; none has 16-bit pixels.

## Worlds (.wrl)

Checked on all five: `char[4]` `RC2W`, `u32` version 11, then records back to
back to the end of the file (1967 to 3345 records, 43 to 49 classes per world;
every body size is a multiple of 4, so records stay 4-byte aligned):

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `char[4]` | `OBMG` |
| 04 | `char[0x1c]` | class name (`cSpline`, `cCheckPoint`, ...) |
| 20 | `u32` | body size |
| 24 | body | the class's template |

Every body starts with the 0x34-byte `GameObjectTemplate`: `u32` flags (bit 2
always keep, bit 4 development only, bits 5..12 layer, 0x0c000000 detail
level), `char[0x18]` name, `char[0x18]` second name. The loader writes into
the flags of the loaded records, and objects keep pointers into the loaded
records, so a big-endian build converts each record once, in place, by class.
Checked on the five retail worlds: 13016 records of 61 classes; every
record's size is the same for its class except `cSpline` (0x44 + 0x20 per
segment). Converted (2026-12-03, `SwapWorldFile` in `InitializeLegoWorld`,
right after the read): the version, every record's size and template flags,
and the whole body of **every** class (`g_worldClassLayouts` in
`io/files/assetbyteorder.h`; no retail record is left unconverted). A class
missing from the table (a modded world) gets only its size and flags
converted and is counted by `SwapWorldFile`'s return value.

Body layouts, from offset 0x34 (after the `GameObjectTemplate`) to the end
of the body, in Python `struct` notation (`f` f32, `I`/`i` u32/s32, `H`/`h`
u16/s16, `Ns` N bytes that are never swapped). Shared prefixes: placed model
`10f128s` (0x34..0xdc: position, rotation, scale, model path), physical model
`3f4f2fIf3f128sI` (0x34..0xf0: position, quaternion, friction, response,
property index, mass, inertia, path, `m_childFlags`), skinned model = physical
model + `128s128s` (skeleton, skin path), material = `16f2fI8sI` (0x58,
`RendererAuxiliaryResourceRecord`: four RGBA float colours, power, factor,
mode, `char[8]` path, the writer's callback pointer). "Not read" spans were
decided from the retail data.

| Class | Records | Size | Body from 0x34 | Fields, source |
| --- | --- | --- | --- | --- |
| `cGeneralStatic`, `cMergedGeneralStatic`, `cGoldenBrick` | 3511, 18 | 0xdc | placed model | `ConstructCarDisplayModelObject`, `trackpickups.cpp` |
| `cGeneralMobile`, `cBonusPickup` | 952, 50 | 0xf0 | physical model | `FoyerModelRenderTemplate` |
| `cSkeleton`, `cLegoStomperMech` | 21, 12 | 0x1f0 | skinned model | `FoyerTemplateInstance`, `LegoStomperMech` (the skin path is not read) |
| `cWeaponPickup`, `cThePits`, `cBonusVortex` | 708, 117, 20 | 0xe0 | placed model + `I` | the last word: kind / bonus index |
| `cAwardDisplay` | 32 | 0x160 | placed model + `128si` | award path, kind (`awarddisplay.cpp`) |
| `cPatch` | 7 | 0x1ac | placed model + `7I128s2I2fI4s3IfIII` | only the model is read (`ConstructPatch`); the rest from the data (a texture path, words) |
| `cThrusterMobile` | 93 | 0x100 | physical model + `4s4s4si` | three `u8[4]` colours (thruster flare, steam, flare), `s32` flare kind |
| `cWheel` | 1 | 0x138 | physical model + `3f3f3ff6fII` | `WheelObjectTemplate`: scales, suspension axis, axle, 7 floats, `u32` axis flags; 0x134 past the template |
| `cSkyBox` | 28 | 0xb4 | `128s` | model path |
| `cLegoTerrain` | 12 | 0x164 | placed model + `I3f2i4f4I3fI16I` | the path is the terrain directory; 0xdc not read; grid scale, tile columns and rows, `f32[4]`, `RendererMaterialProperties` (mode, three `u32` colours read with shifts, `f32[3]`), flags, `u32[16]` surface indices |
| `cAISection` | 2089 | 0x1a0 | `17I2HI` + `8fI` x 8 | index, `next[8]`, `previous[8]`, `u16` marked, `u16`, `u32`, 8 route points |
| `cAIQuad` | 2021 | 0x98 | `15f9I2H` | corners `f32[3][4]`, `f32[3]`; 0x70 `u32` index (1..n, matches the name), 0x74 `u32 next[8]` (1-based, 0 none; up to three used), 0x94 `u16` marked (0/1), 0x96 `u16` speed percentage (0 or 10..100). Only 0x34..0x6f and 0x96 are read by the PC code; 0x70..0x95 mirror `AISectionTemplate` (checked on all records: no text there) |
| `cAISupervisor` | 40 | 0x44 | `IIIi` | `AISupervisorTemplate`, section count last |
| `cCheckPoint` | 259 | 0x19c | placed model + `i4i4ffi30f3f3ff` | index, links, scales, progress, gate polygon, normal, centre, radius |
| `cCheckPointSupervisor` | 25 | 0xfc | `ii` + `24s` x 8 | start, count; eight names (zero in retail; `PrepareCheckPointRecord` writes them) |
| `cMapMarker` | 72 | 0x48 | `3fii` | position, track, index (`racehud.cpp`) |
| `cKillBox`, `cKillSphere` | 64, 37 | 0x4c, 0x44 | `6f`, `4f` | position and size / radius |
| `cWorldProperties` | 9 | 0x38 | `f` | gravity |
| `cSpline` | 228 | 0x44 + 0x20 n | `iiIf` + `7fI` x n | closed, count, segments |
| `cSplineLinker` | 149 | 0x84 | `24s24sfIfffffI` | `GameTemplateInstanceTemplate`: spline, target, speed, orient flag, offsets, percent, flag |
| `cSplineSkeleton` | 25 | 0x74 | `24s24s4f` | `FoyerSceneEventStateTemplate`: spline, target, 4 values used as floats |
| `cSpinner` | 594 | 0x5c | `3ff3f3f` | axis, speed, ... |
| `cFoyerStartPos`, `cRaceStartPos`, `cCinematicCamera` | 338, 273, 532 | 0x54 | 8 four-byte fields | |
| `cCinematicTarget` | 10 | 0x48 | `5f` | position; two floats not read |
| `cCamera` | 20 | 0x68 | `4i4f3fIf` | `SecondaryRenderOwnerTemplate`: viewport, quaternion, position, flags, float |
| `cScriptTrigger` | 128 | 0x148 | `4f128s128sI` | position, radius, two script paths, enabled |
| `cFoyerHotSpot` | 28 | 0x48 | `3ffi` | position, radius, slot |
| `cMiniFig` | 81 | 0x54 | `I3f4f` | character, position, quaternion |
| `cLayerManager` | 5 | 0x528 | `8II` + `24s` x 28 + `80I` + `24s` x 10 | 0x34..0x2f7 not read (a mask, a word, 28 names); `u32[10][8]` layer masks tested as words; 10 layer names |
| `cSurfaceManager` | 5 | 0xb34 | `3f4shH` x 64 + `24s` x 64 | 64 surfaces: `f32[3]`, `u8[4]` colour, `s16` kind, `u16` flags; 64 names |
| `cAmbientLight` | 11 | 0x38 | `4s` | `u8[4]` colour (`GameAmbientLight` reads bytes) |
| `cDirectionalLight` | 76 | 0x70 | `12f3f` | three `D3DCOLORVALUE`, direction |
| `cPointLight` | 21 | 0x80 | `12f3ffffI` | colours, position, range, (copied only), attenuation, (copied only) |
| `cModelAndSpotLight` | 4 | 0x118 | `12f3ffIfI3f3f128s` | `SpotLightTemplate`: colours, position, range, ?, attenuation, ?, direction, theta, phi, falloff, model path |
| `cSpotLightLinker` | 5 | 0x54 | `24s2f` | light name, speed, start |
| `Sound` | 106 | 0x14c | `24s24s128s24s3f4I2f4I6fI` | `AudioSourceDefinition`: owner, source, path, unused name ("Empty"), gains, flags, falloff, range, flags, six values (floats, copied as words), disable falloff |
| `cReverbGateway` | 32 | 0x5c | `3f4f2fI` | point, quaternion, half sizes, mode |
| `cReverbArea` | 9 | 0x44 | `2f2I` | two parameters, `u32`, underground flag |
| `cReverbInit` | 3 | 0x58 | `6IIff` | 0x34..0x4b not read (zero); state, two floats |
| `cWaterSheet` | 49 | 0x1d4 | `128s128s3f4f2i4ffif` + material + `2f` | paths, position, quaternion, grid exponents, sizes, ripple, material, reflectivity, stiffness |
| `cWaterFall` | 17 | 0x7c | `24si4sf2f24sf` | model, direction, `u8[4]` colour, density, speeds, sheet, splash scale |
| `cWaterCourse` | 5 | 0x438 | `128s128s3f` + material + `4f2iIi` + `5f` x 32 | paths, position, material, speeds, detail, reverse, point count, 32 points |
| `cSea` | 9 | 0x160 | `24s128s128s3f4sf` | terrain name, texture and environment paths, level, wave height, horizon, `u8[4]` colour, a float past the template |
| `cSteamPoint` | 11 | 0xa0 | `3f4f4s9f24s3fI` | `SteamPointTemplate`: position, quaternion, `u8[4]` colour, 9 floats, parent, offset, dormant |
| `cClouds` | 5 | 0x180 | `3i3f3f3f3f256sI3f` | counts, speeds, heights, sizes, 3 floats not read, two texture names, additive, intensities |
| `cFlareCircle` | 2 | 0x54 | `3ffif4si` | centre, radius, count, size, `u8[4]` colour, kind (read in place at run time) |
| `cSunFlare` | 12 | 0x50 | `4f3f` | quaternion; 3 floats not read |
| `cLightning` | 11 | 0x70 | `6f2i7f` | `LightningData` |
| `cBoulderSpitter` | 4 | 0x60 | `4f3f4f` | a quaternion not read, position, radius, speed, spread, interval |
| `cFireWork` | 4 | 0x44 | `3ff` | position, a float parameter (declared `u32`) |
| `cWorldSnow`, `cWorldRain`, `cShootingStars` | 3, 2, 1 | 0x3c, 0x38, 0x3c | `iI`, `i`, `if` | counts, straight-fall flag, frequency |

Byte colours (`u8[4]`, not swapped) in `cAmbientLight`, `cThrusterMobile`,
`cWaterFall`, `cSea`, `cSteamPoint`, `cFlareCircle`, `cSurfaceManager`; the
`u32` colours of `cLegoTerrain` (material properties) and `cPatch` are
swapped as words. The test (`tests/test_endian_swap.py`, `test_worlds`)
re-encodes every record of the five worlds from the table above (written in
Python) and compares the C++ conversion, and checks that no record is left
unconverted. In-memory traps met here are listed under "In-memory byte
order" below.

## In-memory byte order

Not file formats: places where the game writes 4 (or 2) bytes with one width
and reads them with another. On a little-endian CPU byte `n` of a word holds
bits `8n..8n+7`; on a big-endian CPU it holds bits `8(3-n)..`. Found with a
source scanner (byte pointers taken from the address of wider objects, word
pointers into byte arrays, unions of bytes or bitfields with words,
bitfield declarations, colour packing with shifts) and checked by hand;
bitfield layouts checked with avr32-g++ (big-endian).

Conventions (2026-12-03):

- A **numeric colour** (`LegoU32`, D3D `0xAARRGGBB`) is a value: the same
  number on every host. Code that patches or reads its bytes through a byte
  pointer uses `LR2_WORD_BYTE(n)` (`util/portable.h`; `n` on little-endian,
  `3 - n` on big-endian).
- A **byte colour** (`u8[4]` arrays such as the `.wrl` colours or the
  particles' `B, G, R, A` arrays) is bytes on every host. Moving one into or
  out of a numeric colour through a `u32` cast uses `LR2_LE_WORD` (identity
  on little-endian, a byte swap on big-endian).
- **Controller input words** are byte images `{u8 buttons, u8 buttons, s8
  axis, s8 axis}` (`InputController` +0x10..0x13, filled byte by byte, stored
  and recorded as `u32`s, read mostly as bytes). Code that tests one as a
  number (`& 0x100`, `>> 16`) reads `LR2_LE_WORD(word)`.
- **Bitfields that are also read as a word** are declared in reverse under
  `LR2_BIG_ENDIAN` (GCC on big-endian allocates from the most significant
  bit).

All three macros are the identity in the matching build (objcmp: 0 changed
objects). Fixed:

| Where | What |
| --- | --- |
| `render/bitmap/bitmapimage.h` | flags bitfield vs `u16` mask (second part) |
| `scene/objects/foyermodelrender.h` | `FoyerModelRenderFlagBits` (union with `m_childFlags`): reversed |
| `math/packedquaternion.h` | 10/10/10/2 bitfield in a union with `m_bits`: reversed |
| `game/controller/gamecontrollercameras.cpp` | `ControllerCameraFlags` cast onto the template's flag word: reversed after a 24-bit pad |
| `frontend/secondary/secondarymanagerlifecycle.cpp` | menu camera flags written through a byte pointer (`0x80` = bit 7); menu ambient light template colour `0xff969696` stored as a `u32` but read as `u8[4]` (`LR2_LE_WORD`) |
| `frontend/overlay/globaloverlayspritegeometry.cpp`, `globaloverlaytextgeometry.cpp`, `scene/effects/effectexplosions.cpp`, `sea.cpp` | alpha byte of a numeric colour |
| `frontend/widgets/menuwidgetderived.cpp` | menu choice colours built byte by byte |
| `game/runtime/gamerender.cpp` (`BuildAnimationHueColor`), `game/character/charactervisualconstructor.cpp`, `game/weapons/weaponsmanager.cpp` | hue colour built from bytes, channels read back as bytes |
| `game/character/charactervisualbodylifecycle.cpp` (`ReorderCharacterCollisionColor`) | surface `u8[4]` R, G, B, A into a numeric colour |
| `game/race/carwheel.cpp` | skid mark colour; ice-crack colour array passed as a `u32` |
| `render/terrain/rendererterrain.cpp` | ambient colour packed from floats through a byte pointer |
| `scene/effects/effectsystems.cpp` | geyser droplets: fade of the colour channels, random blue byte |
| `scene/effects/flarecircle.cpp`, `steampoint.cpp`, `objects/thrustermobile.cpp` | template `u8[4]` R, G, B, A packed into a numeric colour |
| `scene/effects/waterfall.cpp` | `B, G, R, A` array read as a numeric colour (`LR2_LE_WORD`); particle age's third byte (`LR2_WORD_BYTE(2)`) |
| `scene/effects/fireworks.cpp` | numeric firework colour stored into a star's `B, G, R, A` array (`LR2_LE_WORD`) |
| `game/world/editormodels.h` | `MakeEditorModelColor` (bytes in a union, read as the word) |
| `game/character/charactervisualmodes.cpp`, `game/race/legobergracer.cpp`, `legomechracer.cpp`, `legonormalracer.cpp`, `racemanager.cpp`, `game/modes/bonusgamemanager.cpp`, `scene/camera/secondaryrenderowner.cpp` | controller input word tested as a number |
| `scene/scripts/scripttrigger.cpp` | the same; not edited here (another branch owns `scene/scripts`): ready patch `scripttrigger-input-word.patch` |

Checked and fine as they are: float/`u32` unions (same byte order for both
on every host), pointer/`u32` unions (32-bit targets), byte-wise colour scaling
where every byte gets the same factor (`ScaleEffectColor`, the steam fade,
collision dust, sun flare scale, skid fade) or the four bytes are equal (grey
helpers in `sunflare.cpp`, `worldrain.cpp`, `worldsnow.cpp`),
`TerrainEdgeSelection` (equality only), `u8[4]` copies through `u32`
(`laser.cpp`, `fireworks.cpp` sparks), `PhysicalLifecycle::m_unk0xa0` (only
ever written and read as bytes), registry `DWORD`s (Windows only), the input
`m_unk0x12` axis bytes and `SecondaryManagerMediaSlot::Decode` (bytes),
colour packing with shifts (values).

Left for the renderer back end (the GX/GL port): structures the
game hands to the renderer as vertex memory carry colours in both forms:
numeric `u32` (model vertices after the `.MD2` swap, `m_setCurrentColor`
arguments, `Sea::m_color`) and `B, G, R, A` byte arrays (cloud and laser quad
corners, particle records). A GX/GL back end must read each kind its own way
(the D3D one reads them all as little-endian `u32`s). The cut network mode
sends input words and other values in packets in host order.

## Terrain (TerrData.tdf, ModData.hmd)

`TerrData.tdf` (9 files) is read by `TerrainObject::ReadTerrainData`. The
tile grid (`tileColumns` x `tileRows`) comes from the world's `cTerrain2`
record, not from the file.

Header (checked: `TDF1`, 11 layers, 513 x 513, 4 mip levels, 4 detail levels,
3 edge levels on Sandy Island):

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `u32` | `TDF1` (not checked on read) |
| 04 | `s32` | texture layer count |
| 08 | `s32` | columns |
| 0c | `s32` | rows |
| 10 | `f32` | height scale |
| 14 | `s32` | mip levels |
| 18 | `s32` | detail levels |
| 1c | `s32` | edge levels |

Then, with `tw = columns / tileColumns + 1`, `th = rows / tileRows + 1`:
mip 0 vertices (`th * tw * tiles` x 8 bytes); each further mip level
(`w = (w - 1) / 2 + 1`, same for `h`); edge heights (`u16`, `2 (w + h)` per
tile per level); `tiles` x 0x120 tile records; `tiles` x `u32` tile order
(byte offsets, turned into pointers); the distant view (0x20-byte vertices:
`f32` position, normal, u, v).

Vertex (8 bytes): `u16` height, `s8[3]` normal, `u8` hole flags, `u16`
layer weights (4 bits per layer). Endian trap: `BlendSurfaceMaterials` reads
the weights' first **byte** for layers 0 and 1, the rest of the code reads the
`u16`; after a swap that byte access must change.

Tile (0x120): `f32[3]` centre, `s16` column, `s16` row, `f32[8][4]` corners,
4 grids of 0x20 (`u32` vertex offset, `s16` columns, `s16` rows, `u32` edge
offset, `s16[2][4]` edge offsets, `u8[4]` edge selection, compared as a
word only for equality), `f32[2]` unknown (floats near 0.5 on Sandy Island,
zero elsewhere; not read by the code), `s8` bytes (layer textures, level,
topology, layer count). The offsets become pointers at load: convert before.

Checked on all 9 files: 513 x 513 points, 32 x 32 tiles (17 x 17 points per
tile), 4 mip levels, 4 detail levels; the sizes add up exactly. Converted
(load: `ReadTerrainData`, `CreateMip4Accels`; save: `WriteTerrainData`) with
`SwapTerrainVertices`, `SwapTerrainEdgeHeights`, `SwapTerrainTiles`,
`SwapTerrainWords`. `BlendSurfaceMaterials` reads the weights from the `u16`
in the big-endian build. The renderer (`rendererterrain.cpp`) already reads
the weights as a `u16` and the normals as bytes.

`ModData.hmd`: `columns * rows` `s16`, no header (only when the terrain is
built from its TGA height map, i.e. without `TerrData.tdf`; none in the
retail archive). Converted: `TerrainObject::ApplyOffsetHeights` swaps the
array after the read; `SaveOffsetHeights` (`terraineditor.cpp`) swaps it
around the write, since the editor keeps using it.

## Occlusion Data

`TerrainOcclusion::Load` (9 files; checked version 3, 32 x 32):

| Type | Field |
| --- | --- |
| `u32` | version, must be 3 |
| `s32` | width (tiles, at most 32) |
| `s32` | depth |
| bytes | visibility: 2 bits per cell, map by map, level by level (sizes derived from the terrain) |
| 0x20 records | per level `(w >> L) * (d >> L)` nodes: `f32[3]` centre, `f32` radius, `f32[3]` half extent, `u32` state (overwritten at run time) |

The visibility bytes are read as bytes (`bits[i >> 2] >> ((i & 3) * 2)`): no
conversion. Converted: the three header words and the nodes
(`SwapOcclusionNodes`) on load and on save (`/generateocclusion`).

## Brick collision (.BCD)

395 files, one per brick model, packed into one buffer without alignment:

| Offset | Type | Field |
| --- | --- | --- |
| 00 | `u32` | unknown, not read (values 0 to 155 in retail: perhaps a brick number) |
| 04 | `u8[4]` | anchor cell x, y, z (+ an unused byte) |
| 08 | `u8[4]` | size x, y, z (+ an unused byte) |
| 0c | `u8[x*y*z]` | voxels, index `(y * sizeZ + z) * sizeX + x`: 1 solid, 2 studs on top, 4 open underneath |

All bytes: nothing to convert.

## Sound effects, music

Sound effects are AIFF (`FORM`/`AIFF`/`COMM`/`SSND`, big-endian), parsed
byte by byte; `ConvertBigEndianPcm` turns the samples little-endian for
DirectSound, which a big-endian mixer would not need. A WAVE fallback exists
(casts the `fmt ` chunk to `WAVEFORMATEX`).

Music is RIFF WAVE MS-ADPCM, read with Win32 calls into `u32` tags compared
with `RIFF`/`WAVE`/`fmt `/`data`/`fact` constants and a raw `WAVEFORMATEX`;
block headers are read through `s16` casts. `tools/fork/music_to_wav.py`
is a Python decoder. This moves with the audio stage.

## ControlData.dat (input recording)

`u32[4]` header `{0x12344321, 1, controller count, frame count}`, then per
controller a `u32` present flag and, if present, `u32[0x4000]` per-frame
input words. Each input word is a byte image `{u8 buttons, u8 buttons, s8
axis, s8 axis}` (the declared `u16` at +0x12 is written as two axis bytes,
`inputcontrollermapping.cpp`), so the recorded blocks are the same on every
host and are not swapped; only the header and the present flags are
(`SaveControlData` / `LoadControlData`). `src/input` belongs to another
branch, so this is a ready patch (`controldata-byte-order.patch`) rather than
a commit. Not in the retail archive (written by `/savecontroldata`).
