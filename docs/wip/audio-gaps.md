# Audio gaps (2026-12-02)

Drafted from the retail disassembly; compile-checked only, not run.

## Done

- **3D sound listener never moved** (`0x004f03b0`, now
  `UpdateThreeDimensionalListener`). The 3D provider's per-frame slot 0x1c was
  a no-op, so in the "3D sound" quality mode the DirectSound listener stayed at
  the world origin while every 3D buffer was placed at real world positions
  (non-positional sounds are placed on the player's object). Result: sounds
  attenuated by distance from the origin and panned wrongly. It now copies the
  first audio listener's position, velocity and orientation and commits.
  Helper `HasAudioListeners` (`0x004b0f90`).
- 3D provider setup (`0x004ef9d0`) called `SetDistanceFactor(0.75)`; retail
  slot 0x30 is `SetDopplerFactor(0.75)`. A failed listener query was a fatal
  error in the rebuild; retail only prints it (`ReportDirectSoundError`).
- DirectSound error text (`0x00503180` `GetDirectSoundErrorText`) and
  `0x005032f0` `ReportDirectSoundError` (debug print `msg:0xCODE:text`), new
  file `src/audio/output/directsounderror.cpp`.
- 3D provider frequency slot uses retail's own `0x004efe80` (no read-back,
  fatal on failure) instead of the stereo one.
- Provider destructors `0x004ef970`/`0x004ef990` (3D) and
  `0x004f0510`/`0x004f0530` (stereo) replace inline copies in the tables.

- **Digital music was silent.** `StartControllerMusic` always selects the
  digital path (`game data\music\<world>.<track>`, MS-ADPCM WAV files on the
  disc), but `PlayCdTrack` returned early on it, `StopCdTrack` (`0x004eed90`)
  was a no-op and the streaming controller was never created. Drafted:
  `StartDigitalMusicTrack` `0x004ef3b0`, `StopDigitalMusic` `0x004ef520`,
  `ReleaseDigitalMusic` `0x004ef5c0`, `StopAndReleaseAudioMusic` `0x004eec30`,
  `AudioService::StopCdTrack` `0x004eed90`, and the controller's constructor
  `0x004f13e0`, worker thread `0x004f1320`/`0x004f1340`, `Shutdown`
  `0x004f1470`, `OpenWaveFile` `0x004f14e0`, `CloseWaveFile` `0x004f1800`,
  `Reopen` `0x004f1d10`. `0x004f1310` (static initialiser storing 2*pi to
  `0x006e4808`, never read) is left out.
- AudioService destructor: the table's slot 0 only called `Shutdown`; now
  `DeleteAudioService` `0x004af410` / `DestructAudioService` `0x004af430` as
  retail (release sources `0x004b0300`, channels `0x004b07e0`, music, backend).
- Audio channel helpers `0x004b0800` (find by name), `0x004b0870` (find
  free), `0x004b09b0` (build ".aif" name). Retail **lowercases** the name
  (`_strlwr`); the rebuild uppercased it. A failed load now frees the
  channel as retail does.
- The music ADPCM decoder (`0x004f1d70`) was wrong: it scaled each code by
  the *adapted* step and rotated the two history samples the wrong way, which
  would have produced noise once music streamed. Rewritten from the retail
  code (spread nibbles into the PCM buffer, decode in place, standard MS-ADPCM
  with the old step). `UpdatePlaybackBuffer` now ignores the Unlock result as
  retail does. Checked against `game data\music\menu.1` (stereo 22050 Hz,
  block 1024, 1012 samples per block).
- Ogg helpers `0x00503580`, `0x005038a0`, `0x00504aa0`, `0x00505010` are
  libvorbis/libogg internals (`_vds_shared_init`, `ilog2`,
  `ogg_sync_pageseek`, `_packetout`); added to
  `reccmp/xiph-library-candidates.csv`, evidence in
  `docs/work-xiph-decoder.md`. The linked library already provides them.
- `World::InitialiseObject` is retail `0x004e63b0` (the inventory entry
  `0x004e63a0` is a 2*pi static initialiser in front of it). Drafted as
  `InitializeWorldBase` in `legoworld.cpp`, not wired: it sits only in the
  intermediate base table `0x00534b18`, which LegoWorld's constructor replaces,
  so retail never runs it (it would also overwrite its own return address by
  reading a 0x20-byte header into a 0x18-byte local).
- Network `0x004942f0`/`0x00494330`/`0x00494370` are the LAN multiplayer
  "send me your car / character / state" requests (message 0x29, part 1/2/4)
  used only by `PrepareNetworkGame` `0x004949a0`. Drafted all four
  (`RequestNetworkPlayerCar/Character/State`; `PrepareNetworkGame` was a
  fatal placeholder). The rest of the network game path
  (`SendNetworkPlayer*`, `BeginNetworkGame`, `ProcessNetworkMessages`, ...)
  is still placeholders that stop the game, so this is not reachable in play.
- **3D sound buffers failed to create** (`0x004efb20`): the draft asked for
  `DS3DALG_HRTF_FULL`; retail asks for `DS3DALG_NO_VIRTUALIZATION`. Without
  HRTF support DirectSound answers HRTF requests with the success code
  `DS_NO_VIRTUALIZATION`, which the draft's `!= DS_OK` check treated as a
  failure, so in 3D mode sounds had no buffer. 3D buffer position, velocity
  and distance updates now use `DS3D_DEFERRED` like retail (committed by the
  listener update each frame).
- **Stereo panning was centred** (`0x004f0730`): the draft passed the -1..1
  pan value to `SetPan`; retail uses `x * |x| * 10000`.

## Left / not checked

- Other low-scoring audio drafts were not compared in full:
  `ProcessAudioSourceFrames` 0x004af980, `AddAudioSource` 0x004aff40,
  `FindAudioSource` 0x004b0220, `InitializeAudioSourceRecordFields`
  0x004b03b0, the commentary functions 0x004ee700-0x004eead0,
  `CheckAudioMediaResult` 0x004ef630, `PlayCdTrack`'s CD branch.
- The 3D buffer copy always goes through `ConvertBigEndianPcm` in retail;
  the draft branches on the AIFF format instead (same result as long as the
  parser reports 0 bits for WAV data).
- Nothing here has been built in full, linked or run.
