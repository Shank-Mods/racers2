# Modding LEGO Racers 2: the data toolkit

How to take the game's data apart, change it and put it back so the game
uses your changes. Everything here is a Python script in `tools/modding/`
(standard library only; Python 3.8 or newer). It never writes into the
game's installation folder: you work on a copy and run the game on that.

For the original developers' in-game tools (terrain from a height map,
editor views) see `docs/modding-tools.md`. Details of the file formats:
`docs/data-formats.md`. Status and open points: `docs/wip/modding.md`.

## The idea in one paragraph

Nearly all game data (5767 files: models, textures, text, tracks, sounds)
sits in one archive in the installation folder: `GAMEDATA.GTC` with its two
index files `FILELIST.INF` and `COMPRESS.INF`. You **extract** the archive
to a folder, **convert** the files you want to change into everyday formats
(text, JSON, PNG; models to OBJ/glTF for viewing), edit them, convert them
back, **pack** the folder into a new archive in a separate folder, and
**play** the game with that folder as its working folder. An untouched
folder packs back to byte-for-byte the original archive, so you can trust
that only what you changed is different.

## Commands

All commands are `python tools/modding/lr2mod.py <command> ...` (on the test
PC: `.venv\Scripts\python.exe`). `--game DIR` names the installation; by
default it is taken from `reccmp-user.yml`.

| Command | What it does |
| --- | --- |
| `extract OUT` | Whole archive to the folder OUT (about 15 s, 290 MB). Keep the two `_lr2archive.*` files it writes: `pack` needs them. |
| `pack FOLDER OUT --reference GAME` | Folder back to an archive in OUT (`FILELIST.INF`, `COMPRESS.INF`, `GAMEDATA.GTC`). With `--reference` (the installation) unchanged parts are copied as they are: a small mod packs in seconds. Without it every block is compressed again (about 25 s with 16 cores). |
| `verify OUT` | Extracts and repacks the installed archive into OUT and checks that all three files come out identical. |
| `list [PATTERN]`, `cat NAME OUT` | List the archive / copy one file out of it, without extracting everything. |
| `play FOLDER [quick_test options]` | Runs the game (`tools/fork/quick_test.py`: windowed, own save folder, screenshots) with a packed FOLDER as its working folder. Example: `play E:\mods\play --race 0 --game-args "/autodrive" --seconds 40 --shots 20`. |
| `strings-to-text IN OUT.txt` / `text-to-strings IN.txt OUT` | Language files (`GAME DATA\TEXT\LEGO STRINGS.<lang>`) to UTF-8 text and back. |
| `car-to-json IN.ccd OUT.json` / `json-to-car IN.json OUT.ccd` | Ready-built cars (`GAME DATA\CAR BUILDER\<world>\*.CCD`) to JSON and back; bricks are named from `UNIQUEBRICKS.TXT`. |
| `texture-to-png IN.MIP OUT.png` / `png-to-texture IN.png OUT.MIP` | Textures to PNG and back, in the original's format (bit depth, palette, mip levels). |
| `world-to-json IN.WRL OUT.json` / `json-to-world IN.json OUT.WRL` | Worlds (`GAME DATA\SAVED WORLDS\*.WRL`: every object of an island and its tracks) to JSON, one object per line, and back. |
| `sound-to-wav IN.AIF OUT.wav` / `wav-to-sound IN.wav OUT.AIF` | Sound effects (`GAME DATA\SOUNDS\...`, 325 files) to WAV and back (16-bit PCM; any rate, mono or stereo). |
| `music-to-wav IN OUT.wav` / `wav-to-music IN.wav OUT --like ORIGINAL` | Music (on the CD: `game data\music\<world>.<n>`, MS-ADPCM) to WAV, and a WAV back into the game's ADPCM format. |
| `model-info IN.MD2` | What a model contains (textures, parts). |
| `model-to-obj IN.MD2 OUT.obj --textures FOLDER` | Model to Wavefront OBJ + MTL, with its textures as PNG (FOLDER = an extracted archive). |
| `model-to-gltf IN.MD2 OUT.gltf --textures FOLDER` | Model to glTF 2.0 (Blender, Windows 3D Viewer, web viewers). |
| `obj-to-model IN.obj OUT.MD2 --like ORIGINAL.MD2 [--collision box\|mesh\|keep\|none]` | An OBJ back into the game in place of an original model, with a new collision block. |
| `model-preview IN.MD2 OUT.png --textures FOLDER` | A picture of the model, without any 3D program (`--yaw`, `--pitch`, `--size`). |

Which language file does the game use? The `Language` registry value
(`HKCU\Software\LEGO media\games\LEGO Racers 2`) is an index into
`dan, dut, bri, ame, fre, ger, ita, spa, swe`: 3 is `LEGO STRINGS.AME`.

## Worked example: rename a menu entry and recolour the menu box

Verified on 2026-12-05 with the retail-matching build (and with the
portable build's `/moddir`, below); the screenshots are from the game's
own `/capture`.

```powershell
$py = ".venv\Scripts\python.exe"
# 1. Extract (once)
& $py tools\modding\lr2mod.py extract E:\mods\game

# 2. A string: "Main Menu" -> "Modded Menu", "1 Player" -> "1 Modder"
& $py tools\modding\lr2mod.py strings-to-text "E:\mods\game\GAME DATA\TEXT\LEGO STRINGS.AME" E:\mods\ame.txt
#    edit E:\mods\ame.txt in any text editor:
#      [MAIN_MENU]            [ONEPLAYER]
#      Modded Menu            1 Modder
& $py tools\modding\lr2mod.py text-to-strings E:\mods\ame.txt "E:\mods\game\GAME DATA\TEXT\LEGO STRINGS.AME"

# 3. A texture: the blue menu box, made green
$box = "E:\mods\game\GAME DATA\FRONTEND\FRONTEND BITS\MENU BOXES\STANDARD\MENU BOX BLUE.MIP"
& $py tools\modding\lr2mod.py texture-to-png $box E:\mods\box.png
#    edit E:\mods\box.png in any image editor and save it as PNG
& $py tools\modding\lr2mod.py png-to-texture E:\mods\box.png $box

# 4. Pack and play
& $py tools\modding\lr2mod.py pack E:\mods\game E:\mods\play --reference "C:\Program Files (x86)\LEGO Media\LEGO Racers 2"
& $py tools\modding\lr2mod.py play E:\mods\play --seconds 12 --shots 11
```

`pack` reports `2 changed` (and lists them) and recompresses only the 4
blocks the two files touch. Keep your working files (the `.txt`, the `.png`)
outside the extracted folder: every file in it that the archive does not
have is added to the archive as a new file (`pack` lists those as `new`). The main menu then reads **MODDED MENU** / **1 MODDER** on a
green box, and a race (`play ... --race 0 --game-args "/autodrive"`) runs
as normal. (In the run here, step 3's "image editor" was a three-line
script that swapped the green and blue channels.)

To share a mod, share the changed files (or the three packed archive
files); the player puts the packed files in a folder of their own and starts
the game from there, or (portable builds) uses `/moddir` below.

## Loose files without packing: `/moddir` (portable builds)

Builds with the platform layer (`tools/build.py --define LR2_PORTABLE`,
`tools/fork/build_modern.py`) accept `/moddir DIR` on the command line: a
file `DIR\<archive path>` is read instead of the archive's copy, and files
the archive does not have can be added. Paths are the archive's
(`DIR\GAME DATA\TEXT\LEGO STRINGS.AME`; upper or lower case does not matter
on Windows). Example with the two files from the worked example:

```powershell
& $py tools\fork\quick_test.py --exe "build\portable\LEGO Racers 2.exe" --game-args "/moddir E:\mods\loose" --seconds 12 --shots 11
```

The retail-matching build has no `/moddir` (its code must stay byte-for-byte
the original's); use `pack` and `play` with it.

## Formats in detail

### Strings (`LEGO STRINGS.<lang>`)

The text file has one entry per two lines:

```text
[MAIN_MENU]
Main Menu
```

Keep the `[KEY]` lines; change the line under them. `\n` is a line break,
`\\` a backslash; `~~X`, `~~T` and similar are controller-button pictures.
The `@font` line lists the characters the language's font can draw; a
character that is not listed is refused (the game has no picture for it;
`--allow-missing-glyphs` overrides). Menus show text in capitals.

### Worlds (`*.WRL`)

One file per island (`SANDY`, `ARCTIC`, `DINO`, `MARS`, `CARCRAZE`) holds
every object of the island and all its tracks: buildings and props, the
checkpoints, AI routes, splines, lights, sounds, water. The JSON has one
object per line:

```json
{"class": "cCheckPoint", "flags": "0x00200082", "name": "new checkpiont (10)", "name2": "CP Supervisor Track 1",
 "position": [179.08255, 91.58659, -5.6847963], "rotation": [0.0, -0.79041225, 0.0, 0.6125753],
 "surface": [0.8, 0.8], "property": 2, "model": "game data\\Common\\models\\start lights\\start_lights.MD2",
 "values": [...]}
```

(shortened here). Common fields have names: `position` (x, y up, z),
`rotation` (a quaternion x, y, z, w), `model` (the `.MD2` it shows),
`radius`, `script` ... The rest of a class's fields are listed in order
under `values` (their meaning: `docs/data-formats.md`, "Worlds"). `flags`
bits 5 to 12 choose the layers (tracks) an object belongs to. Some texts
carry `pad`: what the original editor left after the text; it can stay.
Objects may name a parent in `name2` (spinners and lights attached to a
checkpoint, for example); their position is then relative to the parent.

Verified in game: raising the Sandy Bay track 1 start lights (the object
`new checkpiont (10)`, 14 units in front of the starting grid) by 6 in
`position[1]`, packing and playing `--race 0` shows the gantry floating
above the track, and the race runs; the checkpoint itself (its gate is in
`values`) is unchanged.

### Sounds and music

`sound-to-wav` / `wav-to-sound`: the game's sound effects are AIFF files;
every original converts to WAV and back to the same bytes. Your WAV must be
16-bit PCM; mono or stereo and the sample rate are up to you (the originals
are mono, 11025, 22050 or 44100 Hz).

Which sound is which: the folder names help (`FRONT END`, `WEAPONS`,
`IMPACTS` ...). On the main menu, moving the highlight up or down plays
`FRONT END\HORIZONT.AIF` (not `UPDOWN.AIF`).

Verified in game (portable build with the software mixer, its output
captured with `LR2_AUDIO_CAPTURE`): with `HORIZONT.AIF` replaced by a 0.5 s
1 kHz tone through `/moddir`, the three scripted DOWN presses play 0.5 s
sounds that correlate 0.99 with the tone; without the mod they are 0.114 s
and correlate 0.94 with the original. The command:

```powershell
& $py tools\modding\lr2mod.py play --env "LR2_AUDIO_CAPTURE=E:\mods\menu.wav" "C:\Program Files (x86)\LEGO Media\LEGO Racers 2" --exe "build\portable-mixer\LEGO Racers 2.exe" --game-args "/nomusic /moddir E:\mods\loose" --keys "6:tap DOWN; 8:tap DOWN" --seconds 12
```

(`build\portable-mixer` = `tools/build.py --define LR2_PORTABLE --define
LR2_HOST_AUDIO_DSOUND=0`; the capture lands in `menu-3.wav`, the third
device the game opens.)

Music is not in the archive: the game streams it from the CD folder
(`game data\music` under the registry's `CDpath`). `music-to-wav` decodes a
track exactly as the game does; `wav-to-music --like ORIGINAL` encodes a WAV
in the original's format (MS-ADPCM, stereo, 1024-byte blocks; a mono WAV is
doubled; about 25 dB signal to noise, normal for 4-bit ADPCM), and gives the
original bytes back when the sound is unchanged. To hear a new track the
file has to replace the one in that CD folder (a copy of the CD's files and
`CDpath` pointing at it; the portable SDL build reads `CDpath` from its
`settings.ini`). Not tried in game yet.

### Cars (`*.CCD`)

```json
"bricks": [
  {"type": 369, "rotation": 1, "position": [0, 0.92872, -1.4],
   "model": "game data\\objects\\bricks\\adventures\\Trim\\tool box brown.MD2"},
  ...
  {"type": 16, "rotation": 0, "position": [0, 0, 0], "model": "...adventures brown pickup chassis.MD2"}
]
```

`type` is the brick's line number (from 0) among the model lines of
`GAME DATA\OBJECTS\BRICKS\UNIQUEBRICKS.TXT`; `model` only shows which one it
is (it is ignored when converting back). The last brick is the chassis.
`rotation` counts quarter turns. At most 36 bricks. `box_min`/`box_max` is
the car's bounding box (update it if bricks move outside it).
`unused_slots_hex` holds what the original tool left in the unused brick
slots; leave it alone.

### Textures (`*.MIP`, `*.TGA`)

`texture-to-png` writes palette textures (most of them: 256 colours) as
palette PNGs and the others as RGB/RGBA PNGs, alpha included. Many textures
use alpha for see-through parts; 14 have alpha 0 everywhere and look empty
in some viewers (`--opaque` shows them without alpha).

`png-to-texture` needs the original texture as a template: it writes the
same kind of file (bit depth, palette size, mip levels, flags). When the
output path is the original in an extracted folder, that file is the
template; otherwise give `--like ORIGINAL.MIP`. An unchanged picture gives
the original bytes back. For palette textures your PNG may keep its palette
(at most 256 colours) or be a full-colour PNG: with more than 256 colours
it is reduced (median cut). The smaller mip levels are made again from your
picture (2 x 2 average, as the original tools did). Sizes must be powers of
two; a new size is fine.

### Models (`*.MD2`)

`model-to-obj` and `model-to-gltf` are for viewing and for reference when
making new art: positions, normals, texture coordinates, vertex colours
and textures. The Z axis is mirrored (the game is left-handed) so models
look right in common viewers.

`obj-to-model` brings an OBJ back, in place of an original model (the
template, `--like`; by default the output file itself). From the template
it keeps the header, textures and materials; from the OBJ it takes the
geometry: positions, normals (computed when missing), texture coordinates,
and the texture of each face, chosen by its material name as `model-to-obj`
writes them (`tex_<texture name>`, e.g. `tex_col_black`; other names are
refused with the list of allowed ones). New textures: replace one of the
model's own with `png-to-texture`. The collision block is made new:

| `--collision` | What the game gets | Retail models like this |
| --- | --- | --- |
| `box` (default) | one box around the new model | 549 |
| `mesh` | the triangles, with a search tree | 204 |
| `keep` | the template's block | |
| `none` | no collision | 230 |

Collision matters for objects that move (`cGeneralMobile` in the world:
signs, barrels, banners ...); static scenery (`cGeneralStatic`) has none in
the game whatever the model holds. Not supported: skinned models (with a
skeleton) and the shadow volume, which is left out.

Verified in game (Sandy Bay track 1, `/autodrive`): the road-works barrier
(`SANDY ISLAND\OBJECTS\MODELS\SIGN_RWORKS.MD2`) exported, scaled 3 times in
the OBJ, imported, and its world object `sign_rworks    2` (a
`cGeneralMobile`) moved onto the road 16 s into the run
(`position` [137, 87, -21]): with `--collision box` or `mesh` the cars knock
the giant barrier into the air; with `--collision none` they drive through
it. Shots: `E:\lr2-work\modtools\runs\rw{box,mesh,none}-*.png` on the test
PC.

## Tests

`python -m unittest discover -s tests -p "test_modding*"`: synthetic round
trips always, retail round trips when the game is installed (about 10 s).
`LR2_MODDING_FULL=1` adds the full archive extract + repack + byte compare
(30 s, 600 MB of temporary disk).
