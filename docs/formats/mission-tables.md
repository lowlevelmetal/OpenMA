# Mission tables (campaign.ini, MissionTitles.txt, MissionList.ini, MissionEntryTable.ini)

[Engine INI](engine-ini.md) files in Common.mgf that list the campaign and
the multiplayer maps. Reader: `src/fmt/MissionTables.h`. Parity:
[../parity/fmt.md](../parity/fmt.md). The front-end map
(`local/re/maps/frontend.md` section 6) has the screens that use them.

## `\Missions\campaign.ini` (MACampaignManager)

A chain of sections, each one step of the campaign. The manager keeps the
current section's name (initially `StartCampaign`; `Error` once a section is
missing):

* `ReadState` (`0x898c0`): `FindSection("[<name>]")` (a miss renames the
  current section `Error`); `levelsetup` (bool); `type` (`"%s"`, `_stricmp`):
  `INIT` 0, `END` 1, `LEVEL` 3, or 2 when `levelsetup` is true (the briefing
  and mech selection run first), `MOVIE` 4, `RESET` 5, anything else -1;
  `next` (read, not kept); `file` (`"%s"`, the level `.wdf` or movie `.mgv`;
  kept from the previous section when missing).
* `AdvanceState` (`0x897d0`): the section's `next` becomes the current name
  (a missing `next` keeps the name).
* `EvaluateState(advanceFirst)` (`0x89b40`): nothing once the name is
  `Error`; otherwise optionally advance, read, and when the step is INIT
  advance and read once more.

Retail: StartCampaign (INIT), the cinemas OpeningCinema and Dropship_Crash,
Mission01, Grassland_Ambush, Missions 02-05, Wasteland_Tease, 06a, 06b, 07a,
07b, 09, 10, 12, 13, 15a, 15b, 17, 18, 19, 20a, 20b, ClosingCinema, then
EndCampaign (END). `levelsetup` is false for 06b, 07b, 09, 15b and 20b.

## `\Missions\MissionTitles.txt` (`0x8abf0`)

`[Missions]`, then every `file` line (`NextKey`) scanned `"%s %d %d"` = the
`.wdf` or `.mgv` name, the title text id and the mission number; lines with
fewer than three fields are skipped. Retail: 20 missions and the 5 movies
numbered 50-54. (The file's own comment names a fourth field, a description
id, that the reader does not take.)

## `\Missions\MissionList.ini` (`0xb7b40`)

`[Missions]`, then every `file` line scanned `` "%[^"]`` (quoted); the name
without folder or extension goes into the mission barrel. The front end then
adds every `D:\Missions\*.wdf` not listed. Retail: the 20 campaign missions.

## `\Multiplay\MissionEntryTable.ini` (`0xcb830`)

`[Missions]`, then every `file` line scanned `"%s %d %d %d"` = the `.wdf`,
the game type, the title text id and the description text id; at least three
fields, the description 0 when missing. A game type outside 1..12 becomes 0
(generic): 1 TeamLastManStanding, 2 ObjectiveRaid, 3 Destruction (team), 4
NotIT, 5 TeamKOTH, 6 Grinder, 7 Race, 8 TeamTerritories, 9
FFALastManStanding, 10 FFADeathmatch, 11 FFAKOTH, 12 FFATerritories (the
file's comment).

Retail: 30 rows, one per multiplayer `.wdf` (DES 6 maps with type 10, LMS 6
with 9, IT 6 with 4, TDES 5 with 3, TLMS 5 with 1, GRI 2 with 6); title ids
672-683, each description id one more than its title id. `MissionEntry.ini`
beside it is not read by the game.
