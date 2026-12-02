# LAN network play

Status of the network game (PS2 class `cNetworkControl`, here `NetworkAppLayer`,
`src/network/`) and the DirectPlay service under it
(`ControllerRecordingService`, `src/game/recording/controllerrecordingservice.cpp`).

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
- The handler for the game's own messages is not in the executable at all.
  The senders exist (chat, player data, start, race setup, ready, finished,
  quit/next/again), but no function reads them: the PS2 build's receiving
  side of `cNetworkControl` was not linked into the PC game (it would only be
  reachable through the callback that `Initialize` registers). The same goes
  for every state change after "start pressed": host states 5, 7, 9 and
  client states 6-9, 11 are only ever *read* in the PC code.

Confirmed in the running original (coordinator, 2026-12-02): 2 PLAYER goes
straight to the split-screen menu (ARCADE / LEAGUE / BATTLE / EXIT); no
Network / Host / Join entry is shown, although the strings and code exist.
It is a cut feature.

So finishing network play needs (a) the retail functions drafted from the
disassembly and (b) new code for the parts the PC build never had. Work was
stopped at the coordinator's request before (a) and (b) were written: the
feature is unreachable in retail, so it is not needed for a playable port.

## DirectPlay boundary (for a port)

DirectPlay 8 is used only inside `ControllerRecordingService`
(`src/game/recording/controllerrecordingservice.cpp`): `IDirectPlay8Peer`
(host, connect, enumerate hosts, `SendTo`, roster, close),
`IDirectPlay8LobbiedApplication`, `IDirectPlay8Address` and the two message
handlers `0x004f2fd0` / `0x004f2ff0`. The game talks to it only through the
34-slot dispatch table `ControllerRecordingServiceDispatchView`
(`include/game/recording/controllerrecordingservice.h`). Everything in
`src/network/` uses that table and nothing else, so a port can replace
DirectPlay by providing another implementation of the table (UDP/TCP sockets,
ENet, ...). What the game needs from it:

| Slot | Use by the game |
| --- | --- |
| +0x00 `Initialize(settings, receiveCallback)` | create the transport; `receiveCallback(const LegoU32* message, LegoU32 bytes, LegoU32 senderId)` is called on the game thread from `WaitForInput` |
| +0x18 `SelectServiceProvider` | pick TCP/IP |
| +0x1c / +0x20 / +0x24 | host discovery, cancel, list of found sessions |
| +0x28 / +0x2c | host a session, join session N |
| +0x34 / +0x38 | leave (client / host) |
| +0x3c / +0x40 | "session open for joining" flag |
| +0x44 | connection state (2 = connected, 0 = failed) |
| +0x48 `ProcessValue(data, bytes, flags, playerId, &key)` | send. Flags: 1 guaranteed, 2 sequential, 8 to everyone, 0x10 to the host, 0x40 not to myself; otherwise to `playerId` |
| +0x4c / +0x50 | send completion tracking (`PruneNetworkPayloadKeys`) |
| +0x54 | pump received messages (calls the receive callback) |
| +0x60 / +0x64 / +0x68 | my player id, the host's id, the list of all player ids |
| +0x6c..+0x7c | lock-step controller input: each racer's controller is tied to a player id; the local one sends its input, remote ones wait for theirs (`InputControllerManager::GetControllerInputForOwner`) |
| +0x84 | input recording mode (race start/end) |

Player ids are the service's record values, handed out by the host with the
service's own negative-numbered messages (-1, -10, -100, -1000), which never
reach the game.

## In-race synchronisation

Racers are not synchronised by position. Every machine simulates every racer;
remote racers (session player kind 3, racer `m_control` 3) are driven by
their owner's controller input, exchanged every frame through the service
(lock-step with an input delay of `InputControllerManager::m_unk0x1c`
frames). The host picks the delay from the slowest player's answer time in
the race setup message. The random generators are seeded from the same
message so that weapons and AI agree.

## Inventory

Retail addresses in `0x004935b0`-`0x004953e0` plus the callers elsewhere.
"Draft" means a body transcribed from the disassembly (STUB, unrun).

### Already drafted before this work

| Address | Name | File |
| --- | --- | --- |
| `0x004935b0` | `NetworkAppLayer::NetworkAppLayer` | `network/networkapplayer.cpp` |
| `0x00493680`-`0x004939c0` | allocation size, destructor, reset players, peer departure, host / leave / join from the menus | same |
| `0x004938f0`, `0x00493970`, `0x00493990` | discovery start, host setup, session list | `frontend/secondary/secondarymenubuilder.cpp` |
| `0x00493a40` | `UpdateNetworkAppLayer` (PS2 `UpdateObject`) | `network/networkapplayer.cpp` |
| `0x00493c40` | `UpdateNetworkHost` (PS2 `ProcessServer`) | same |
| `0x00493dd0` | `UpdateNetworkClient` (PS2 `ProcessClient`) | same |
| `0x004942f0`-`0x00494370` | requests for a player's name / car / character (message 0x29) | same (cherry-picked from the audio drafter's `16d8386`) |
| `0x004943b0` | `StartMenuNetworkGame` | same |
| `0x004949a0` | `PrepareNetworkGame` (PS2 `CheckDataIsPresent`) | `network/networkdeferred.cpp` (from `16d8386`) |
| `0x00494cd0`, `0x00495100`, `0x00495130` | network status widget helpers | `frontend/menu/menunetworkstatus.cpp` |
| `0x00494d10`, `0x00494d80` | racer finished, can end race | `game/race/racesupport.cpp` |
| `0x00494f20`-`0x00495390` | text queue, chat, payload tracker | `network/networkapplayer.cpp` |
| `0x00449640` | `SetNetworkRacerState` (PS2 `LegoRacer::SetRacerControl`) | `game/race/racesupport.cpp` |
| `0x004b1400`-`0x004b28e0`, `0x004f2fd0`-`0x004f48c0` | the whole DirectPlay service | `game/recording/controllerrecordingservice.cpp` |

### Placeholders found (guards that stopped the game)

| Address | Was | Now |
| --- | --- | --- |
| `0x004940c0` | `SendNetworkPlayerCar` guard | see progress below |
| `0x00494170` | `SendNetworkPlayerCharacter` guard | |
| `0x00494220` | `SendNetworkPlayerState` guard | |
| `0x00494420` | `BeginNetworkGame` guard | |
| `0x00494670` | `ProcessNetworkMessages` guard | |
| `0x00494a50` | `ConfigureNetworkGame` guard | |
| `0x00494ae0` | `FinishNetworkGame` guard | |
| `0x00494b20` | `InitializeNetworkLocalPlayer` guard | |
| `0x00494de0` | `SendSecondaryNetworkRestart` guard (`secondarydeferred.cpp`) | |
| `0x00494e20` | `SendSecondaryNetworkNextRace` guard (`secondarydeferred.cpp`) | |
| `0x00494e60` | `SendSecondaryNetworkContinue` guard (`secondarydeferred.cpp`) | |

Untouched by scope.py in this range: only the thunks and static initialisers
(`0x00493500`-`0x00493530`, `0x00494ea0`-`0x00494f00`, `0x004953e0`-`0x00495460`).

### Missing from retail (fork code)

| What | Where |
| --- | --- |
| Turning network play on: service `Initialize` with the receive callback, TCP/IP provider, `m_state` 7 | see progress below |
| Receiving the game's messages | |
| Host state changes after "start" | |

## Messages

First word of each game message (the service's own messages are negative).
"Flags" is the `ProcessValue` flag byte.

| Id | Sender | Flags | Layout | Meaning |
| --- | --- | --- | --- | --- |
| 0x01 | `SendNetworkChatInput` `0x00495150` | 0x4a | `{1, WCHAR text[24]}` | chat line "ABC: text" |
| 0x02 | `0x00494170` | 0x4b / 3 | `{2, car[0x2f4], directed}` | a player's car (session player +0x20) |
| 0x03 | `0x00494220` | 0x4b / 3 | `{3, parts[4], directed}` | a player's character parts (+0x324) |
| 0x04 | `0x004940c0` | 0x4b / 3 | `{4, name[0x14], directed}` | a player's name (settings name 0) |
| 0x0c | `ConfigureNetworkGame` `0x00494a50` | 0x13 | `{0xc, 0}` | to host: "my data / track is ready" |
| 0x0e | `UpdateNetworkClient` state 10 | 0x13 | `{0xe, 0}` | to host: "every racer has finished here" |
| 0x15 | `StartMenuNetworkGame` `0x004943b0` | 0x0b | `{0x15, 0}` | host pressed start |
| 0x16 | `BeginNetworkGame` `0x00494420` | 0x0b | 0xbc bytes, below | race setup |
| 0x17 | `FinishNetworkGame` `0x00494ae0` | 0x4b | `{0x17, 0}` | host: everyone has loaded, go |
| 0x19 | `ScheduleNetworkPeerDeparture` `0x00493760` | 0x4b | `{0x19, id, frame}` | a player left; its racer becomes a computer racer at that frame |
| 0x1b | `0x00494de0` | 0x0b | `{0x1b, 0}` | host chose quit after the race |
| 0x1c | `0x00494e20` | 0x0b | `{0x1c, 1}` | host chose next race (circuit) |
| 0x1e | `0x00494e60` | 0x0b | `{0x1e, 1}` | host chose race again |
| 0x29 | `0x004942f0`-`0x00494370` | 2 | `{0x29, part}` | "send me your part" (1 name, 2 car, 4 character) |

Race setup (0x16), 0xbc bytes: +0x04 mode, +0x08 world, +0x0c track, +0x10
laps, +0x14 player count, +0x18 player ids in grid order (8), +0x38 circuit
race count, +0x3c / +0x64 / +0x8c circuit worlds / tracks / laps (10 each),
+0xb4 input delay in frames, +0xb8 random seed (host's millisecond clock).

## Progress

Stopped 2026-12-02 (feature unreachable in retail). Done on this branch:

- The inventory and message table above.
- Cherry-picked `16d8386` (audio drafter): the three part requests
  `0x004942f0`-`0x00494370` and `PrepareNetworkGame` `0x004949a0`.

Nothing else changed; every guard in the "Placeholders found" table is still a
guard. None of them can be reached in a retail-equivalent game, because the
menu entry leading to them is never offered.

Naming notes for whoever continues (from the disassembly, not yet applied):

- `0x004940c0` sends the player's *name* (message 4, record +0x04),
  `0x00494170` the *car* (message 2, record +0x40, 0x2f4 bytes from session
  player +0x20), `0x00494220` the *character parts* (message 3, record +0x30,
  from session player +0x324). The current names (Car / Character / State)
  are off by one. Requests part 1 / 2 / 4 match name / car / character.
- `0x00494670` (`ProcessNetworkMessages`) does not read messages; it is PS2
  `MaintainPlayerData`: copies the service's player id list (into +0x2800 /
  local array), adds new ids to free records, and after 2 s of absence drops
  a player, or, if it was the host, leaves the lobby / hands remote racers to
  the computer and sets +0x2a88 ("host lost").
- `0x00494a50` (`ConfigureNetworkGame`, PS2 `LoadingComplete`): seeds the
  random generator checkpoints (+0x40, +0x44) from +0x2b08, sends 0x0c to the
  host, host state 6 / client state 8, timer 5 s. Called after a track loads.
- `0x00494b20` (`InitializeNetworkLocalPlayer`): copies session player 0's
  parts, car and settings name 0 into my record, received bits = 7; the host
  also stores mode / world / track / laps (+0x27f0..+0x27fc; prints "Server
  thinks there are %d laps") and, for mode 2, the circuit lists from session
  +0x1a6c..+0x1ac8 into +0x2a8c..+0x2b04.
- `0x00494420` (`BeginNetworkGame`, PS2 `ServerStartingRace`): shuffles the
  player ids with up to ten random neighbour-swap passes (float stream 1),
  derives the input delay from the slowest record +0x24 wait time and
  `InputControllerManager` +0x08 / +0x0c, and broadcasts message 0x16 with
  the host's millisecond clock as seed.
- Record layout: +0x18 absent time, +0x1c ready / finished, +0x20 received
  bits, +0x24 wait time since start, +0x28 waiting flag, +0x2c departure
  frame. App layer: +0x27f0 mode, +0x27f4 world, +0x27f8 track, +0x27fc laps,
  +0x2800 player count, +0x2a88 host lost, +0x2a8c circuit count, +0x2a90 /
  +0x2ab8 / +0x2ae0 circuit worlds / tracks / laps, +0x2b08 seed.

## How a port or mod could re-enable it

1. Draft the eleven guards above (straight transcriptions, all small).
2. At start-up (for example in the network object's setup slot, dispatch
   +0x10, today `FoyerManagerInitialize` = `GameObject::Initialize`), call the
   service's `Initialize` with settings (8 players, 5 sessions, packet pool
   large enough for the 0x2fc-byte car message) and a receive callback,
   select the TCP/IP provider (slot +0x18), and set `NetworkAppLayer::m_state`
   (+0x58) to 7. That alone makes menu 3 ("2 PLAYER") offer its option 1,
   text 0x77, which pushes menu 0x14 (host / join) in
   `ApplyMenuConfirmAction`. Keep it behind a command-line option so the
   default stays retail.
3. Write the receive callback (not in the PC executable): store chat, name,
   car and character into the sender's record and set its received bit;
   answer 0x29 requests; on 0x15 move host to state 3 / client to 5; on 0x16
   fill the session (`m_unk0x00` 2, mode, world, track, laps `m_unk0x14`,
   racer count `m_unk0x18`, each player: kind 1 for me, 3 for the others,
   `m_unk0x04` = id, car and parts from the record), set the input delay and
   seed, and start loading as the `/race` option does; on 0x0c / 0x0e mark the
   sender ready; on 0x17 start the client's race; on 0x19 schedule the
   departure; on 0x1b / 0x1c / 0x1e do what the local branches of
   `SecondaryManager::UpdateMenuMode` (results 13 / 9 / 8) do.
4. Something must move the host from state 4 to 5 after `BeginNetworkGame`
   and from 6 to 7 after `FinishNetworkGame` (0x17 is sent without loopback);
   retail has no code for either.

Two instances on one PC should work with DirectPlay's TCP/IP provider (the
host and the client get different ports), but the game holds the "Saracen II"
mutex, so a second copy refuses to start; a test would need two PCs on a LAN
or a build without the mutex check.
