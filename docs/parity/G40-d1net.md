# Parity record: G40 (d1Net: CD1Net's object and the local game's session)

## Scope

Unit G40 of the port plan, in part. `CD1Net` (0xb28 bytes, the singleton
0x00389830 made by `CD1Net::Get` 0x001b0600; primary vtable 0x00313664, the
network game interface 0x00313618 at +4, the NAL debug interface 0x00313600
at +8; local/re/maps/net.md 8) is the multiplayer session the App, the menus
and the game ask about: its mode (+0x358: 0 system link, 1 Xbox Live, 2 the
local game without a network), its settings, its players, their 'Mechs and
start places, and the game's rules.

A multiplayer level file holds no `MAPlayer` (DES_RiverCity.wdf has the
terrain, the buildings and twenty `MALevelStart` points). Before the level's
activation `App::GameSession` has the session make one player for each of
its players (0x001b3090 through the player iteration 0x001ab570 and
`CD1Net::CreateRemotePlayer` 0x001b2cc0): an `MAPlayer` under the level's
`MATerrain`, with, for a player on this console, the camera template 0x524
and an `MAInput`, and the 'Mech template the player chose. After the
activation `CD1Net::PlaceStartingMechs` 0x001b2a90 puts each listed
player's vehicle at a start point. Who the players are comes from the
lobby's peers in the network modes and from the session's per-port tables
in the local game, which the multiplayer menus fill (`SetMode` 0x001b1cc0,
`SetupSessionFromGameInfo` 0x001b18b0, a port's 'Mech 0x001af0a0).

This record covers what is ported so far: the object's state, the local
game's set-up and the session's players, placement and time limit's start.
The network modes (the lobby, the messages, the voice) and the per-frame
rules (`CD1Net::Update`, `MANetGame`) are pending (`G40Pending.h`, and
G01's stubs for the frame), as is the network game interface the World
forwards to (CD1Net+4; `World::setNetGame` stays null).

**The direct launch.** `-m:"<name>"` (`App::TryDirectMissionLaunch`
0x000143d0) of a level in `\Multiplay` only sets GameOptions' multiplayer
flag. Nothing on that path calls `CD1Net::Initialize` (only
`MAMenuNetLanList::Open` 0x000906f0 and the two Xbox Live menus do) or
`SetMode`, so the session keeps its constructor's mode 0 and the player
iteration's lobby branch, bounded by the messaging layer's peer slots
(0x00399df8, 0 in the image), passes nobody: the original makes no player
for the level, no camera is set up and the picture stays empty. OpenMA does
the same. The development aid `OPENMA_DEBUG_NET_LOCAL=<pad mask>` (off unless
set) sets such a launch up as the split-screen menus set up a local game of
those pads, so that the multiplayer levels can be looked at without the
menus (G38) and the network (N01-N03, G41).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/net/CD1Net.h/.cpp` | 271 / 557 | M | CD1Net's object, the local game, the players, the start placement; the development aid (O) |
| `src/game/net/G40Pending.h/.cpp` | 62 / 76 | O | the unit's `MA_PENDING` stubs (N03, G41, the voice, CD1Net+4 slot 2) |
| `src/game/player/MAPlayer.h` (+0xb4, +0xbc, +0xd8 setters) | | P | the fields CreateRemotePlayer writes (G03's class) |
| `tests/game/net/test_net.cpp` | 250 | O | the object, the set-up, the iteration's order, the start point choice, the time limit (no data) |
| `tests/game/net/test_retail_net.cpp` | 182 | O | DES_RiverCity: no player without a session; the local game's player made, placed and given slot 1 |

The callers that read CD1Net through stubs until now read the ported
object: G01 (the session, the front end's listener, the loading screen, the
relaunch's teardown), G32 (the game type, the mode, the slots, the play mask,
the time limit and the wait list's player iteration), G33 (the mode, the
play mask), G34 (the controller monitor's play mask) and G37 (the radar's
game type); G34's and G37's stub files are gone.

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `CD1Net::get`, `CD1Net::CD1Net` | `0x001b0600 CD1Net::Get`, `0x001b0240 CD1Net::CD1Net` | verified | made on first use; the ported fields' constructor values: mode, game type and state 0, the slots +0x364 = 0 and +0x368 = 1, the settings 3, 20, 8, 0, 8, 0 (+0x618), the time-limit fields 0, the listener null. The ports' tables (+0x670, +0x680, +0x690) are not written by the constructor (SetMode and the session's set-up are); OpenMA starts them at 0 |
| `CD1Net::destroy` | | openma | the relaunch's teardown: the singleton, the play mask and the local seed back to their start values (the original's process ends) |
| `CD1Net::playMask`, `setPlayMask` | `0x0034e19c`, `0x001a9ff0` | verified | the ports of this console's players; 1 in the image |
| `CD1Net::setMode` | `0x001b1cc0` (named here SetMode) | verified | assembly read: the mode, +0x32d cleared; outside the local game CLobby::SetMode(1 system link, 2 Xbox Live) and the lobby's local players (the play mask's low byte), pending; each port's name the wide "undef" (0x003136c8), 'Mech 0, team 0; mode 0 starts the LAN search and state 2, mode 1 the log-on, +0x35c = 0 and state 7 |
| `CD1Net::setUpSession` | `0x001b18b0 maybe_CD1Net::SetupSessionFromGameInfo` | deviation | assembly read: +0x5c8 cleared; the settings or the defaults on the stack (3, 20, 8, 0, 8, 0); +0x350 the game type; a grinder (6) gets no points and no time limit. The local game: the mission (+0x634), the seven settings (+0x618), the seed 0x0038982c = GetTickCount, each port's team 0, 'Mech 0 and +0x690 = 1. The defaults' seventh dword, copied by the local game, is never written on the original's stack; OpenMA uses 0. GetTickCount is `World::tickCount` (the steady clock's milliseconds, or an input recording's clock while one plays back), `OPENMA_DEBUG_SEED` or a test's value (as GameRandom's). The network modes' hosting and advertising are pending |
| `CD1Net::setPortMech`, `portMech` | `0x001af0a0`, `0x001abb20` | verified | the local game's table; the network modes' message to the peers and the lobby's controller info are pending |
| `CD1Net::forEachPlayer` | `0x001ab570` | verified | the local game (assembly read): the play mask's ports, up from 0 when the mask's first port is the first slot's (+0x364), else down from 3, the mask read again for each port, no filter; each record built as listed in `NetPlayerRecord` (the name the port's string, the port as net id, index and port, the 'Mech and team from the tables, +0x20 "not the first slot", +0x24, +0x26, +0x27, +0x29, +0x2a, +0x2c set, +0x2b the port's +0x690 byte); a false answer ends it with false. The lobby branch (the peers' controllers, sorted by 0x001a9f50 and filtered) needs N03; its bound, the messaging layer's peer slots, is 0 until that layer is initialised, which OpenMA never does yet, so it passes nobody as the original does before initialisation |
| `CD1Net::createPlayers` | `0x001b3090` | verified | CreateRemotePlayer for each player, filter 2 |
| `CD1Net::createRemotePlayer` | `0x001b2cc0 CD1Net::CreateRemotePlayer` | verified | assembly read, in order: the World's level library (+0x98) and its first MATerrain; the team (the record's +0x1c in a free-for-all game type, else +0x14; 0 in a grinder); an MAPlayer created, its description the name narrowed (0x0007ae40), its wide name (0x000d2580), a new UID, appended to the terrain; +0xc2 local, +0xcc port, +0xb4 = global id * 256 + port + 1, +0x90 the team's nation (0x001032e0), +0xb8 net id, +0xc3 set, +0xbc the peer's controller info, +0xd8 the team; its UID registered. A remote player's voice (network modes only) is pending. A local player: SpawnTemplate(library, 0x524, 0, 0, 0) as "<name>'s Camera" (0x00313710, through the 4 KiB debug buffer), appended, +0xb9 (DefaultActive) set; an MAInput "<name>'s Input" (0x00313704) with a new UID, appended, registered. The 'Mech: SpawnTemplate(library, template, 1, 1, 0), appended, the player's nation, +0x194 the template; a local one goes to CD1Net+4's slot 2 (0x001b0850, pending), a remote one gets flags 0x30000; ClonePowerupDrops. OpenMA: without a library, terrain, camera or 'Mech the steps using them are skipped (the original uses them unchecked) |
| `CD1Net::randomSeed` | `0x001acdd0 CD1Net::GetRandomSeed` | verified | the local game's seed; the session's "rseed" (0x001ab210 FindGameInfo) is pending (0, as without a game info) |
| `CD1Net::pickStartPoint` | `0x001b28b0` | verified | assembly read: the start points (0x00389270) of team index 0 or team + 1, looked up in the level library; the (seed mod count)-th (unsigned); none such: the first start point. OpenMA: no start point gives 0 and a UID naming no entity counts as team 0 (the original reads through both) |
| `CD1Net::findPlayerByNetKey` | `0x001adbe0` | verified | the first listed player whose +0xb4 is the key |
| `CD1Net::placeStartingMechs` | `0x001b2a90 CD1Net::PlaceStartingMechs` | verified | assembly read: the seed; for each listed player i (the step 2 pi (0x2eba00) / count rounded to float, the count unsigned through FILD): the vehicle, the team of the player's nation (0x001032f0), +0xd4 = seed + i, the start point picked for seed + i; its position (slot 24), radius = RandomDistance * 0.5 rounded to float, angle = i * step rounded to float, SinCos; x += r sin + cos * 0, z += r cos - sin * 0 (x87, each rounded to float on its store); the player's slot 25, MACorporal::SetPosition, SetHeading(StartOrientation * 57.295776), the vehicle's scene node (+0xa8) slot 12 and slot 13 with SetEuler(orientation, 0, 0). Then the game type read, World::ClearItPlayer, NotIT (4) PickRandomPlayer, +0x744 = 0 and SceneMgr::Update(0) on the World's scene (+0x14, 0x0002fba0 its folded getter). OpenMA: a start point naming no entity leaves the player where it is (the original reads through it) |
| `CD1Net::startSession` | `0x001b27b0` | verified | ClearItPlayer, NotIT picks one, +0x744 = 0 |
| `CD1Net::hasTimeLimit`, `startTimeLimit`, `timeLeft` | `0x001a9ce0`, `0x001aaca0`, `0x001a9d30` | verified | assembly read: the local game's minutes (+0x624, FILD) or the session's (+0x5f0, FILD with the unsigned correction), FMUL 60.0f, FSTP to +0x33c; +0x340 = 0, +0x34c set, +0x344 = the game time as float; the time left +0x33c - +0x340 (x87). G01 called the first two "the network's pre-load" |
| `CD1Net::resetVoice`, `startVoice`, `sendPlayerLoaded` | `0x001ac2b0`, `0x001ac290`, `0x001af190` | verified | nothing in the local game; else the voice manager (0x001cd830, 0x001ce440, NP:live) and a MsgPlayerByte to every peer (G41), pending |
| `CD1Net::listener`, `setListener`, `mode`, `gameType`, `slot`, `settings`, `mission` | `+0x5f8`, `+0x358`, `+0x350`, `+0x364/+0x368`, `+0x618`, `+0x634` | verified | the fields |
| `CD1Net::debugLocalGameMask`, `setUpLocalGame`, App's `m_directMultiplayer` | | openma | development aid `OPENMA_DEBUG_NET_LOCAL=<pad mask>` (1-15), off unless set: a direct launch of a multiplayer level is set up as the menus set up a local game: the slots (the mask's first and second ports, as MAMenuNetLan::Update 0x000926f0), SetMode(2), the play mask, Game::LoadMissionHeader and SetupSessionFromGameInfo with the mission table's game type for the level and the default settings (MAMenuNetNewGame::Update 0x00091830), each port's first allowed 'Mech for its profile (MAMenuNetLanLobby::Open 0x000a1280). The players keep SetMode's "undef" (the menus give the profiles' names) |

## Missing

| MA | What porting it needs |
| --- | --- |
| The rest of the unit's 194 functions: `CD1Net::Initialize` 0x001b14b0, `CD1Net::Update` 0x001b0f90, `CD1Net::Shutdown` 0x001afe60, the network game interface (vtable 0x00313618, 19 slots), the message handlers (the 33-entry map 0x34e240), MANetGame's rules (0x001b0b30 CheckWinConditions, 0x001b0dd0 UpdateTimeLimit, 0x001b0e80, 0x001aee10, 0x001acf50), the connectivity check, the status and error texts | the NAL transport and messaging (N01, N02), the lobby (N03) and the message classes (G41); the frame's stubs are G01's |
| The player iteration's lobby branch (0x001ab570 with peers) | N03's CLobby peers and their CMAPeerInfo controller info |

## Tests

`tests/game/net/test_net.cpp` (no data): the constructor's values and the
image's play mask, restored by `destroy`; no session (the direct launch)
iterates nobody and makes no player; SetMode's port names, 'Mechs and
teams; the session's settings, seed and +0x690, the grinder's limits and the
defaults; a port's 'Mech; the iteration's order for both slot cases, a
record's fields, the false answer; the start point choice over team and
free points with the seed modulo and the fallback; the player by network
key; the time limit.

`tests/game/net/test_retail_net.cpp` (retail): DES_RiverCity loaded and
activated without a session has start points and no player (the black
screen of a direct launch); set up as the local game of pad 1 (the game type
10 from the mission table, the mission's first allowed 'Mech), the player is
made under the terrain before the activation with its camera, input and
'Mech and their fields, is listed after it, is placed at the start point the
seed picks (half its random distance along +z, its orientation), and its
camera takes slot 1.

## Summary

18 rows: verified 15, fixed 0, deviation 1, inferred 0, open 0, openma 2;
missing 2 rows (most of the unit, which needs N01-N03 and G41).
