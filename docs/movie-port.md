# Movies: how the game plays them, and the port's movie path

Written 2026-12-03 (platform layer stage 6). Overview of the layer:
`docs/platform-layer.md`; status: `docs/wip/platform-layer.md`.

Agreed rule: DirectShow (and the `STRMBASE.LIB` base classes linked into
retail, `0x0049b940`-`0x004a21b0`) is never rewritten. Windows keeps it; other
hosts get a portable movie path behind `platform/host/hostmovie.h`.

## 1. The movies

All on the CD (or copied by the "recommended" install), in
`<moviespath>Game Data\Movies\`, where `moviespath` is the registry value
`HKLM\SOFTWARE\LEGO Media\Games\LEGO Racers 2\moviespath` (on the test PC
`V:\install\`, the mounted CD) read by `GetRegistryMediaPath`. They are not
in `GAMEDATA.GTC`.

| File | Bytes | Length | Picture rate | Sound | When |
| --- | ---: | ---: | --- | --- | --- |
| `LEGO splash.mpg` | 12,541,956 | 19.6 s | 25 | 48000 Hz | start-up, 1st (Escape does not skip it) |
| `ATD splash.mpg` | 2,502,660 | 4.0 s | 25 | 44100 Hz (silent) | start-up, 2nd |
| `LR2 splash.mpg` | 54,806,532 | 85.4 s | 30 | 44100 Hz | start-up, 3rd |
| `ARCTIC.mpg` | 32,038,916 | 50.1 s | 30 | 44100 Hz | Adventure foyer, mode 1 (a world movie; exact moment not checked in game) |
| `DINO.mpg` | 52,678,660 | 62.1 s | 25 | 44100 Hz | the same, foyer mode 2 |
| `MARS.mpg` | 37,689,348 | 59.0 s | 25 | 44100 Hz | the same, foyer mode 3 |
| `XALAX.mpg` | 15,099,908 | 23.6 s | 25 | 44100 Hz | the same, foyer mode 4 |
| `test2.mpg` | - | - | - | - | named for foyer mode 0, never played (`ResetFoyerSceneState` returns before setting it); not on the CD |

Format of every file (`tools/fork/movietool.py probe`, which reads the
headers itself; lengths from the installed ffprobe):

- **MPEG-1 system stream** (pack headers `00 00 01 BA` with the MPEG-1
  marker, one system header), one video stream (`0xE0`) and one audio
  stream (`0xC0`); mux rate bound about 6.6-8.8 Mbit/s.
- **Video: MPEG-1** (ISO 11172-2; no sequence extension, so not MPEG-2),
  **512 x 384**, 25 or 30 pictures per second, 4.9 Mbit/s (DINO 6.6).
- **Audio: MPEG-1 Layer II** (MP2), **stereo, 128 kbit/s**, 44100 Hz
  (LEGO splash 48000 Hz).

So the decoder must handle exactly: the MPEG-1 system layer, MPEG-1 video
(I/P/B pictures) and Layer II audio. Not Cinepak, Indeo or RLE: there is no
"simple" codec to write in a day.

## 2. How retail plays them

Callers (both through the movie player singleton, `GetMoviePlayer()`
`0x0049a390`, slot 0 `MoviePlayerPlay` `0x0049a3e0`):

- `GameController::PlayStartupMovies` (`0x0040a440`,
  `game/controller/gamecontrollermovies.cpp`): shuts the audio service down
  (`m_shutdown`) if it runs, plays the three splashes (`allowSkip` = FALSE
  for the first, TRUE for the others), resets the simulation scheduler and
  restarts audio. The fork option `/nomovies` skips the three.
- The secondary manager's state 8 (`secondarymanagerlifecycle.cpp`): the
  world movie in `m_startupPath` (set by `SetSecondaryManagerMoviePath` from
  the foyer, `ResetFoyerSceneState` `0x00411db0`), skippable, with the same
  audio shut-down/restart around it.

`MoviePlayerPlay`: four clear + present of the back buffer, unbind the
mapped texture, walk the heap, switch the game's heap to the CRT
(`m_useCRT`: DirectShow allocates), `PlayMpegMovie`, heap back, four more
clear + present.

`PlayMpegMovie` (`0x00499500`, `video/moviedirectshow.cpp`): the "fol"
command-line option makes every movie skippable. It builds a filter graph
by hand: `CoCreateInstance` of the filter graph, the **MPEG-1 stream
splitter** and the **DirectSound audio renderer**, plus the game's own
video renderer `MovieTextureRenderer` (`video/moviefilter.cpp`, a
`CBaseVideoRenderer`), `AddSourceFilter` for the file, then connects source
-> splitter, splitter "Audio" -> the audio renderer's input pin and splitter
"Video" -> the texture renderer's "In" pin. `IGraphBuilder::Connect` puts
the decoders in between itself (intelligent connect: the system's MPEG-1
video and MPEG audio decoders, whichever are registered with the highest
merit; on the test PC K-Lite's LAV filters are installed). Pin look-ups and
connections are not checked: without a sound device the pictures still
play. Then `Run`, and on the main thread: one `GetAsyncKeyState(VK_ESCAPE)`
to clear the "pressed since" bit, then every 100 ms `GetEvent` (wait 0) until
`EC_COMPLETE`, or Escape (bit 0) when skipping is allowed; `Stop`, release
everything. The main thread pumps no window messages meanwhile, so after 5 s
Windows treats the window as not responding (screenshots of it freeze; the
picture itself keeps playing).

`MovieTextureRenderer`:

- `CheckMediaType` accepts only `VIDEOINFOHEADER` / video / **RGB24**: the
  decoder converts YCbCr to 24-bit bottom-up BGR for it.
- `SetMediaType` (`0x00499ac0`): picks the first texture format the device
  takes from X8R8G8B8, A8R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4,
  X4R4G4B4; makes the texture size the picture's, adjusted to what the card
  allows (`AdjustTextureDimensions`), and cuts the picture into up to 8
  tiles of that size, each a pair of textures (system memory, written by the
  CPU; default pool, drawn). Reads the back buffer's size.
- `DoRenderSample` (`0x00499d30`, on DirectShow's streaming thread): copies
  the sample into the system textures tile by tile (24 -> 32 bit keeping a
  stray byte as alpha, or 24 -> 16 bit with the format's shifts), then
  `BeginScene`, depth off, alpha blending off, alpha test off, FVF `0x1c4`,
  one screen quad per tile scaled to the whole back buffer (`rhw` 2, white
  diffuse; the tiles' rows are bottom-up, so the top quads show the last
  tile row and V runs 1 -> 0), `EndScene`, the renderer's present slot, and
  only **then** `UpdateTexture` system -> default. So each present shows the
  previous sample's picture: one picture of latency, invisible in practice.
  DirectShow's renderer base class schedules samples against the graph's
  reference clock (the audio renderer's), so sound and pictures stay in
  step; late samples are dropped by the base class's quality control.
- `ClearMovieTextures` (`0x0049a210`) zeroes the textures before `Run`.

Sound: entirely DirectShow's: the DirectSound renderer filter opens its own
DirectSound object (the game has shut its own audio service down), plays the
decoded PCM and provides the graph clock.

## 3. The seam (`platform/host/hostmovie.h`)

DirectShow pushes samples from its own threads and owns the clock, so it
cannot sit under a pull-style "give me the next frame" interface without
rewriting how it is used. The seam is therefore at **`PlayMpegMovie`**, with
a pull decoder interface underneath for the portable side:

| Build | `PlayMpegMovie` | Decoder |
| --- | --- | --- |
| matching VC6 build | retail's DirectShow graph (unchanged) | - |
| portable, Windows without SDL (`LR2_HOST_MOVIE_DSHOW` = 1, the default) | the same DirectShow graph; its renderer draws through `HostRenderD3D8Device` | - |
| portable, everything else (`LR2_HOST_MOVIE_DSHOW` = 0) | `video/movieportable.cpp`, the portable player | `hostmovie.h` backend |

`video/moviedirectshow.cpp`, `moviefilter.cpp` and `moviefactoryglue.cpp`
are wrapped in `#if !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW`, so builds
without DirectShow compile them empty (no `streams.h` needed). The callers
(`MoviePlayerPlay`, `PlayStartupMovies`, state 8) do not change.

The decoder interface:

```cpp
HostMovie* HostMovieOpen(const LegoChar* p_path);            // NULL: skip the movie
void HostMovieGetInfo(HostMovie*, HostMovieInfo*);             // size, picture rate x1000, sound rate/channels
LegoBool32 HostMovieDecodeVideo(HostMovie*, LegoU32* p_pixels, LegoS32 p_pitch, LegoU32* p_timeMs);
LegoU32 HostMovieDecodeAudio(HostMovie*, LegoS16* p_samples, LegoU32 p_frames);
void HostMovieClose(HostMovie*);
```

Pictures come out as `LegoU32` values `0xffRRGGBB`, top row first (values,
not bytes, so the same on a big-endian host); sound as interleaved 16-bit
samples in the host's byte order.

Backends (`hostconfig.h`):

| Switch | File | What |
| --- | --- | --- |
| `LR2_HOST_MOVIE_PLMPEG` = 1 | `hostmovieplmpeg.cpp` | pl_mpeg (section 4); compile-checked against `port/plmpeg-stub/pl_mpeg.h` until the real header is added |
| `LR2_HOST_MOVIE_RAW` = 1 | `hostmovieraw.cpp` | test backend: pictures and sound decoded beforehand by `tools/fork/movietool.py decode` (section 5) |
| neither | `hostmovienull.cpp` | no decoder: every open fails, every movie is skipped, as `/nomovies` (the audio shut-down/restart around the movies still happens) |

The portable player (`video/movieportable.cpp`, fork code):

- **Pictures:** the same tiling as `SetMediaType` (retail's format order,
  `AdjustTextureDimensions`, system + default textures, up to 8 tiles) on
  the render device interface (`hostrender.h`, stage 5): copy into the
  system textures (`GetSurfaceLevel` + `LockRect`), `UpdateTexture`, then
  draw with retail's states and present through the renderer's present
  slot. The tiles hold the picture top row first, so the quads are not
  flipped; no picture of latency.
- **Sound:** its own `HostAudio` device (as DirectShow's renderer had its
  own DirectSound object; the game's is shut down around movies), a primary
  buffer set to the movie's format, and a one-second looping 16-bit buffer
  (`DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS`) started half full and
  refilled behind the play cursor every loop (an eighth of a second kept
  free); after the decoder's last sample it writes silence until the last
  real sample has been heard.
- **Clock:** the bytes played (from the play cursor) while there is sound;
  the host clock (`HostReadMilliseconds`), continuing from the sound's time,
  after it or without it. A picture is shown when its time comes; pictures
  more than one picture late are decoded and dropped.
- **Skip and end:** the movie ends when pictures and sound are both done,
  on Escape when skipping is allowed (or "fol"), checked like retail
  (`HostGetAsyncKeyState(VK_ESCAPE)` bit 0, cleared once at the start; the
  SDL2 backend now answers `VK_ESCAPE` too), or when a `WM_QUIT` arrives.
- **Window messages:** unlike retail, the loop hands the window's messages
  to the game's window procedure (`HostPeekMessage` / `HostDispatchMessage`)
  every few milliseconds, so the window stays responsive (an SDL2 window
  must be pumped anyway). A `WM_QUIT` is posted again for the main loop and
  ends the movie (and the next ones at once).
- A movie that cannot be opened, or has neither usable pictures nor sound,
  returns at once; pictures without a sound device play on the host clock.

## 4. The portable decoder: pl_mpeg

Recommended: **pl_mpeg** by Dominic Szablewski
(`https://github.com/phoboslab/pl_mpeg`, file `pl_mpeg.h`), **MIT licence**
(compatible with this repository's LGPL-3.0; keep its notice, as
`3rdparty/` does for Ogg/Vorbis). One C header of a few thousand lines with
no dependencies, decoding exactly this format: MPEG-1 system stream demuxer,
MPEG-1 video (I, P, B pictures), MPEG-1 Layer II audio. It reads through a
load callback, so `hostmovieplmpeg.cpp` streams the file through the host
file functions (never more than a ring buffer in memory: these files are up
to 55 MB and the Wii has 88 MB in all).

**Added (2026-12-04, with the user's approval):** `3rdparty/pl_mpeg/pl_mpeg.h`,
pinned to commit `c871f2be`, SHA-256 in `3rdparty/README.md`.
`tools/fork/portable_check.py` now compiles the backend against it (GCC
big-endian and clang-cl: OK; the backend needed `<stdio.h>` because the real
header names `FILE`). `tools/fork/plmpeg_check.c` decodes a movie with it
and compares against ffmpeg's frames and samples (`movietool.py decode`).
Result on the three splashes (100-300 frames each): video mean difference
0.2-0.6 levels of 255, largest single pixel 16 (IDCT rounding); audio
correlation 0.9997 (LEGO) and 0.9967 (LR2) at -0.3 / -0.9 dB; the ATD splash
has a silent track. Not yet run in game through `hostmovieplmpeg.cpp` (needs
a portable build with `LR2_HOST_MOVIE_PLMPEG=1`, which VC6 cannot compile:
pl_mpeg is C99). To build with it: After adding it: build with
`LR2_HOST_MOVIE_PLMPEG=1` (and `LR2_HOST_MOVIE_DSHOW=0` on Windows) and the
folder on the include path; the backend compiles pl_mpeg's implementation
itself (`PL_MPEG_IMPLEMENTATION`) unless `LR2_PLMPEG_EXTERNAL_IMPLEMENTATION`
is set. The API subset used is in the stand-in header; if a function's
signature differs in the version taken (older releases had
`plm_set_audio_enabled(plm, enabled, stream)`), the compile shows it.
pl_mpeg is C99; GCC/Clang compile it as C++ too. VC6 would need a
`stdint.h` and may not take it, but VC6 builds use DirectShow anyway.

Alternatives considered:

| Option | Licence | Size | Verdict |
| --- | --- | --- | --- |
| pl_mpeg | MIT | 1 header | **chosen**: exactly this format, streams, no dependencies |
| FFmpeg (libavformat + libavcodec) | LGPL 2.1+ | very large | desktop only at best; far too big for the Wii, a build system of its own |
| libmpeg2 (video) + libmad/kjmp2 (audio) + own demuxer | GPL-2 (libmpeg2, libmad) / kjmp2 permissive | medium | GPL-2-only parts cannot go into an LGPL-3 tree; three pieces instead of one |
| our own decoder | ours | ~2,500 lines | possible (all in ISO 11172-2/-3), but needs the standard's tables (video VLCs, Layer II allocation tables, the 512-tap synthesis window) and weeks of testing; no reason while pl_mpeg exists |
| re-encode the movies (e.g. to Theora, or to a console format) | - | - | changes the user's data; the port must play the original CD |

Wii notes (to check on real hardware; nothing here has run on a Wii):

- CPU: the Broadway at 729 MHz decoding 512x384 MPEG-1 at 25-30 pictures
  per second plus MP2 is plausible for pl_mpeg's plain C (players of
  MPEG-1 existed on far slower machines), but the YCbCr -> RGB conversion
  of every pixel on the CPU is a large part of the cost. A Wii player
  should hand the three planes to GX instead (`plm_frame_t` has `y`, `cb`,
  `cr`: three I8 textures, the conversion in TEV stages), which needs a
  second picture call in `hostmovie.h` (planes instead of RGB values) and a
  GX path in the player; the RGB call stays for the GL backend.
- Memory: the ring buffer (128 KB), pl_mpeg's three reference pictures
  (about 0.9 MB), the RGB picture (768 KB) and the textures.
- Sound: 44100/48000 Hz through the software mixer to AX at 32000 Hz
  (stage 4's plan); MP2 decode is cheap.
- Files: the CD is not readable by homebrew; the movies have to be copied to
  SD/USB with the other data.

## 5. Testing the player without a decoder in the tree

`hostmovieraw.cpp` (`LR2_HOST_MOVIE_RAW=1`) reads movies decoded beforehand
with an ffmpeg that is already installed on the PC (a test tool, not part
of the build):

```sh
python tools/fork/movietool.py decode --out <folder> --ffmpeg <ffmpeg.exe> \
    --seconds 20 "V:/install/Game Data/Movies/LEGO splash.mpg" ...
```

writes `<name>.info` (`width height fps*1000 rate channels`), `<name>.bgra`
and `<name>.s16`. The game finds them in `%LR2_MOVIE_RAW_DIR%`, or in
`lr2-movies` inside its TEMP folder (the test runners give each run its own
TEMP; a junction to the folder is enough).

Results (2026-12-03, VC6 portable build `/DLR2_PORTABLE
/DLR2_HOST_MOVIE_DSHOW=0 /DLR2_HOST_MOVIE_RAW=1`, windowed in the
background with the test hooks, the three splashes decoded, LR2 splash cut
to 20 s):

- Pictures (Direct3D 8 backend): the window grabbed with `PrintWindow`
  every 1-3 s and matched against every decoded picture of the three
  movies (32x24 luminance grid): each grab matches the expected movie, the
  right way up (the upside-down picture's error is 2-10 times larger), colours within 1-3
  levels; the movie time advances with the wall clock (LR2 splash: 16.0 s
  of grabs = 16.0 s of movie). The menu came at 48 s, as 19.6 + 4 + 20 s of
  movies predict.
- Sound (the software mixer with `LR2_AUDIO_CAPTURE`; each movie's device
  gets its own file, `<name>-n.wav`): the captures last 19.60, 3.99 and
  20.04 s, and their loudness envelopes (50 ms windows) match the decoded
  tracks with r = 0.998 / 0.998 (LEGO splash, left / right, 48000 Hz
  resampled to 44100) and 0.980 / 0.982 (LR2 splash), at lag 0, at the
  same level (0.00 dB). ATD splash's track is silent.
- The same grabs of the DirectShow exe (matching build) and of the default
  portable build (DirectShow) match ffmpeg's pictures as closely (colour
  within 1-2 levels); DirectShow's start is 4-5 s later on this PC (graph
  building with the installed filters). DirectShow's grabs freeze after 5 s
  (the window is "not responding", section 2); the portable player's do
  not.
- Null backend: with movies on, the menu came at 7 s, as with `/nomovies`.

Not tested then: Escape skipping in game (needs real key presses in the
foreground: the test hooks' key scripts feed DirectInput, not
`GetAsyncKeyState`); the world movies (same code path); pl_mpeg itself (not
in the tree); SDL2 and OpenGL (not on this PC); the Wii.

Stage 7b (2026-12-05, the SDL2 + GL + pl_mpeg build of stage 7a): Escape
skipping works with real SDL key events (`LR2_SDL_EVENTS`, Escape every 4
s: menu at 29 s instead of about 110 s). The player now reports each
picture to the test hooks (captures during movies; `/exitafter` ends at
once). Closing the window or SDL_QUIT during a movie corrupted the heap
(0xc0000374): the player dispatched WM_CLOSE, whose handler shuts the
game's services down and destroys the window under the movie; WM_CLOSE and
WM_QUIT now end the movie and stay queued for the main loop (exit 0).

Once pl_mpeg is added, the planned unit test (`tests/`): decode pictures of
the real movies (read only, from the CD/install path) with the backend and
compare them with ffmpeg's (`movietool.py decode`) and with pictures grabbed
from the DirectShow build: near-identical, not bit-exact (the decoders'
inverse DCTs and colour conversions differ slightly; a PSNR threshold,
about 35-40 dB, to be set from the first measurements), and the sound
against ffmpeg's decode (equal apart from rounding).
