# The cut network mode

What the PC executable contains of LAN/Internet multiplayer, how far it was
finished, whether it runs today, and the transport the port uses instead of
DirectPlay. Roadmap step 3 (`docs/roadmap.md`), platform-layer stage 10
(`docs/platform-layer.md`). The working notes with every message layout,
record offset and guard draft are in `docs/wip/network.md`.

**Status 2026-12-05:** a two-player network race runs between two copies of
the portable (SDL2) build on one PC over 127.0.0.1, through the new UDP
stand-in for DirectPlay: menus, host, session list, join, lobby with both
players, chat, start, race setup, both tracks loaded, "go", and a race in
lock-step where each copy drives its own car and sees the other one. The
end of the race (results, again / next / quit) and leaving were not reached
in that run. The Windows DirectPlay build was not run: DirectPlay is not
installed on this PC (below).

## Verdict: how complete was it?

The PC release carries most of the PS2 network game, but it was cut before
it was wired up, and the receiving half was never linked:

| Part | In the retail PC exe? |
| --- | --- |
| Menus: 2 PLAYER > SPLITSCREEN / NETWORK (menu 3), HOST / JOIN (0x14), mode menu with a HOST header (0x15), CHOOSE SESSION (0x16, five sessions), LOBBY (0x17: START GAME, LOCK GAME / UNLOCK GAME, CHAT, player list of 8, chat history, chat input), the shared name / racer / car menus | yes, complete (builders `frontend/secondary/secondarymenubuilder.cpp`, confirm handler `secondarymenuactions.cpp` 0x00420d30, list refresh `secondarymenunetwork.cpp` `RefreshMenuNetworkList` 0x00422d60, status widgets `frontend/menu/menunetworkstatus.cpp`); strings NETWORK, HOST, JOIN, CHOOSE_SESH, LOBBY, START_GAME, LOCK_GAME, UNLOCK_GAME, CHAT, CONNECTING, CONNECTFAIL, CONNECTLOST, INTERNET (unused) |
| Session layer (PS2 `cNetworkControl`, here `NetworkAppLayer`, `network/networkapplayer.cpp`, 0x004935b0-0x004953e0): host / client state machines, player records (name, car, character), chat, every *sender* | yes |
| DirectPlay 8 service (`ControllerRecordingService`, `game/recording/controllerrecordingservice.cpp`, 0x004b1400-0x004b28e0 and 0x004f2fd0-0x004f48c0, behind a 34-slot dispatch table): peer, enumeration, host, connect, send, player ids, receive queue | yes |
| Lock-step input (`InputControllerManager::GetControllerInputForOwner` 0x004b8250 in `controllerrecordingquery.cpp`, and the service's `RecordInput` / `ReceiveRemoteInput` / `RequestInputFrame` / `SendRequestedInput`) | yes |
| Race side: network racers (`LegoRacer` control 3, `SetNetworkRacerState` 0x00449640), "racer finished" / "can end race" (`racesupport.cpp` 0x00494d10 / 0x00494d80), results-menu senders for quit / next race / again (`secondarymanagerlifecycle.cpp`) | yes |
| Anything that **opens** menu 3 | **no**: 2 PLAYER pushes the split-screen menu 0x13 directly (0x00420dd6) |
| Anything that **initialises** DirectPlay (service slot +0x00, 0x004b1550) or sets `NetworkAppLayer::m_state` to 7 (needed for the NETWORK entry) | **no** |
| The receiver of the game's own messages (chat, player data, start, race setup, go, ready, quit / next / again) | **no**: not linked into the PC exe |
| The host's state changes after "race setup sent" and "go sent" | **no** (only read, never written) |

So: menus, session layer, transport and lock-step were finished and
shipped as dead code; the glue (start-up, menu entry, receive handler, host
progression) was missing. Nothing in the race code is a stub: once the
inputs flow, the race runs as a normal race in which the other player's
car is driven by its owner's input.

## How the fork reaches it (`/network`)

Fork code, off unless the option is given; without it the game is retail:

1. `network/networkfork.cpp` `InitializeNetworkAppLayer` (the network
   object's setup slot): with `/network` it calls the service's
   `Initialize` (sizes for 8 players, 5 sessions, packet pool), the receive
   handler `ReceiveNetworkMessage`, picks the TCP/IP provider, clears the
   player slots and sets `m_state` 7. It logs to `%TEMP%\lr2-network.log`.
2. `secondarymenuactions.cpp` (0x00420d30): with `m_state` 7, 2 PLAYER opens
   menu 3 (SPLITSCREEN / NETWORK) instead of the split-screen menu.
3. `ReceiveNetworkMessage` handles every game message; the host's missing
   state changes are `AdvanceNetworkHostAfterBroadcast`.
4. `/allowmultiple` lets a second copy start on the same PC.

Fixed in the drafts on the way (all STUB functions or fork code, the
matching build keeps 2276 exact): the player number of a new DirectPlay
player comes from the service's +0x18 counter (the draft counted records
twice, 0x004f3100); `ConnectToSession` passes the connect's own handle
+0x5c (0x004b22c0); `ReceiveRemoteInput` finds the sender by player number,
not DirectPlay id (0x004f44c0; with the id both copies hung at the start
line, each asking the other for input it had already received); and the
player slots start at key -1 (retail clears them only when leaving, so in
the first session a joiner never got a slot and stayed at CONNECTING).

## What goes over the wire

Lock-step, inputs only. No positions, speeds or other state are sent
during a race; every copy simulates every car.

- **Lobby and set-up** (guaranteed, ordered): name (0x04, 28 bytes), car
  (0x02, 764 bytes: the whole car build), character (0x03, 24 bytes),
  "send me your part" (0x29), chat (0x01, 52 bytes: 24 UTF-16 characters
  already formatted "ABC: text"), start (0x15), ready (0x0c), race setup
  (0x16, 188 bytes: mode, world, track, laps, grid of player ids, circuit
  lists, input delay, random seed), go (0x17), all finished (0x0e), player
  left (0x19), quit / next race / again (0x1b / 0x1c / 0x1e). Layouts:
  `docs/wip/network.md`, "Messages".
- **The service's own messages** (negative first word, never seen by the
  game): -1 / -10 agree on player numbers (the host numbers players in
  joining order and tells everyone); -100 is one input frame
  `{-100, player, input word, frame}` (16 bytes); -1000 asks a player to
  send a frame again.
- **Rate**: one input frame per simulation step, 30 per second. A client
  sends its frames to the host (not guaranteed, sequential); the host sends
  its own and relays each client's to everyone, so the host sends 60
  datagrams a second with two players (measured: 6388 in 106.5 s), a client
  30. Each frame is 24 bytes of game data (8-byte packet header + 16).
- **Delay and recovery**: the host picks an input delay from the slowest
  player's answer time (5 frames, 167 ms, on loopback) and seeds the random
  generators from the race setup. A copy that needs a frame it has not got
  stops (a busy wait in `RequestInputFrame`) and asks again every 90 ms.
  Determinism is therefore essential; the risks are listed in
  `docs/wip/network.md`, "Determinism".

## Does it run today?

**Windows DirectPlay build (the matching build, and any build with
`LR2_HOST_NETWORK_DPLAY`): not on this PC, not tried.** Checked without
enabling anything: `C:\Windows\SysWOW64\dpnet.dll` is 8 KB with the file
description "DirectPlay Stub" (original name `wcodstub.dll`); the COM
class `CLSID_DirectPlay8Peer` is registered to it; the servicing packages
`Microsoft-Windows-DirectPlay-OC-Opt-*` are staged (state 64), not
installed (112). Creating the peer would make Windows offer to install the
"DirectPlay" legacy feature, so `/network` was not started with this build.
To try it, the user turns on Windows Features > Legacy Components >
DirectPlay; Windows may then also ask about the firewall.

**Portable SDL2 build with the UDP stand-in: yes, on one PC.** Two windowed
copies (`/network /allowmultiple`, private `/savedir` folders, `/nomusic`),
sockets on 127.0.0.1 only (no firewall question appeared):

| Step | Result |
| --- | --- |
| 2 PLAYER > SPLITSCREEN / NETWORK > HOST / JOIN | menus shown (first time this menu has been seen) |
| Host: ARCADE > Sandy Bay > Dig-a-Brick > 2 laps > name > racer > car > confirm | lobby with the host's name, START GAME / LOCK GAME / CHAT / EXIT |
| Join: name > racer > car > confirm | CHOOSE SESSION lists "1UP'S GAME" within a second |
| Choose it | both lobbies list both players; name, car, character exchanged |
| Host chat "HI THERE" | appears on both screens as "1UP: HI THERE" |
| START GAME | start, ready, race setup (input delay 5, shared seed), both load the track, ready, go |
| Race | both copies race at 60 fps; holding accelerate on one moves its car on both screens; at the same race time (00:55.70) both minimaps show the two cars at the same places (colours swapped: own and other), positions 1st / 2nd agree; a respawn of the client's car shows on both at the same second |

Evidence (outside the repository): `E:\lr2-work\network\evidence\`
(`race-host.png`, `race-join.png`, the test logs and network logs). Exact
determinism was not proven (the copies' test logs sample positions at
slightly different times); a frame-indexed check would.

Not tried yet: finishing the race and the results menu (again, next race,
quit), leaving or losing a player mid-race, three or more players, two
PCs on a LAN, the DirectPlay build.

Seen and not fixed:

- On the host the lobby's player list and chat history stay drawn over the
  race (the client's are closed). The fork's hand-over from the lobby to
  loading (`ReceiveRaceSetup` -> `ReturnToController(1)`) skips whatever
  closes those widgets on the client.
- Typing in the chat needs real typed text (WM_CHAR); the test hooks' key
  scripts press keys only. `LR2_SDL_EVENTS="62:text HI_THERE;66:tap Return"`
  types into the SDL build. The SDL build did not send Enter / Backspace as
  characters at all, so the chat could not be sent or left; fixed in
  `hostappsdl.cpp`.

## The transport seam (platform-layer stage 10)

**Where:** at DirectPlay's own interface, not at the service's 34-slot
table. `platform/host/hostnetworktypes.h` declares, for builds without
DirectPlay, the DirectPlay 8 records and the 14 interface methods the
service calls (`IDirectPlay8Peer`: Initialize, EnumServiceProviders,
EnumHosts, CancelAsyncOperation, Connect, SendTo, GetSendQueueInfo, Host,
SetPeerInfo, GetPeerInfo, Close, TerminateSession; `IDirectPlay8Address`:
SetSP, Duplicate; the lobby object's Initialize / Close), and
`src/platform/host/hostnetworkudp.cpp` implements them. Why there:

- the service (2,400 lines: the receive queue, packet pool, send tracking,
  player numbering, lock-step input with resend requests) stays one piece
  of recovered code for every build; only what DirectPlay did changes;
- the matching build is untouched: it keeps retail's `CoCreateInstance`
  and the SDK headers, and compiles the new unit to an empty object
  (`tools/fork/objcmp.py`: no other object changed for the seam);
- the objects keep COM's first three slots, because the service releases
  addresses through `IUnknown*`.

Selection (`platform/host/hostconfig.h`): `LR2_HOST_NETWORK_DPLAY` on Windows
without SDL (as before); otherwise `LR2_HOST_NETWORK_UDP` on Windows and
POSIX; neither on consoles (the game then offers no network play). The
modern build links `ws2_32.lib`.

**Protocol** (this file's own, not DirectPlay's wire format):

- One UDP socket per copy. The host binds `LR2_NET_PORT` (default 2302,
  DirectPlay 8's port); others bind any free port.
- Every datagram starts with "L2", a version, a kind, the session token
  (random, from the host) and the sender's id; payloads are the game's
  messages unchanged.
- Find sessions: a query every second to 127.0.0.1, to the addresses in
  `LR2_NET_HOSTS` (`a.b.c.d[:port],...`; the menus have no address field)
  and, with `LR2_NET_LAN=1`, to the LAN broadcast address. The host answers
  while the game's handler accepts the query (LOCK GAME refuses).
- Join: the client repeats its request every 0.5 s for up to 6 s; the host
  asks the game (INDICATE_CONNECT), gives the new player an id and the list
  of players with their addresses, and tells the others. Copies then send
  to each other directly (DirectPlay 8's peer-to-peer mesh). Player
  creation is reported in the host's order (host, others, self) so the
  service numbers players alike everywhere.
- Guaranteed sends: a reliable ordered channel per pair (sequence numbers,
  cumulative acknowledgements, resent every 100 ms, the player dropped
  after 10 s without an acknowledgement). Other sends are one datagram.
  Sends to everyone come back to the sender unless "no loopback"; every
  send not marked "no completion" reports completion (the service frees
  its packet then).
- Keep-alive every 0.5 s; a player silent for 8 s is destroyed; when the
  host goes (or closes) the session ends on every client.
- The game's handler is called on the network thread, as DirectPlay calls
  it on its own threads; the service already queues what the game thread
  must handle.
- `LR2_NET_LOG=<file>` writes a trace (joins, every send with its first
  word, every event handed to the game).

**Tests:** `tests/test_network_udp.py` (unittest) builds
`tests/network/udpnet_test.cpp` with Visual Studio 2022 and runs a host and
two joining peers in one process over 127.0.0.1: 61 checks (find, join,
player lists and flags, sends to one / everyone / self, loopback and no
loopback, 50 guaranteed messages in order, a locked session, leaving, the
end of the session, starting again). `tools/fork/portable_check.py` compiles
the unit and the service with clang-cl (UDP) and GCC (no backend).

**Limits and what a port still needs:**

- Payloads are native byte order and the service's queued records assume
  32-bit pointers (`DPNMSG_RECEIVE` is copied as 0x18 bytes and the data
  read at +0x20): a 64-bit or big-endian build needs that queue made
  layout-independent, and copies of different byte order cannot play
  together.
- No NAT traversal, encryption or authentication: LAN or a forwarded port
  only. Over the internet the host forwards UDP 2302 and the others set
  `LR2_NET_HOSTS`; a typed address in the menus would be better.
- `LR2_NET_LAN=1` binds every interface; Windows will then ask about the
  firewall the first time (the user's decision; not done here).
- The Wii needs a socket backend (or stays without network play).
- Lock-step needs identical simulation on every machine: one float mode
  everywhere (SSE, no fast-math), no per-machine random numbers or
  wall-clock time in the simulation (`docs/wip/network.md`, "Determinism").

## How to run it (one PC)

```sh
python tools/fork/build_modern.py --sdl2 <SDL2-2.32.10> --build-dir E:/lr2-work/network/sdl --jobs 4
python tools/fork/quick_test.py --exe "E:/lr2-work/network/sdl/LEGO Racers 2.exe" --name host \
    --seconds 600 --shots 5 --game-args "/network /inputlive live.txt"
python tools/fork/quick_test.py --exe "E:/lr2-work/network/sdl/LEGO Racers 2.exe" --name join \
    --seconds 600 --shots 5 --game-args "/network /inputlive live.txt"
```

Then drive each copy by appending to its `live.txt` (`docs/testing.md`):
host `DOWN, RETURN` (2 PLAYER), `DOWN, RETURN` (NETWORK), `RETURN` (HOST),
then `RETURN` through mode, world, track, laps, name, racer, car and the
confirmation; join the same with `DOWN, RETURN` for JOIN, then `UP, RETURN`
on the session. Give one copy `/nomusic` if it has none (two copies
playing the same music file hang). `lr2-network.log` in each copy's TEMP
folder shows the game messages and the host's states. For the UDP trace
or typed chat, start the copies directly with `LR2_NET_LOG` /
`LR2_SDL_EVENTS` set (quick_test starts them through Explorer, which does
not pass the environment).
