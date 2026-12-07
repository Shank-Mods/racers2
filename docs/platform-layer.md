# The platform layer: design for the source port

Written 2026-12-03. Status and next steps: `docs/wip/platform-layer.md`.
Background: `docs/porting.md` (the `LR2_PORTABLE` / `LR2_MSVC_X86_TRICKS`
scheme for compiler tricks), `docs/roadmap.md`.

The end goal is a portable, moddable source port: first target in mind the
Wii (PowerPC, devkitPPC), also Linux, macOS and the Steam Deck. The game
code is already plain C++98 that compiles with other compilers
(`docs/porting.md`). What still ties it to Windows is the operating system and
DirectX: this page lists every such place, groups them, and describes the
layer that replaces them, one subsystem at a time, without changing the
retail-matching Windows build.

## 1. Inventory: where the game touches the OS and hardware

Counted on 2026-12-03 (branch work/thiscall-windows at 93cf67dc) with a
scanner over `LEGO Racers 2/src` (calls of Win32 functions and of DirectX
COM methods, per file and per enclosing function; numbers are call sites,
approximate where a method name is shared, e.g. `Release`, `Lock`).

| Subsystem | Call sites | Files | Where | Seam (the game class everything goes through) |
| --- | ---: | ---: | --- | --- |
| Direct3D 8 + D3DX | ~300 | 51 (45 in `render/`) | device, textures, vertex/index buffers, render and texture-stage states, transforms, lights, draw calls, present | `DisplayRenderer` (`render/core/renderer.h`); states through `SetCachedRenderState` / `SetCachedTextureStageState` (`render/resources/renderercache.cpp`); buffers through `RendererVertexBuffer` / `RendererIndexBuffer` dispatch tables |
| DirectSound 8 | ~116 | 14, all in `audio/` | device, mono/stereo/3D buffers, 3D listener, streamed music (MS-ADPCM) and commentary (Ogg Vorbis) | `AudioService` plus three output-provider dispatch tables (mono, stereo, 3D: `audio/output/audiooutputdispatch.cpp`) |
| DirectInput 8 | ~66 | 9, all in `input/` | keyboard, mouse, joysticks, force feedback effects | `InputDeviceService` and `KeyboardInputDevice` / `MouseInputDevice` / `JoystickInputDevice`; polled by `InputControllerManager` on a timer |
| DirectShow | ~34 + `STRMBASE.LIB` | 3 in `video/` | intro movies (MPEG-1) drawn into a texture | `PlayMpegMovie`, `MovieTextureRenderer` |
| DirectPlay 8 | ~25 | 2 | the cut network mode | `ControllerRecordingService` behind a 34-slot service table |
| Win32 window, messages, dialogs | ~68 | 17 | window class and creation, message loop, focus, cursor, the settings dialog, display-mode changes | `RunGameInstance` (`core/runtime/gameentry.cpp`), `GameWindow` / `NativeWindow` (`platform/window/`), `ApplicationSettingsDialogProc` |
| Win32 files | ~75 (46 in game code; the rest in fork test/debug logging) | 17 | game data, saves, config, music/commentary streams, screenshots, debug logs | `WinFile` / `FileManager` (`io/files/`), `PathExists`, `GetPathDriveKind` |
| User folder | 2 | 1 | `SHGetFolderPath(CSIDL_PERSONAL)` + `Games\LEGO Racers 2` | `GameController::BuildUserDataPath` |
| Registry | 12 | 3 | language, media path, hidden rendering options | `GameController::AccessGameLanguagePreference`, `GetRegistryMediaPath`, the settings dialog |
| Clock and timers | ~36 | 9 | `timeGetTime`, `QueryPerformanceCounter`, `rdtsc`, `Sleep`, multimedia timer (input polling), timer resolution | `SystemClock` (`platform/timing/systemclock.cpp`), `MultimediaTimerService` |
| Threads and locks | ~26 | 5 | music streaming thread and its event, the input poll mutex, interlocked flags | `DigitalMusicController`, `MultimediaTimerService`, `SystemClock` |
| Message boxes | 2 | 2 | error dialogs | `ShowDiagnosticDialog` (`core/debug/diagnostics.cpp`) |
| Process and system | ~28 | 9 | COM start-up, memory status, command line, `IsBadReadPtr` | `RunGameInstance`, the game's own diagnostics |

Not counted above, but Windows-only too: the fork's in-game test hooks
(`core/debug/forktesthooks.cpp`: about 50 Win32 calls: import patching, log
files, back-buffer capture), which the tests rely on (section 7).

The seams are good: DirectX never leaks far. Direct3D types appear outside
`render/` in only 9 game files (light colour structures in `scene/lighting`,
the menu previews, `racemanager.cpp`); DirectSound and DirectInput not at all
outside `audio/` and `input/`. The game talks to `DisplayRenderer`,
`AudioService` and `InputDeviceService`, not to DirectX.

What else a port must handle, beyond these calls:

- **Byte order.** Every data file (models, textures, tracks, saves) is read
  by casting a buffer to a structure, little-endian. A big-endian target
  (the Wii) swaps on load: in the readers (`io/files`, model/texture/terrain
  loaders), never by changing the structures. Formats and loaders:
  `docs/data-formats.md`.
- **Paths.** The game writes `Data\Menus\...` with backslashes and the data
  files' names do not always have the case the game asks for. The host layer
  converts (section 3).
- **Pointer size** (64-bit desktop only; the Wii is 32-bit): pointers kept in
  `LegoU32` fields and table words; see `docs/porting.md`.
- **Floating point:** x87 at 24-bit precision; SSE/PowerPC single precision
  gives the same results in practice (`docs/porting.md`).

## 2. The design

One small interface per subsystem, with one backend per system. The game
classes listed as seams above call the interface; nothing else does.

| Interface | Header | Replaces | Backends |
| --- | --- | --- | --- |
| Clock | `platform/host/hostclock.h` | `timeGetTime`, `QueryPerformance*`, `rdtsc`, `Sleep`, `SetPriorityClass`, timer resolution | Win32 / POSIX / generic (done) |
| Threads | `platform/host/hostthread.h` | threads, recursive and named locks, auto-reset events, atomics, periodic timers | Win32 / POSIX / generic (done) |
| Files | `platform/host/hostfile.h` | `CreateFile`..., `FindFirstFile`, `CreateDirectory`, `GetDriveType`, `GetTempPath`, `SHGetFolderPath` | Win32 / C stdio (done) |
| Window and app | `platform/host/hostapp.h` | window, message loop, focus/activation, cursor, message boxes, the options dialog, single instance, COM and crash filter, current folder, memory size | Win32 (done), SDL2 (skeleton, compile-checked) |
| Settings | `platform/host/hostsettings.h` | the registry (`RegCreateKeyEx`, `RegQueryValueEx`, `RegSetValueEx`) | registry on Windows, `settings.ini` elsewhere (done) |
| Input | `platform/host/hostinput.h` | DirectInput devices and force feedback | DirectInput (done), SDL2 (keyboard, mouse, game controllers, rumble, hot-plug; compile-checked), WPAD/PAD on the Wii (planned) |
| Audio | `platform/host/hostaudio.h` | DirectSound buffers, 3D, streaming notifications, the MCI CD player | DirectSound (done), software mixer with SDL2 output (compile-checked; run in game on Windows with a WAV-capture output), AX on the Wii (planned) |
| Render device | `platform/host/hostrender.h` | Direct3D 8 | Direct3D 8 (done), OpenGL 2.1 / GLES 2 (skeleton, compile-checked), GX on the Wii (planned); `docs/renderer-port.md` |
| Movies | `platform/host/hostmovie.h` | DirectShow | DirectShow itself on Windows (done); elsewhere the portable player over a decoder: pl_mpeg (written, compile-checked; the library needs a download), a pre-decoded test decoder, none (done); `docs/movie-port.md` |
| Network transport | (stage 7, with the network mode) | DirectPlay 8 | DirectPlay, plain UDP sockets |

Style: plain functions and opaque handles (`HostFile*`, `HostMutex*`), C++98,
no exceptions, no STL, no virtual interfaces. A backend is chosen when
compiling (`platform/host/hostconfig.h`: `LR2_HOST_WIN32`, `LR2_HOST_POSIX`,
`LR2_HOST_GENERIC`; `LR2_HOST_SDL` for the window and app, `LR2_HOST_SETTINGS_FILE`
for the settings; later `LR2_HOST_WII`), not at run time:
there is only ever one, and the console toolchains strip what is not used.

### How the matching build stays matching

`util/portable.h` defines `LR2_PLATFORM_LAYER`: 0 in the retail-matching VC6
build, 1 in every portable build (VC6 with `/DLR2_PORTABLE`, any other
compiler or CPU), overridable on the command line. Each call site keeps
retail's Win32/DirectX call in the `#else` branch, untouched:

```cpp
#if LR2_PLATFORM_LAYER
	DWORD now = HostReadMilliseconds();
#else
	DWORD now = timeGetTime();
#endif
```

The rules that keep VC6's output identical:

- Retail's code stays in the `#else` branch character for character; the
  `#if` branch is new code, never a "cleaned up" copy of the `#else`.
- Header types that change go through a typedef that is retail's type in the
  matching build (`WinFileHandle` = `HANDLE`, `MultimediaMutex` = `HANDLE`,
  `MultimediaTimerId` = `MMRESULT`, `SystemClockU64` = `unsigned __int64`):
  same layout, same mangled names, same code.
- But new declarations in a widely included header can still move VC6's
  code: nine typedefs added to `audioservice.h` (stage 4) swapped two
  loads in `effectexplosions.obj`, which only includes it. VC6's register
  choice depends on the compiler's symbol tables, not only on the code. In
  such headers the matching build gets **macros** for the new names
  (`audio/output/audiohandles.h`), which declare nothing; and, as before,
  `portable.h` rather than `types.h` (which adds a static initialiser).
  objcmp finds these at once.
- The backends (`src/platform/host/*.cpp`) are wrapped whole in
  `#if LR2_PLATFORM_LAYER && LR2_HOST_...`; in the matching build they are
  empty objects at the end of `sources.txt`.
- Every step is checked with `tools/fork/objcmp.py` (every object's code and
  data unchanged) and `tools/compare.py` (exact count and every function's
  score unchanged).

The Windows backend of each interface makes exactly retail's calls with
retail's arguments (same share modes, the same `SHGetFolderPathA` and
`CreateMutexA`/`OpenMutexA` imports), so a portable Windows build behaves
like the matching one and the test hooks, which patch those imports, keep
working.

### Why not route the matching build through the layer too

It would change retail's instructions (every `call [__imp__timeGetTime]`
would become a call of a game function), lose the byte match and the
evidence it gives. Keeping both paths costs one `#if` per call site; the
call sites are few (section 1) because the seams are narrow.

### Headers: `hostwintypes.h`

The game's own interfaces use Win32 scalar types (`BOOL`, `DWORD`, `LPCSTR`,
`HANDLE`). `platform/host/hostwintypes.h` is `<windows.h>` on Windows and
defines just those names elsewhere (no functions, so a missed Win32 call is a
compile error, not a silent stand-in). Headers that only need the types
include it instead of `<windows.h>` in portable builds; each converted header
lets more units compile on a non-Windows compiler (the avr32 check went from
176 to 193 units in stage 1).

### Window and app (stage 2)

The game's window procedure (`GameWindowProc`), its application dispatch
slots (`m_windowMessage`, `m_dispatchMessage`) and the loop in
`RunGameInstance` keep Win32's vocabulary: `HWND`, `MSG`, `WM_*`. Rather
than invent a new event type that every one of those would translate,
`hostapp.h` keeps it, and `hostwintypes.h` defines those types and the
handful of message numbers on non-Windows compilers. A backend:

- hands out the main window as an opaque `HWND` (Win32: the real one; SDL2:
  the `SDL_Window` pointer), which the game stores in `g_mainWindow`;
- delivers its own events as the few messages the game reads: `WM_CLOSE`,
  `WM_DESTROY` (sent by `HostDestroyWindow`), `WM_ACTIVATEAPP` and
  `WM_ACTIVATE` (focus), `WM_SIZE` (minimise/restore), `WM_CHAR` (the
  name entry), `WM_QUIT`;
- answers the state queries the game makes each frame: active window and
  minimised (BeginScene draws nothing otherwise; `/renderinactive`).

The Win32 backend (`hostappwin32.cpp`) is the original calls with the
original arguments (window class, styles `0x00cb0000`/`0x300` or a topmost
popup, `AdjustWindowRectEx`, the editor's "static" child, the hide /
foreground / focus / show sequence, the "Saracen II" mutex and `FindWindow`,
the quiet crash filter, `CoInitializeEx`), so the portable Windows build
behaves as the matching one and the fork's test hooks keep working.

SDL2 skeleton (`hostappsdl.cpp`, `LR2_HOST_SDL=1`), not yet built against
the real SDL2 (none on the development PC):

- one window, created hidden and shown by `HostShowMainWindow`; fullscreen
  is `SDL_WINDOW_FULLSCREEN_DESKTOP` for now. The render stage adds
  `SDL_WINDOW_OPENGL` and the mode switch.
- events: quit / window close -> `WM_CLOSE` (once), focus gained/lost ->
  `WM_ACTIVATE` + `WM_ACTIVATEAPP`, minimised/restored -> `WM_SIZE`, text
  input (UTF-8, Latin-1 characters only) -> `WM_CHAR`; F10 (screenshot)
  through `HostGetAsyncKeyState`. Keyboard, mouse and controllers: the
  input backend, fed from the same pump (stage 3, below).
- no single-instance lock, no child view (development mode draws into the
  main window), no options dialog (`/options` returns at once; the values
  stay as the settings store has them), message boxes through
  `SDL_ShowMessageBox`.
- on Windows an SDL2 build would still render through Direct3D 8, which
  needs the real `HWND` (`SDL_GetWindowWMInfo`) and SDL2's `SDL_main`;
  neither is done: SDL2 is meant for the non-Windows builds.
- building: `-DLR2_HOST_SDL=1`, SDL2's include folder (`SDL.h` is included
  as `<SDL.h>`, as `sdl2-config --cflags` sets it up) and `-lSDL2`; off
  Windows `bootstrap.cpp` provides `main`, which joins the arguments into
  the command line the game parses.

Settings (`hostsettings.h`): retail keeps the language (user), the CD and
movie paths and the hidden rendering options (machine) in the registry.
The Windows backend keeps the registry (same keys, `KEY_ALL_ACCESS`, so a
machine key still fails without administrator rights, as in retail);
`hostsettingsfile.cpp` keeps them in `settings.ini` in the user folder
(`[HKCU\...]` / `[HKLM\...]` sections named after the keys, decimal
numbers, case-insensitive names; `LR2_SETTINGS_FILE` names another file).
It goes through `hostfile.h`, so it works on every file backend. The port
adds one key of its own: `FrameCap` in the user group (`vsync`, a number
of frames a second, or `off`; the GL backend's frame pacing,
`docs/renderer-port.md` 3.11).

### Input (stage 3)

The game's input records are DirectInput's: `KeyboardInputDevice` keeps the
256-byte state indexed by DIK scan code, `MouseInputDevice` a
`DIMOUSESTATE`, `JoystickInputDevice` a `DIJOYSTATE` with `DIDEVCAPS`, axis
ranges set with `DIPROP_RANGE` and seven force-feedback effects built as
`DIEFFECT` descriptions (`input/feedback/joystickparams.cpp`,
`joystickperiodic.cpp`). The saved key bindings (`GameSave`, `LR2.cfg`),
the binding menus and the fork's key scripts all use DIK numbers. So, as in
stage 2, the interface keeps the vocabulary:

- `platform/host/hostinput.h` is DirectInput 8's subset as functions on
  three opaque handles (`HostInput`, `HostInputDevice`, `HostInputEffect`):
  create, enumerate devices and objects, data format, cooperative level,
  capabilities, device info, properties, acquire/unacquire/poll, read the
  state, force-feedback state and commands, create/set/stop/unload/release
  effects. Each game call site is a one-for-one translation of retail's call.
- `platform/host/hostinputtypes.h` is `<dinput.h>` (through `directx8.h`) on
  Windows; elsewhere it defines the same records with the same layout, the
  constants, `HRESULT` codes and the DIK numbers, and declares the GUIDs and
  the two predefined formats (`hostinputcommon.cpp` defines them with
  DirectInput's values).
- The game headers keep the records; the handle members are typedefs
  (`input/devices/inputhandles.h`: `InputDeviceHandle` is
  `LPDIRECTINPUTDEVICE8A` in the matching build, `HostInputDevice*`
  otherwise; same size, same layout).
- Backends: `hostinputdinput.cpp` (Windows without SDL: DirectInput itself,
  retail's calls with retail's arguments) and `hostinputsdl.cpp`
  (`LR2_HOST_SDL`). Shared, backend-neutral: `hostinputcommon.cpp` (the
  scancode table, the controller-to-`DIJOYSTATE` mapping), which a Wii
  backend reuses.
- `SetForegroundWindow` (joystick start-up and shut-down) and
  `SetActiveWindow` (input start-up) are `HostSetForegroundWindow` /
  `HostSetActiveWindow` in `hostapp.h`.

The fork's `/inputscript` hook sits in the keyboard-read bridge
(`InvokeKeyboardReadState`, `input/service/inputruntime.cpp`), after
`KeyboardInputDevice::ReadState`, whichever backend filled the state: it
works unchanged in every build.

**SDL2 backend.** SDL delivers events on the main thread (the stage-2 pump
in `hostappsdl.cpp` hands every event to `HostSdlInputEvent`); the game
reads its devices on the input timer thread; one lock guards the state in
between. It answers the game's calls as DirectInput does:

- Foreground devices (`DISCL_FOREGROUND`, all three) cannot be acquired
  without the keyboard focus and lose acquisition when the window loses it,
  so with the window in the background the keyboard reads fail and the game
  clears its keys, as with DirectInput. Acquiring an acquired device answers
  `DI_NOEFFECT`, reading an unacquired one `DIERR_NOTACQUIRED`.
- Keyboard: `SDL_KEYDOWN`/`SDL_KEYUP` by scancode, through
  `HostInputUsbKeyToDik` (SDL2's scancodes are the USB HID keyboard usages)
  into the 256-byte state (0x80 = down).
- Mouse: relative motion and wheel (120 per notch, flipped wheels
  corrected) summed between reads and cleared by each read; buttons left,
  right, middle, X1 as buttons 0-3. Motion stops at the screen edge (no
  relative mouse mode: the cursor is not captured).
- Controllers: every `SDL_GameController` is a `DI8DEVCLASS_GAMECTRL`
  device (`DI8DEVTYPE_GAMEPAD`, its SDL name), with 5 axes, 14 buttons and
  one POV, read as in the table below. Ranges: `DIPROP_RANGE` per axis
  offset or for the device (the game asks for -255..255), DirectInput's
  0..65535 until then.
- Hot-plug: up to 8 slots. Unplugging a pad makes its slot detached
  (`DIDC_ATTACHED` clear: the game zeroes the joystick state; reads fail);
  a pad plugged in takes the first slot that had a pad before, else a new
  slot. So a pad can be re-plugged or swapped during play. The game itself
  lists its devices once, at start-up: a pad first connected later is
  opened but the game does not see it until the next start.
- Force feedback: a pad that accepts `SDL_GameControllerRumble` reports
  `DIDC_FORCEFEEDBACK` and X/Y as actuators (the game then makes its seven
  effects with two axes). Constant forces drive the low-frequency motor,
  periodic effects (sine, square) the high-frequency one; strength =
  magnitude x gain; the effect's duration (microseconds, or `INFINITE`,
  renewed every 0.5 s) is the rumble's; `DIEP_START` starts it, `Stop`,
  `Unload`, `DISFFC_STOPALL`/`RESET` stop it. Spring and friction (wheel
  effects) and envelopes are accepted and have no effect.

Controller to `DIJOYSTATE` (`HostInputFillJoystickState`), the same layout
as Windows' own driver gives an Xbox pad through DirectInput, so bindings
saved on Windows mean the same on the port:

| `DIJOYSTATE` | SDL2 game controller (Xbox names) | Wii backend (planned) |
| --- | --- | --- |
| `lX`, `lY` (axes 0, 1) | left stick | Nunchuk stick / Classic left stick / GameCube main stick |
| `lZ` (axis 2) | both triggers on one axis: left trigger towards the maximum, right towards the minimum, rest in the middle | Classic L/R analog / GameCube L/R analog; Wii Remote B = right trigger |
| `lRx`, `lRy` (axes 3, 4) | right stick | Classic right stick / GameCube C-stick |
| `lRz`, sliders | at rest | at rest |
| button 0, 1, 2, 3 | A, B, X, Y | Classic b, a, y, x (by position: bottom, right, left, top) / GameCube A, X, B, Y (by position) / Wii Remote A, Nunchuk C, 1, 2 |
| button 4, 5 | left, right shoulder | Classic ZL, ZR / GameCube Z as right / Nunchuk Z as left |
| button 6, 7 | Back, Start | Classic and Remote minus, plus / GameCube Start only |
| button 8, 9 | left, right stick click | - |
| button 10-13 | D-pad up, down, left, right | Classic, GameCube and Remote D-pad |
| POV 0 | D-pad (hundredths of a degree, `0xffffffff` centred) | the same D-pad |

The D-pad is reported twice because the game binds buttons and axes but
never reads the POV (`JoystickInputDevice` binds axes 0-5 and
`rgbButtons`). The Guide/Home button is left to the system.

Keyboard: SDL2 scancode (= USB HID usage) to DIK, `hostinputcommon.cpp`,
139 codes: letters, digits, punctuation (`;` `'` `` ` `` `,` `.` `/` `[`
`]` `\` `-` `=`), F1-F15, the editing block, the arrows, the whole numpad
(Enter = `DIK_NUMPADENTER`, `/` = `DIK_DIVIDE`, `=` and `,` too), both
Ctrl/Shift/Alt/Windows keys, Application, Caps/Num/Scroll Lock, Print Screen
and SysReq (`DIK_SYSRQ`), Pause, the ISO keys (`#` = `DIK_BACKSLASH` as on
Windows, `\` left of Z = `DIK_OEM_102`), the Japanese and Brazilian keys
(Ro/ABNT C1, Kana, Yen, Henkan, Muhenkan, Zenkaku), media and browser keys
(`DIK_MUTE`, `DIK_VOLUMEUP`, `DIK_PLAYPAUSE`, `DIK_WEBHOME`...), Power and
Sleep. Keys DirectInput has no code for give 0 and are ignored.

**The port's default controls.** The game's own defaults stay: a fresh
profile (`InitializeControllerBindingProfile`, `0x0040a000`) puts player 1
on the arrow keys (UP accelerate, SPACE brake, DOWN reverse, 1 fire, 2
boost, 3 talk, 4 look behind, 5/6 next/previous target, ESCAPE pause) and
player 2 on the numpad (`docs/fork-notes.md` has the table); saved sets
(WASD on this PC) are read as they are. Its controller column, as far as
the stub reads (to confirm in game with a pad), binds accelerate to button
0, brake 3, reverse 4, fire 6, boost 7, talk 1, look behind 2 and the
targets to the second axis' halves: on an Xbox-layout pad that is A
accelerate, Y brake, LB reverse, Back fire, Start boost, B talk, X look
behind. A port that wants the usual racing layout ships its own fresh
controller column (game code, `gamecontrollerbindings.cpp`, behind a port
switch), proposed:

| Action | Pad (Xbox names) | Wii Remote + Nunchuk | Classic / GameCube |
| --- | --- | --- | --- |
| steer | left stick X, D-pad left/right | Nunchuk stick | left stick / main stick |
| accelerate | A or right trigger (Z negative half) | A | b / A |
| brake | B or left trigger (Z positive half) | B (trigger) | a, L / B, L |
| reverse | X | Nunchuk C | y / X |
| fire weapon | right shoulder | Nunchuk Z | ZR / Z |
| brick boost | left shoulder | 1 | ZL / Y |
| look behind | Y | 2 | x / D-pad down |
| next / previous target | right stick, D-pad up/down | D-pad up/down | right stick / C-stick |
| pause | Start | plus | plus / Start |

Menus: the menus read the keyboard (RETURN, ESCAPE, arrows) and also a
pad's left stick and button 0 (checked in game with an SDL virtual pad,
stage 7b: stick down and A walk Main menu > Game Options > Controls), but
not the D-pad (no button 10-13 is bound and the POV is never read; the
same on retail with DirectInput, where an Xbox pad's D-pad is a POV only).
A console backend therefore also feeds pad 1 into the keyboard state
(D-pad = arrows, A = RETURN, B = ESCAPE, Start = ESCAPE) while no USB
keyboard is attached. The SDL2 backend does not do this yet (a desktop has
a keyboard; the Steam Deck wants it). The Controls menu names no device:
its device row is always JOYSTICK 1, JOYSTICK 2, KEYBOARD (the n-th
enumerated controller, on SDL the n-th slot).

SDL2 details checked against the real SDL2 (`tests/test_input_sdl.py`,
stage 7b): force feedback is reported from `SDL_GameControllerHasRumble`
(SDL 2.0.18+; asking for a zero rumble is no test, SDL answers it without
the driver); a pad unplugged reads `DIERR_INPUTLOST` and a re-plugged one
gets its slot back; mappings for odd pads must exist before the pad
appears (`SDL_GAMECONTROLLERCONFIG`, `SDL_GAMECONTROLLERCONFIG_FILE`, read
by SDL at start-up), since SDL2 announces nothing when a mapping is added
for an attached joystick.

**Wii backend (planned, `hostinputwii.cpp`).** The same three device kinds:

- Controllers: one slot per Wii Remote channel (WPAD 0-3) plus one per
  GameCube port (PAD 0-3), each filled into a `HostPadState` every poll
  (`WPAD_ScanPads` / `PAD_ScanPads` from the input timer, which on the Wii
  is an alarm) and turned into `DIJOYSTATE` by `HostInputFillJoystickState`,
  per the tables above: the extension decides the layout (Nunchuk, Classic,
  none: the Remote held sideways, D-pad as steering, 2 = A, 1 = B). Stick
  values are scaled from their calibrated ranges to -32768..32767; the
  Classic's and GameCube's analog shoulders to 0..32767. Hot-plug: an
  extension or pad that appears or disappears changes the slot's attached
  flag as on SDL2.
- Rumble: the Wii Remote and the GameCube pad have one on/off motor:
  either motor above about a quarter is "on" (`WPAD_Rumble`,
  `PAD_ControlMotor`), with the same effect bookkeeping as the SDL2 backend.
  The Classic Controller has none.
- Keyboard: a USB keyboard through libogc's keyboard driver (USB HID
  usages, so `HostInputUsbKeyToDik` maps them), plus the pad-to-keyboard
  fallback above for the menus. Mouse: none (the Wii Remote pointer could
  stand in later).

### Audio (stage 4)

The game's audio speaks DirectSound: `AudioService` keeps 512 source
records and 256 channel records with `IDirectSoundBuffer` pointers, three
output providers (mono, stereo, 3D) behind a 15-slot table
(`audio/output/audiooutputdispatch.cpp`) create, duplicate, play and steer
the buffers, the music streamer (`DigitalMusicController`) decodes
MS-ADPCM into a looping buffer refilled by a worker thread on DirectSound
position notifications, and the commentary (Ogg Vorbis) and PCM streams
fill looping buffers by hand. Volumes and pans are hundredths of a
decibel computed by the game itself. So, as for input, the interface keeps
the vocabulary:

- `platform/host/hostaudio.h`: DirectSound 8's subset as functions on four
  opaque handles (`HostAudio` the device, `HostAudioBuffer`,
  `HostAudio3DBuffer`, `HostAudioListener`), COM reference counts
  included (the game checks that releasing the primary buffer leaves 0).
  `QueryInterface` becomes `HostAudioBufferGet3DBuffer` /
  `HostAudioBufferGetListener`; the music's
  QueryInterface(`IDirectSoundNotify`) + `SetNotificationPositions` +
  Release is one call, `HostAudioBufferSetNotificationPositions`, whose
  events are `HostEvent*` (on Windows a `HostEvent*` is the Win32 event
  handle, so DirectSound takes it as it is). The CD player keeps MCI's
  vocabulary: `HostCdAudioCommand` is `mciSendCommandA`; the CD line's
  volume (retail's `mixerOpen` ... `mixerClose` sequence) is one call,
  `HostCdAudioVolume`, that names the step that failed so the game reports
  it with retail's message.
- `platform/host/hostaudiotypes.h`: `<dsound.h>` and `<mmsystem.h>` on
  Windows; elsewhere the same records (`WAVEFORMATEX` packed to 18 bytes,
  as the music reads the `fmt ` chunk straight over it and the fields
  after it; `DSBUFFERDESC`, `DSBPOSITIONNOTIFY`, the MCI records), flags,
  limits and `DS_OK`/`DSERR_*` codes.
- The game's records keep their layout through
  `audio/output/audiohandles.h` (`AudioBufferHandle`, `AudioDeviceHandle`,
  `AudioFileHandle`, ...: the host handles in portable builds, retail's
  pointers and `HANDLE`s in the matching build). In the matching build
  these are **macros, not typedefs**: adding nine typedef names to
  `audioservice.h` changed VC6's register order in one function of
  `effectexplosions.obj`, a unit that only includes the header (the same
  declarations as macros leave every object identical). A header that the
  matching build shares must not declare anything new; see "How the
  matching build stays matching".
- Other OS calls in the audio code: the music thread and its event
  (`hostthread.h`: `HostCreateThread` at the highest priority,
  `HostCreateEvent`, atomics for the worker's try-lock), its file
  (`hostfile.h`, `e_hostFileRead` = the fork's `FILE_SHARE_READ` open),
  `GlobalAlloc` -> `malloc`, the commentary file (`e_hostFileReadExclusive`,
  retail's share mode 0), `DebugBreak` -> `HostDebugBreak` (hostapp.h),
  the unused wide copy of the music path (`MultiByteToWideChar` -> a plain
  widening: the paths are ASCII).
- The worker's end: retail posts `WM_QUIT` to the thread
  (`PostThreadMessage`) and waits; a portable build sets `m_workerQuit`
  (the slot of the thread id) and signals the worker's event, which also
  closes retail's window in which a quit posted before the worker's first
  wait was lost (`docs/wip/matching.md`, round 24).

How each DirectSound feature the game uses maps onto the software mixer:

| DirectSound (where the game uses it) | Software mixer (`hostaudiomixer.cpp`) |
| --- | --- |
| `DirectSoundCreate8`, `SetCooperativeLevel(DSSCL_PRIORITY)` | a device with one output stream (driver: SDL2, or none); the level is accepted |
| primary buffer (`DSBCAPS_PRIMARYBUFFER`, with `DSBCAPS_CTRL3D` for the 3D provider), `SetFormat` 22050 Hz 16-bit | one primary object per device (a second create returns it with another reference); the format is accepted, the output keeps its own (44100 Hz stereo) and every voice is converted to it |
| secondary buffers: sounds (`CTRLFREQUENCY|CTRLPAN|CTRLVOLUME`, mono/stereo providers), 3D sounds (`CTRL3D|CTRLFREQUENCY|CTRLVOLUME|LOCDEFER`, `DS3DALG_NO_VIRTUALIZATION`), music and PCM streams (`GETCURRENTPOSITION2|CTRLPOSITIONNOTIFY|CTRLVOLUME`), commentary (`GETCURRENTPOSITION2|CTRLVOLUME`) | a voice: 8- or 16-bit PCM, 1 or 2 channels, any rate 100..100000 Hz; DirectSound's checks (3D buffers mono and without pan, a control missing -> `DSERR_CONTROLUNAVAIL`, values out of range -> `DSERR_INVALIDPARAM`) |
| `Lock`/`Unlock` (whole buffer for sounds, `DSBLOCK_ENTIREBUFFER`, ring regions for the streams) | pointers into the voice's samples, one region or two when the range wraps; the game writes straight into them as with DirectSound |
| `DuplicateSoundBuffer` + `Compact` (every playing source is a duplicate of its channel's buffer) | a second voice sharing the samples (reference-counted); `Compact` does nothing |
| `Play` (looping or not), `Stop`, `GetStatus`, `SetCurrentPosition` | the voice's flags and cursor (frames + 1/65536); a one-shot voice stops at its end and its cursor goes back to 0 |
| `SetVolume` | amplitude 10^(v/2000), 0 at -10000 |
| `SetPan` (stereo provider: sign-kept square of the side, times 10000) | DirectSound's law: the other side is attenuated by |pan| hundredths of a dB, the panned-to side stays at full level |
| `SetFrequency`/`GetFrequency` (engine pitch, 100..100000) | the resampling step (frequency x Doppler / output rate); linear interpolation |
| 3D buffer: `SetMinDistance`/`SetMaxDistance` (the source's 30/150 falloff and range), `SetPosition`, `SetVelocity`, all `DS3D_DEFERRED` | per-voice 3D state, pending and current; distance gain = min / (min + rolloff (d - min)) between the minimum and maximum distance (rolloff 1: 6 dB per doubling; held at the maximum's level beyond it, `MUTE3DATMAXDISTANCE` not used) |
| listener: `SetPosition`, `SetVelocity`, `SetOrientation` (front, top), `SetDopplerFactor(0.75)`, `CommitDeferredSettings` once per audio frame | the listener state, pending and current; the commit copies every pending 3D setting; the side a source is heard on is its direction along top x front (the listener's right in DirectSound's left-handed space): the far side falls as sqrt(1 - |side|), the near side stays at full level; Doppler: (c + D v_listener) / (c + D v_source) along the line, c = 343.3, limited to 0.5..2 |
| `SetNotificationPositions` (8 positions at the ends of the music's 1/16-second chunks, one auto-reset event) | each position's event is signalled when the play cursor passes its frame (checked per mix block of 256 frames, 5.8 ms); `DSBPN_OFFSETSTOP` when the voice stops |
| `GetCurrentPosition` (commentary refill, music mode 0) | play cursor = the mixed position; write cursor about 10 ms ahead |
| MCI `cdaudio` (open, TMSF, play from/to with notify, stop, close, pause/resume) and the CD line volume | none: `MCIERR_DEVICE_NOT_INSTALLED` / `e_hostCdVolumeNoMixer` (the game plays its digital music; with a CD path it shows retail's "Couldn't open CD player") |

The mixer, in more detail:

- Threads: the output driver's thread mixes; the game calls from the main
  thread and the music worker. One recursive `HostMutex` per device covers
  the voice list and every parameter; mixing holds it for one render call.
  Data written between Lock and Unlock is not locked, as with DirectSound.
  Notifications are signalled from the mixing thread (`HostSignalEvent`).
- Lifetime: buffers, 3D buffers and the listener are reference-counted as
  COM objects; releasing the device stops the output first (the driver's
  thread takes the lock), and its memory stays until its last buffer is
  released.
- Mixing: float accumulation of every playing voice per block, then
  saturation to 16 bits. 3D voices are mono (as DirectSound requires);
  their gain, side and pitch are recomputed per block from the committed
  state.
- Byte order: 16-bit samples are read in the host's order. On the PC that
  is DirectSound's little-endian; on a big-endian host the game's own
  decoders (music, commentary) already write native samples, and the
  sounds loaded from WAVE files must be swapped by the loader
  (`CreateOutputBuffer` copies them; AIFF sounds go through
  `ConvertBigEndianPcm`): the byte-order stage.
- Its laws are exported (`HostAudioVolumeToGain`, `HostAudioPanToGains`,
  `HostAudioDistanceGain`, `HostAudioSideToGains`, `HostAudioDopplerFactor`)
  for the self-test and for a console backend that drives hardware voices.

Output drivers (`platform/host/hostaudiomixer.h`): `hostaudiosdl.cpp`
opens one SDL audio device, 44100 Hz stereo signed 16-bit, 1024-frame
periods (23 ms), and renders from SDL's callback; `hostaudionull.cpp` has
no device: buffers advance only when someone renders (the self-test),
unless `LR2_AUDIO_CAPTURE` names a file, in which case a thread renders in
real time and writes the mix to that WAVE file (used to check the mixer in
game on Windows, below).

Backends are chosen when compiling (`hostconfig.h`): `LR2_HOST_AUDIO_DSOUND`
is 1 on Windows without SDL (DirectSound itself, retail's calls with
retail's arguments: the portable Windows build sounds as the matching one),
0 elsewhere (the mixer; SDL2 output with `LR2_HOST_SDL`, else none). A
Windows build can use the mixer with `/DLR2_HOST_AUDIO_DSOUND=0`.

**Wii plan (AX).** The Wii's DSP mixes up to 64 hardware voices (AX:
PCM8/PCM16/ADPCM, per-voice volume, left/right/surround mix, sample-rate
conversion, looping) in 3 ms frames at 32 kHz. Two ways to use it, in
order:

1. **Reuse the mixer** (first): a `hostaudioax.cpp` output driver with one
   stereo stream: two AX voices (left, right) looping over a ring of
   PCM16 in MEM1, `AXRegisterCallback` (every 3 ms frame) wakes a driver
   thread that renders the next 96-frame block at 32000 Hz
   (`HostAudioMixerRender`, output rate 32000) and flushes it
   (`DCFlushRange`). Everything above (notifications, 3D, the music worker)
   works unchanged; the CPU cost is the mixer's (about 20 voices playing in
   a race; one interpolated multiply-add per voice and output sample).
   The SDL driver is the template.
2. **Hardware voices** (if the CPU is short): `HostAudioBuffer` becomes an
   AX voice (PCM16 in MEM2, big-endian = the host order), volume and pan
   from the same laws (`HostAudioVolumeToGain`, `HostAudioPanToGains`,
   and for 3D voices `HostAudioDistanceGain`, `HostAudioSideToGains`,
   `HostAudioDopplerFactor` into the SRC ratio), recomputed on
   `CommitDeferredSettings`; notifications by comparing each streaming
   voice's current address with its positions in the AX callback; at most
   64 voices (the game rarely has more than about 30 playing; a voice
   steal of the quietest otherwise).

Either way the game code does not change; libogc's ASND/AESND layers can
stand in for raw AX during bring-up.

### Movies (stage 6)

Details, measurements and the decoder choice: `docs/movie-port.md`.

The movies are MPEG-1 system streams (MPEG-1 video 512x384 at 25/30 fps,
MPEG-1 Layer II stereo 128 kbit/s at 44.1/48 kHz) on the CD. Retail plays
them with a hand-built DirectShow graph (MPEG-1 splitter, the system's
decoders, the DirectSound renderer and the game's own video renderer,
which cuts each RGB24 picture into textures and draws them as screen
quads). DirectShow pushes samples from its own threads and owns the
clock, so the seam is the whole `PlayMpegMovie`:

- `LR2_HOST_MOVIE_DSHOW` = 1 (Windows without SDL; always in the matching
  build): retail's graph, unchanged (`video/moviedirectshow.cpp`,
  `moviefilter.cpp`, `moviefactoryglue.cpp`, now wrapped in
  `#if !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW`).
- otherwise: `video/movieportable.cpp`, a portable player over a pull
  decoder (`platform/host/hostmovie.h`: open, info, next picture as
  `0xffRRGGBB` values, interleaved 16-bit sound, close). It draws through
  the render device (`hostrender.h`) as retail's renderer does, streams the
  sound through its own `HostAudio` device (the game shuts its audio down
  around movies, as for DirectShow), keeps time on the sound's play
  position, drops late pictures, skips on Escape (`HostGetAsyncKeyState`,
  which the SDL2 backend now answers for `VK_ESCAPE`), and pumps window
  messages (a quit ends the movie).
- Decoders: `hostmovieplmpeg.cpp` (pl_mpeg, MIT, one header: needs the
  download of `pl_mpeg.h`; compile-checked against
  `port/plmpeg-stub/pl_mpeg.h`), `hostmovieraw.cpp` (test: pictures and
  sound decoded beforehand by `tools/fork/movietool.py` with an installed
  ffmpeg), `hostmovienull.cpp` (none: movies skipped, as `/nomovies`).

## 3. First portable backend: SDL2 + OpenGL (desktop), then the Wii

Recommended: **SDL2** for window, input, audio output and threads where it
helps, and an **OpenGL 2.1 / OpenGL ES 2.0** renderer (one code path, GLES 2
for the Steam Deck's and handhelds' drivers and as the closest model to
fixed-function hardware). Reasons: SDL2 runs on Linux, macOS, Windows and
the Steam Deck (Steam ships it), has game-controller mappings and rumble, and
there is a devkitPro port for the Wii too (useful for bring-up, not the final
backend). A GL 2.1 renderer can reproduce Direct3D 8's fixed-function
pipeline with a handful of generated shaders (below) and needs no other
library.

The base services (clock, threads, files) do not use SDL: they are the
host layer's own POSIX backend (and the generic/Wii backends), so tools and
a future headless test build need no SDL.

First run (stage 7a, 2026-12-05): the whole SDL2 + OpenGL + mixer +
pl_mpeg + `settings.ini` build is made on Windows with
`tools/fork/build_modern.py` (Visual Studio 2022, the SDL2 2.32.10 VC
package) and passes the regression (29 of 29); how to build and run it,
and what was found, in `docs/wip/platform-layer.md` (stage 7a). Network play
uses a UDP stand-in for the DirectPlay 8 subset the game calls
(`platform/host/hostnetworkudp.cpp`, stage 10; `docs/network-mode.md`).

### Wii notes

- **Render: GX.** GX is fixed-function like Direct3D 8: TEV stages map to
  texture stages (`D3DTOP_MODULATE`, `SELECTARG`, `ADD`, `BLENDDIFFUSEALPHA`
  ... each is a TEV preset), 8 hardware lights per colour channel (the same
  number Direct3D 8 hardware offers), fog, alpha compare, z modes, culling, blend modes. Textures need
  converting to GX tile formats on load (RGBA8/RGB565/RGB5A3, CMPR for
  DXT1). Vertex data: GX reads indexed attributes straight from arrays, so
  `RendererVertexBuffer` can keep its layout (big-endian once swapped).
  Stencil shadows (detail 10) have no GX equivalent; the game's own
  fallback (flat shadows below detail 10) is the Wii path. Memory: 24 MB +
  64 MB; HighRes textures off, compression on (the game's own settings).
- **Audio: AX** (libogc): first the software mixer feeding one stereo AX
  stream, later hardware voices with the mixer's laws if the CPU is short;
  see "Audio (stage 4)" above.
- **Input: WPAD** (Wii Remote, Nunchuk, Classic Controller) and **PAD**
  (GameCube pads), mapped onto the game's keyboard/joystick device records
  (`InputDeviceRecord`), so the binding menus keep working; the mapping is
  in section 2, "Input (stage 3)".
- **Files:** libfat (SD/USB) through the C library: the stdio file backend
  works as is; the user folder is a fixed `sd:/apps/lr2/save`.
- **Clock/threads:** libogc `gettime()`/`ticks_to_microsecs`, LWP threads,
  `LWP_Mutex*`, `LWP_Cond*`, `SYS_SetPeriodicAlarm` for the input poll
  timer. `hostgeneric.cpp` is the template.
- **Byte order:** the big one for the Wii (section 1).

## 4. Direct3D 8 fixed-function state on OpenGL / GX

Stage 5 part 1 replaced this outline with a full inventory (from the source
and a trace of real runs) and the detailed design: `docs/renderer-port.md`.
The interface keeps Direct3D's vocabulary as stages 3 and 4 do, with one
addition: the handle classes also carry Direct3D's method calls (a
non-virtual inline facade over the functions), so the renderer's ~290 COM
call sites are unchanged and only the types of its records and locals
change (`render/core/rendererhandles.h`; in the matching build macros in
`util/directx8.h`). The outline as first written:

The renderer already funnels states through two caches
(`SetCachedRenderState`, `SetCachedTextureStageState`) and draws through a
few functions (`DrawIndexedPacket`, `DrawQuadPacket`, `DrawTerrainBatch`,
`DrawLitTriangles`, immediate GUI rectangles). The render interface takes
the same vocabulary, so the game's renderer code does not change:

| Direct3D 8 | OpenGL 2.1 / ES 2 | GX |
| --- | --- | --- |
| `SetRenderState` blend, z, cull, alpha test, fog, stencil | the same GL state (alpha test and fog in the shader on ES 2) | `GX_SetBlendMode`, `GX_SetZMode`, `GX_SetCullMode`, `GX_SetAlphaCompare`, `GX_SetFog` |
| `SetTextureStageState` COLOROP/ALPHAOP/ARG per stage (2-4 stages) | a fragment shader generated per stage combination (cached by a key of the stage states) | one TEV stage per D3D stage |
| `SetTransform` world/view/projection, texture transforms | uniforms; texture matrices in the vertex shader | `GX_LoadPosMtxImm`, `GX_LoadProjectionMtx`, `GX_LoadTexMtxImm` |
| `SetLight`, `LightEnable`, `SetMaterial` (up to 8 lights) | per-vertex lighting in the vertex shader | GX light objects, channel control |
| FVF / `SetVertexShader(fvf)`, `SetStreamSource`, `SetIndices` | vertex attribute pointers from the FVF bits | `GX_SetVtxDesc` / `GX_SetVtxAttrFmt` |
| vertex / index buffers (`Lock`/`Unlock`) | GL buffer objects (or client arrays), updated on unlock | main-memory arrays, `DCFlushRange` on unlock |
| textures, `LockRect`, mip levels, cube maps | `glTexImage2D` per mip on unlock; DXT via `EXT_texture_compression_s3tc` or decoded | converted to GX tiles on unlock |
| render-to-texture (`SetRenderTarget`) | framebuffer object | `GX_CopyTex` from the EFB |
| `Clear`, `BeginScene`/`EndScene`, `Present` | `glClear`, swap through SDL | `GX_CopyDisp`, `VIDEO_Flush` |
| device lost / `Reset` | never lost (no-op) | never lost |
| caps (`GetDeviceCaps`), adapter/mode enumeration | fixed caps table (HW T&L, cube maps, DOT3, 4 stages, stencil); modes from SDL | fixed table (no stencil, 8 TEV stages) |

D3D8's coordinate conventions to keep in mind: left-handed, row vectors
(matrices transpose), depth range 0..1, half-pixel offset for 2D quads.

## 5. Order of stages

| Stage | What | Rough effort | Depends on |
| --- | --- | --- | --- |
| 1 (done) | Clock, threads/locks/timer, files and user folders; `LR2_PLATFORM_LAYER`; backends Win32/POSIX/generic; self-test | done | - |
| 2 (done) | Window and app: `RunGameInstance` loop, `GameWindow`/`NativeWindow`, focus and activation, settings (registry -> a small `settings.ini` on non-Windows), message boxes, command line; SDL2 backend (skeleton) | done | 1 |
| 3 (done) | Input: `hostinput.h` under `InputDeviceService` and the device records; DirectInput backend; SDL2 backend (keyboard scancodes to DIK codes, mouse, game controllers to joystick records, rumble for the force-feedback effects, hot-plug) | done | 2 |
| 4 (done) | Audio: `hostaudio.h` under the three output providers, the music streamer and the commentary; DirectSound backend; software mixer (volume/pan/pitch, DirectSound 3D distance, side and Doppler, streams with notifications) with SDL2 output; the music thread and files on the host threads/files | done | 1, 2 |
| 5 | Render: the device interface under `DisplayRenderer` (part 1 done: seam, Direct3D 8 backend, trace, inventory and design in `docs/renderer-port.md`, GL skeleton); GL 2.1/ES 2 backend with generated shaders; texture format conversion | 3-6 weeks (the big one) | 2 |
| 6 (done but the library) | Movies: the seam at `PlayMpegMovie` (DirectShow kept on Windows), the portable player (render device, host audio, clock, skip), decoders: none, pre-decoded test files, pl_mpeg (needs `pl_mpeg.h`, a download) | done; pl_mpeg 1 day once approved | 4, 5 |
| 7 | First Linux build (CMake toolchain without the Windows bits); then the Steam Deck (same build) and macOS | 1 week of fixing | 2-5 |
| 8 (started) | Byte order: swap on load in the data readers; test by running the swapped readers on the PC first. Done: archive index, LR2.cfg, GameSave, `.ccd`, language strings (`docs/data-formats.md`) | 1-2 weeks | - (can run in parallel) |
| 9 | Wii backends: GX renderer, AX audio, WPAD/PAD, libogc clock/threads, libfat files | 4-8 weeks | 1-8 |
| 10 (started) | Network transport (UDP): done for Windows and POSIX as a DirectPlay 8 subset behind `hostnetworktypes.h` (`hostnetworkudp.cpp`; a race ran over it, `docs/network-mode.md`); left: LAN test, byte order / 64-bit layout of the service's queue, a Wii socket backend | 1-2 weeks | 1 |

Stage 8 (byte order) is independent and can start any time; it is the
largest unknown for the Wii.

## 6. Risks

- **Behaviour drift between the two paths.** Every converted call site has
  two branches. Mitigation: the Windows backend makes retail's exact calls;
  the portable Windows build runs the regression (section 7); converted
  sites are few and listed in `docs/wip/platform-layer.md`.
- **Timing.** The game's logic runs at a fixed 30 steps per second off
  `SystemClock`; input is polled on a separate timer thread. Any backend's
  periodic timer must keep its rate (the POSIX one sleeps to absolute due
  times) and the clock must be monotonic.
- **Threads where there were none.** On the generic backend (no threads)
  the input poll timer does not run; a console backend must provide a timer
  (Wii: alarms) or poll from the main loop.
- **Rendering fidelity.** D3D8 fixed function has many corners (texture
  stage arguments, specular, fog modes, the NVIDIA single-pass multitexture
  path, stencil volumes). Compare screenshots of the portable renderer with
  the D3D8 build for every regression case.
- **Byte order and structure packing** on the Wii (section 1).
- **Case-sensitive file systems.** Handled by the stdio backend's resolver;
  it costs a folder listing only for names that are not found as written.
- **Test hooks are Windows-only** (import patching, back-buffer capture). A
  portable equivalent is needed before the regression can run off Windows.

## 7. Testing

- **Matching build:** after every change, `objcmp.py` against the previous
  objects (0 different) and `compare.py` (exact count and per-function
  scores unchanged).
- **Compilers:** `tools/fork/portable_check.py` (clang-cl, avr32 GCC) must
  stay at 0 game-code failures; its unit counts show progress.
- **Backends on their own:** `tools/fork/hostselftest.cpp` (clock, threads,
  events, atomics, named locks, periodic timer, files, folders, the settings
  file); build and run it for each backend (Win32 with VC6; POSIX with
  GCC/Clang on Linux or macOS).
- **Backends without their library:** `portable_check.py` also compiles the
  SDL2 backends (application, input, and the audio mixer with its SDL2
  output) against `port/sdl2-stub/SDL.h` (the
  SDL2 declarations they use, with SDL2's signatures) as a generic and a
  POSIX host and with clang-cl, and the settings-file backend on Windows;
  since stage 5 also the OpenGL render backend (both compilers) and two
  renderer units through the render facade without Direct3D 8, and every
  renderer unit with clang-cl and the host layer's own Direct3D 8 records
  without the DirectX SDK on the include path (`LR2_HOST_RENDER_OWN_TYPES`); since stage 6 the movie player and its
  decoders, pl_mpeg's against `port/plmpeg-stub/pl_mpeg.h` (pl_mpeg's API
  subset, no code).
- **The GL backend without GL:** `tests/test_render_gl.py` (VC6 harnesses)
  unit-tests its pure logic, drives `hostrendergl.cpp` through the render
  interface against recording SDL2/GL stand-ins, and replays the traced
  draw states through the program generator; `--programs <folder>` writes
  the generated programs and a page that compiles them with WebGL.
  `tests/test_render_types.py` checks the own Direct3D 8 records and
  constants against the SDK (`docs/renderer-port.md` 3.9).
- **The render device in game:** the Direct3D 8 backend's trace
  (`LR2_RENDER_TRACE=<file>`, or an existing `lr2-render-trace.txt` in the
  game's TEMP folder, which `quick_test.py --isolate` makes per run) lists
  every state value, vertex format, texture/buffer kind and stage
  combination the game used (`docs/renderer-port.md`).
  `hostselftest.cpp` with `/DHOSTSELFTEST_INPUT` checks the scancode table
  and the controller mapping, with `/DHOSTSELFTEST_AUDIO` the software
  mixer (laws, mixing, pan, pitch, one-shot ends, duplicates, a streamed
  ramp refilled on notifications, 3D distance/side/Doppler, reference
  counts).
- **The movie player in game on Windows:** a portable build with
  `/DLR2_HOST_MOVIE_DSHOW=0 /DLR2_HOST_MOVIE_RAW=1` plays movies decoded
  beforehand (`tools/fork/movietool.py decode`, files in `lr2-movies` in the
  game's TEMP folder or `%LR2_MOVIE_RAW_DIR%`); with
  `/DLR2_HOST_AUDIO_DSOUND=0` and `LR2_AUDIO_CAPTURE` each movie's sound is
  captured to its own file (`docs/movie-port.md` section 5).
- **The mixer in game on Windows:** a portable build with
  `/DLR2_HOST_AUDIO_DSOUND=0` and `LR2_AUDIO_CAPTURE=<file.wav>` in the
  game's environment runs the whole mixer in real time and writes what it
  mixed; measure it (level per second, the music's envelope) or listen.
- **In game:** the portable build (`tools/build.py --define LR2_PORTABLE
  --build-dir build/portable`) runs with the same in-game test hooks as the
  normal build: `quick_test.py --exe build/portable/"LEGO Racers 2.exe"`
  and `parallel_regression.py --exe ...`. Every stage ends with a full
  regression of the portable build.
- **Later, off Windows:** the hooks need a portable form: the test log and
  key scripts are plain C already; frame capture moves into the render
  backend (read back the frame), and `/savedir` becomes a host-layer
  override of `HostGetUserDocumentsPath` instead of an import patch. Then
  the same Python runners can start a Linux build.
