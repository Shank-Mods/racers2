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

## Found, not yet done

- **Digital music is silent.** `StartControllerMusic` always selects the
  digital path (`game data\music\<world>.<track>`, MS-ADPCM WAV files), but
  `PlayCdTrack` returned early on it and `StopCdTrack` (`0x004eed90`) was a
  no-op. The streaming controller is never created (`0x004ef3b0`,
  `0x004f13e0`, thread `0x004f1320`/`0x004f1340`, file open `0x004f14e0`).
