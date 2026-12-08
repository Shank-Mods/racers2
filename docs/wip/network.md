# LAN network play

Status of the network game (PS2 class `cNetworkControl`, here `NetworkAppLayer`,
`src/network/`) and the DirectPlay service under it
(`ControllerRecordingService`, `src/game/recording/controllerrecordingservice.cpp`).

**Status (2026-12-05): a two-player race ran** between two copies of the
portable build over the UDP stand-in for DirectPlay; four bugs fixed on the
way (menu 3 never opened, player slots, connect handle, input sender
lookup). Summary, verdict and transport design: `docs/network-mode.md`.
The text below is the 2026-12-02 state unless marked.

**Status (2026-12-02): drafted and switched on behind `/network`, never run.**
The retail guards are drafted and the parts the PC build never had (service
start-up, the message receiver, the missing host state changes, a test log)
are fork code in `src/network/networkfork.cpp`. Nobody has played a network race yet; see
"How to test" below. Without `/network` the game behaves as retail (the
2 PLAYER menu shows no network entry).

## The main finding: retail never turns network play on

The PC executable carries most of the network game, but it is dead code:

- Nothing calls the DirectPlay service's `Initialize` (dispatch slot +0x00,
  `0x004b1550`). A scan of every inventory function for the service pointer
  `0x00549fbc`, its storage `0x00654768` and the address `0x004b1550` finds
  only the slot itself. So the DirectPlay peer is never created
  (`CoCreateInstance(CLSID_DirectPlay8Peer)` happens only there), no service
  provider is selected (slot +0x18 has no caller) and no receive callback is
  registered (the callback pointer at service +0x28 is set only by
  `Initialize`).
- The network option of the multiplayer menu (menu 3, option 1 "network",
  text 0x77) is greyed unless `NetworkAppLayer::m_state` (+0x58) is 7
  (`BuildMenuManagerAction`, menu 3). The network object's setup slot is the
  plain `GameObject::Initialize` (through the 5-byte jump at `0x0043a3c0`),
  which does not set it, and no instruction in the executable writes 7 to the
  network object's +0x58. The option is therefore never selectable.
  (2026-12-05: menu 3 itself is never opened either: the main menu's
  2 PLAYER pushes the split-screen menu 0x13 directly, 0x00420dd6. The
  fork opens menu 3 instead when `m_state` is 7.)
- The handler for the game's own messages is not in the executable at all.
  The senders exist (chat, player data, start, race setup, ready, finished,
  quit/next/again), but no function reads them: the PS2 build's receiving
  side of `cNetworkControl` was not linked into the PC game (it would only be
  reachable through the callback that `Initialize` registers). The same goes
  for every state change after "start pressed": host states 5, 7, 9 and
  client states 6-9, 11 are only ever *read* in the PC code (the "ready",
  "loaded" and "finished" ones are set by retail functions; "race setup
  received", "go" and the host's own transitions are not).

Confirmed in the running original (coordinator, 2026-12-02): 2 PLAYER goes
straight to the split-screen menu (ARCADE / LEAGUE / BATTLE / EXIT); no
Network / Host / Join entry is shown, although the strings and code exist.
It is a cut feature.

## What the fork adds (`/network`, `/allowmultiple`)

All fork code is marked as such and has no address marker.

| Piece | Where | What |
| --- | --- | --- |
| `/network` | `network/networkfork.cpp` `InitializeNetworkAppLayer` (the network object's setup slot, dispatch +0x10; retail has `GameObject::Initialize` there, which it still calls) | Calls the service's `Initialize` with sizes (8 players, 5 sessions, packet pool 128 with 0x400-byte large packets for the 0x2fc-byte car message, 128 KB receive queue) and the receive handler, selects the TCP/IP provider (`FindControllerRecordingTcpProvider`, fork helper in the service file, then slot +0x18) and sets `m_state` 7. On failure it prints a diagnostic and network play stays off. |
| Receive handler | `networkfork.cpp` `ReceiveNetworkMessage` | Handles every game message, table below. |
| Host states 4 -> 5, 6 -> 7 | `AdvanceNetworkHostAfterBroadcast`, called by `UpdateNetworkHost` (`0x00493c40`, one fork line) right after the race setup / "go" broadcast | Without it the host would resend the race setup every frame (its own copy arrives asynchronously) and would never start its race ("go" is sent without loopback). |
| `/allowmultiple` | `core/runtime/gameentry.cpp` (`RunGameInstance` `0x004c3040`) | Each copy names its single-instance mutex "Saracen II <process id>", so a second copy starts. |

The receive handler (`p_sender` is the sender's player id):

| Id | Action |
| --- | --- |
| 0x01 chat | Next chat history line = the 24 characters ("ABC: text"). |
| 0x02 / 0x03 / 0x04 car / character / name | Stored in the sender's record, received bit 2 / 4 / 1 set. A broadcast copy (a client announcing itself on joining) is answered with my own part, sent to that player only, so the lobby fills in at once. |
| 0x29 request | Sends my name (1), car (2) or character (4) to the sender. |
| 0x15 start pressed | Host 2 -> 3, client 4 -> 5 (exchange missing data). |
| 0x0c ready (host) | Sender's record ready, its wait timer stops. |
| 0x0e all finished (host) | Sender's record ready (counted by `CanEndNetworkRace`). |
| 0x16 race setup (everyone, host included) | Fills the session (network, mode, world, track, laps, racer count, circuit lists, catch-up off) and the grid: slot i gets player id i, kind 1 (human) for me and 3 (network racer) for the others, with their car and character. Takes the seed and the input delay (`InputControllerManager::m_unk0x1c`), resets the ready flags and departure frames, client 6 -> 7, then starts loading as `/race` does (`ReturnToController(1)`, `BeginMenuTransition(1)`). |
| 0x17 go (client) | Client 8 -> 9, race / battle manager state 0 (start). |
| 0x19 player left | The player's departure frame (its racer becomes a computer racer then). |
| 0x1b quit | `SecondaryManager`'s local "quit" branch (finish the race / battle), then everyone back to the lobby (host 2, client 4). |
| 0x1c next race | Local "next race" branch: `StartSecondarySessionRace` with the circuit entry `m_current`; racing states (host 7, client 9). A different track loads and goes through "loaded" / "go" again. |
| 0x1e race again | Local "again" branch: `RestartSecondaryRace` / `RestartSecondaryBattle`; racing states. |

## State flow

`m_menuState`: 1 host, 2 client, 3 local game (set when menu 0x14 opens).
Host `m_sessionState`, client `m_discoveryState`:

| Step | Host | Client | Set by |
| --- | --- | --- | --- |
| hosting / discovering | 1 | 1 (list), 2 (connecting), 3 (connected, 3 s) | retail menus, `UpdateNetworkClient` |
| lobby (chat, "start") | 2 | 4 | retail |
| "start" (0x15) | 3 | 5 | fork receiver |
| data complete, 0x0c sent | 4 | 6 | retail (`PrepareNetworkGame` + `CompleteNetworkLoading`) |
| race setup sent / received (0x16) | 5 | 7 (loading) | fork |
| track loaded, 0x0c sent | 6 | 8 | retail (`CompleteNetworkLoading` from the scene set-up) |
| "go" (0x17) | 7 | 9 | fork |
| own racer finished | 8 | 10 | retail (`MarkNetworkRacerFinished`) |
| all finished here, 0x0e sent | (race state 5 waits for every 0x0e) | 11 | retail |
| results: quit / next / again | 2 / 7 / 7 | 4 / 9 / 9 | fork receiver |

The race manager stays idle (state 10) after loading in a network game
(retail's `GameController` update starts it only for local games); "go" sets
it to 0.

## DirectPlay boundary (for a port)

DirectPlay 8 is used only inside `ControllerRecordingService`
(`src/game/recording/controllerrecordingservice.cpp`): `IDirectPlay8Peer`
(host, connect, enumerate hosts, `SendTo`, roster, close),
`IDirectPlay8LobbiedApplication`, `IDirectPlay8Address` and the two message
handlers `0x004f2fd0` / `0x004f2ff0`. The game talks to it only through the
34-slot dispatch table `ControllerRecordingServiceDispatchView`
(`include/game/recording/controllerrecordingservice.h`). Everything in
`src/network/` uses that table and nothing else (the fork's only extra is
`FindControllerRecordingTcpProvider`, a DirectPlay detail that a replacement
would drop), so a port can replace DirectPlay by providing another
implementation of the table. What the game needs from it:

| Slot | Use by the game |
| --- | --- |
| +0x00 `Initialize(settings, receiveCallback)` | create the transport; `receiveCallback(const LegoU32* message, LegoU32 bytes, LegoU32 senderId)` is called on the game thread from `WaitForInput` |
| +0x04 | "player removed" callback (host: `OnNetworkPeerDeparture`) |
| +0x18 `SelectServiceProvider` | pick TCP/IP |
| +0x1c / +0x20 / +0x24 | host discovery, cancel, list of found sessions (names, max 5) |
| +0x28 / +0x2c | host a session, join session N |
| +0x34 / +0x38 | leave (client / host) |
| +0x3c / +0x40 | "session open for joining" flag |
| +0x44 | connection state (2 = connected, 0 = failed) |
| +0x48 `ProcessValue(data, bytes, flags, playerId, &key)` | send. Flags: 1 guaranteed, 2 sequential, 8 to everyone, 0x10 to the host, 0x40 not to myself; otherwise to `playerId`. Sending to everyone without 0x40, or to the host from the host, must loop back to the sender |
| +0x4c / +0x50 | send completion tracking (`PruneNetworkPayloadKeys`) |
| +0x54 | pump received messages (calls the receive callback) |
| +0x60 / +0x64 / +0x68 | my player id, the host's id, the list of all player ids (same ids on every machine) |
| +0x6c..+0x7c | lock-step controller input: each racer's controller is tied to a player id; the local one sends its input, remote ones wait for theirs (`InputControllerManager::GetControllerInputForOwner`) |
| +0x84 | input recording mode (race start/end) |

Player ids are the service's record values, handed out by the host with the
service's own negative-numbered messages (-1, -10, -100, -1000), which never
reach the game.

How a port would swap it (sockets or ENet):

1. Write a new unit (say `network/socketservice.cpp`) with 34 functions of
   the same signatures and its own `ControllerRecordingServiceDispatchView`
   table, and point `g_controllerRecordingService->m_vtable` at it before
   `/network` initialises it (or let `InitializeNetworkAppLayer` choose).
2. Transport: one UDP socket per player. ENet gives reliable + sequenced
   channels for flags 1/2 directly; with plain sockets, TCP to the host for
   reliable messages and UDP for input is simplest. Discovery (+0x1c..+0x24)
   becomes a UDP broadcast on a fixed port answered by the host with its
   session name, plus (better) a typed-in address, since the menus have no
   address field today.
3. The host assigns player ids 0..7 in join order and tells everyone the full
   list (what -1 / -10 do now); +0x60/+0x64/+0x68 answer from that list.
4. Loopback rule above: the host must receive its own 0x15, 0x16, 0x0c and
   its own quit/next/again messages. Queue incoming messages on the network
   thread and hand them to the callback only from +0x54 (game thread).
5. The lock-step input slots can keep the current record logic
   (`ControllerRecordingRecord` +0x48/+0x148 ring of 64 frames) and only
   swap the -100 / -1000 messages' transport.

## Determinism: what a tester should watch for (desync)

Racers are not synchronised by position. Every machine simulates every
racer; remote racers (session player kind 3, racer `m_control` 3) are driven
by their owner's controller input, exchanged every frame through the service
(lock-step with an input delay of `InputControllerManager::m_unk0x1c`
frames). The host picks the delay from the slowest player's answer time and
seeds the random generators from the race setup message. Lock-step only
works if every machine computes exactly the same thing from the same input.
Things that can make two screens drift apart ("desync": a car in a different
place, a different winner, a weapon hitting on one screen only):

- **Floating point.** Both copies are the same exe, so x87 code is the same,
  but the FPU control word (precision/rounding) can be changed by Direct3D
  (`D3DCREATE_FPU_PRESERVE` not set: D3D drops to single precision) or by
  drivers and DirectPlay threads. Different GPUs/drivers on the two PCs is
  the main risk. A port must use one fixed float mode (SSE, no fast-math) on
  every platform.
- **Uninitialised data.** Many drafts are STUBs; a field read before it is
  written differs between machines. Also the race setup message copies only
  `playerCount` ids and, outside circuit mode, leaves the circuit part
  unset (harmless, unread). `MaintainNetworkPlayers` keeps a retail slip that
  can leave a departure frame at 0; the fork resets all of them at race
  setup.
- **Timing.** The game must advance the simulation by input frames, not by
  wall-clock time, while racing. Anything that uses the elapsed real time
  (`p_elapsed`, the system clock) inside the simulation will diverge; the
  pause detector already ignores network sessions, but an unfocused or
  minimised window may still run slower.
- **Local settings.** Catch-up (settings +0xa4) is forced off by the fork.
  Cheat/unlock flags (`SecondaryManager` +0x17c +0x178, e.g. 0x2000 gives
  the human player boosts, 0x200 replaces the human's character and car on
  Mars) apply only to the local player and differ between machines: test
  with the same save or no cheats.
- **Random numbers.** Weapons and AI must draw only from the seeded game
  generator (`GetGameRandomState`, seeded through `CompleteNetworkLoading`'s
  checkpoints); any `rand()` or per-machine random use (sound, effects)
  inside the simulation would desync.
- **Circuit index.** The next-race entry (`session +0x1a70`) must advance the
  same way everywhere; it is reset to 0 by the race setup.

## Inventory

Retail addresses in `0x004935b0`-`0x004953e0` plus the callers elsewhere.
"Draft" means a body transcribed from the disassembly (STUB, unrun).
All of `cNetworkControl` is now in `network/networkapplayer.cpp` (the old
`networkdeferred.cpp` guards unit is gone; `networkdeferred.h` keeps the
declarations used elsewhere).

### Drafted before this work

| Address | Name | File |
| --- | --- | --- |
| `0x004935b0` | `NetworkAppLayer::NetworkAppLayer` | `network/networkapplayer.cpp` |
| `0x00493680`-`0x004939c0` | allocation size, destructor, reset players, peer departure, host / leave / join from the menus | same |
| `0x004938f0`, `0x00493970`, `0x00493990` | discovery start, host setup, session list | `frontend/secondary/secondarymenubuilder.cpp` |
| `0x00493a40` | `UpdateNetworkAppLayer` (PS2 `UpdateObject`) | `network/networkapplayer.cpp` |
| `0x00493c40` | `UpdateNetworkHost` (PS2 `ProcessServer`) | same |
| `0x00493dd0` | `UpdateNetworkClient` (PS2 `ProcessClient`) | same |
| `0x004942f0`-`0x00494370` | `RequestNetworkPlayerName` / `Car` / `Character` (message 0x29, parts 1 / 2 / 4; renamed, were Car / Character / State) | same |
| `0x004943b0` | `StartMenuNetworkGame` | same |
| `0x004949a0` | `PrepareNetworkGame` (PS2 `CheckDataIsPresent`) | same (moved from `networkdeferred.cpp`) |
| `0x00494cd0`, `0x00495100`, `0x00495130` | network status widget helpers | `frontend/menu/menunetworkstatus.cpp` |
| `0x00494d10`, `0x00494d80` | racer finished, can end race | `game/race/racesupport.cpp` |
| `0x00494de0`, `0x00494e20`, `0x00494e60` | quit / next race / again senders (`SendSecondaryNetwork*`) | `network/networkapplayer.cpp` |
| `0x00494f20`-`0x00495390` | text queue, chat, payload tracker | same |
| `0x00449640` | `SetNetworkRacerState` (PS2 `LegoRacer::SetRacerControl`) | `game/race/racesupport.cpp` |
| `0x004b1400`-`0x004b28e0`, `0x004f2fd0`-`0x004f48c0` | the whole DirectPlay service | `game/recording/controllerrecordingservice.cpp` |

### The guards, drafted 2026-12-02 (STUB, raw match after drafting)

| Address | Was | Now | PS2 | Match |
| --- | --- | --- | --- | --- |
| `0x004940c0` | `SendNetworkPlayerCar` guard | `SendNetworkPlayerName` (message 4) | | 66% |
| `0x00494170` | `SendNetworkPlayerCharacter` guard | `SendNetworkPlayerCar` (message 2) | | 50% |
| `0x00494220` | `SendNetworkPlayerState` guard | `SendNetworkPlayerCharacter` (message 3) | | 32% |
| `0x00494420` | `BeginNetworkGame` guard | `BroadcastNetworkRaceSetup` (message 0x16) | `ServerStartingRace` | 56% |
| `0x00494670` | `ProcessNetworkMessages` guard | `MaintainNetworkPlayers` | `MaintainPlayerData` | 30% |
| `0x00494a50` | `ConfigureNetworkGame` guard | `CompleteNetworkLoading` (message 0x0c) | `LoadingComplete` | 67% |
| `0x00494ae0` | `FinishNetworkGame` guard | `BroadcastNetworkGo` (message 0x17) | `BroadcastSyncPulse` | 52% |
| `0x00494b20` | `NetworkControlGetMyDataFromGameManager` guard | same name | `GetMyDataFromGameManager` | 42% |

The three `secondarydeferred.cpp` guards listed earlier (`0x00494de0`,
`0x00494e20`, `0x00494e60`) were already drafted on this base (in
`networkapplayer.cpp`). The low scores are register allocation, the inlined
record search and stack layout; the branches and calls follow the
disassembly. Equivalence notes:

- The three senders: flags 3 (to the player) or 0x4b (everyone else) and a
  last word "directed" = target != -1. The name message builds its name with
  `GameControllerName::Initialize` before copying, as retail.
- `BroadcastNetworkRaceSetup`: retail rounds with `fistp` (to nearest); the
  draft uses an inline `fistp` helper. The input delay is
  `round(slowestWait / (pollMultiplier * 1000 / frequency - 5)) + 5`. A
  player id not in the records indexes record -1, as in retail.
- `MaintainNetworkPlayers`: when it adds a new player it clears the
  departure frame of record *index* (the position in the id list), not of
  the new record; kept (see Determinism).

## Messages

First word of each game message (the service's own messages are negative).
"Flags" is the `ProcessValue` flag byte.

| Id | Sender | Flags | Layout | Meaning |
| --- | --- | --- | --- | --- |
| 0x01 | `SendNetworkChatInput` `0x00495150` | 0x4a | `{1, WCHAR text[24]}` | chat line "ABC: text" |
| 0x02 | `SendNetworkPlayerCar` `0x00494170` | 0x4b / 3 | `{2, car[0x2f4], directed}` | a player's car (record +0x40 = session player +0x20) |
| 0x03 | `SendNetworkPlayerCharacter` `0x00494220` | 0x4b / 3 | `{3, parts[4], directed}` | a player's character parts (+0x30 = session player +0x324) |
| 0x04 | `SendNetworkPlayerName` `0x004940c0` | 0x4b / 3 | `{4, name[0x14], directed}` | a player's name (settings name 0) |
| 0x0c | `CompleteNetworkLoading` `0x00494a50` | 0x13 | `{0xc, 0}` | to host: "my data / track is ready" |
| 0x0e | `UpdateNetworkClient` state 10 | 0x13 | `{0xe, 0}` | to host: "every racer has finished here" |
| 0x15 | `StartMenuNetworkGame` `0x004943b0` | 0x0b | `{0x15, 0}` | host pressed start |
| 0x16 | `BroadcastNetworkRaceSetup` `0x00494420` | 0x0b | 0xbc bytes, below | race setup |
| 0x17 | `BroadcastNetworkGo` `0x00494ae0` | 0x4b | `{0x17, 0}` | host: everyone has loaded, go |
| 0x19 | `ScheduleNetworkPeerDeparture` `0x00493760` | 0x4b | `{0x19, id, frame}` | a player left; its racer becomes a computer racer at that frame |
| 0x1b | `0x00494de0` | 0x0b | `{0x1b, 0}` | quit after the race |
| 0x1c | `0x00494e20` | 0x0b | `{0x1c, 1}` | next race (circuit) |
| 0x1e | `0x00494e60` | 0x0b | `{0x1e, 1}` | race again |
| 0x29 | `0x004942f0`-`0x00494370` | 2 | `{0x29, part}` | "send me your part" (1 name, 2 car, 4 character) |

Race setup (0x16), 0xbc bytes (`NetworkRaceSetupMessage`): +0x04 mode,
+0x08 world, +0x0c track, +0x10 laps, +0x14 player count, +0x18 player ids in
grid order (8), +0x38 circuit race count, +0x3c / +0x64 / +0x8c circuit
worlds / tracks / laps (10 each), +0xb4 input delay in frames, +0xb8 random
seed (host's millisecond clock).

Record layout (`NetworkPlayerRecord`, 0x334): +0x00 id, +0x04 name, +0x18
absent time, +0x1c ready / finished, +0x20 received bits (1 name, 2 car,
4 character), +0x24 wait time since start, +0x28 waiting flag, +0x2c
departure frame, +0x30 character parts, +0x40 car (0x2f4). App layer:
+0x27f0 mode, +0x27f4 world, +0x27f8 track, +0x27fc laps, +0x2800 player
count, +0x2804 payload tracker, +0x2a84 chat typing, +0x2a88 host lost,
+0x2a8c circuit count, +0x2a90 / +0x2ab8 / +0x2ae0 circuit worlds / tracks /
laps, +0x2b08 seed.

## How to test

Needs DirectPlay: on Windows 10/11 turn on "Windows features > Legacy
Components > DirectPlay" (Windows usually offers it the first time a game
asks). Allow the game through the Windows firewall when asked (private
networks). The fork writes `%TEMP%\lr2-network.log` (each line starts with
the process id, so two copies can share it): "Network: DirectPlay TCP/IP
ready" means the menu entry is on; every received game message, the race
setup and the host's state changes follow.

Two PCs on one LAN (closest to the original design), or one PC with two
copies:

1. Start copy A: `"LEGO Racers 2.exe" /network /allowmultiple`
   (`/allowmultiple` only matters on one PC). Run it windowed if possible.
2. Start copy B the same way.
3. In A: 2 PLAYER > the network entry (should now be selectable) > HOST
   (first option of menu 0x14, leads to the mode menu 0x15). Choose the race
   (mode, world, track) and driver / car as the menus ask; the lobby (menu
   0x17) opens with A's name.
4. In B: 2 PLAYER > network > JOIN (second option, leads to menu 0x1f),
   choose driver / car. The session list (menu 0x16, up to 5 entries)
   should show "ABC's Game" (A's first three name letters) within 5 s; pick
   it. There is no address field: the list comes from DirectPlay's LAN
   broadcast, which also reaches a session on the same PC.
5. Both lobbies should list both players. Try chat (the lobby's third
   option, then type and press Enter): the line appears on both.
6. In A press START. Expected: both load the same track, a few seconds
   after both have loaded both races start; each player drives their own car
   and sees the other one move.
7. Finish the race on both. A gets the results menu; try AGAIN, then QUIT
   (both should return to the lobby), and in a circuit NEXT RACE.

What to report: which step fails, `lr2-network.log` and any crash.
Things likely to need fixes, in order: the menu path from the lobby into
loading (the fork reuses `/race`'s hand-over from the lobby menu, untested),
the drafted DirectPlay service itself (never run either: enumeration,
connect, the packet and receive queues), lock-step input (racers frozen =
input frames never arrive; racers in different places = desync, see above),
and where "quit" lands in the menus.

On one PC both windows share the keyboard and the save/settings files;
only the focused window reads input, which is enough because each copy only
sends its own player's input. If the unfocused copy stops updating, the
focused one waits for its input (lock-step), so arrange the windows side by
side and expect pauses when switching.

## Left to do

- A real test (above) and fixes from it.
- Leaving: after the host leaves, a client returns to the menus with
  `m_menuState` still 2 (retail code), so a later local game in the same run
  would be treated as a network game; entering 2 PLAYER > network resets it.
  Restarting the game is the workaround.
- A typed-in host address (the DirectPlay draft ignores the TCP/IP "port"
  option and has no address input); needed for play over the internet.
- Replace DirectPlay (see the port section) for a portable build.
- Matching: the eight guard drafts are 30-67%.
