# MASave.sav (the player profile)

Each player profile is a save game on the Xbox's save drive U:
(`XCreateSaveGame("U:\", <name>)`, a folder of its own) holding one game
file, `MASave.sav`. Written by MA 0x00089150 MACampaignManager::SaveProfile,
read by MA 0x00088f90 LoadProfile (and the inlined copies in 0x000893a0,
0x000895b0). All values little endian.

| Offset | Size | Contents |
| --- | --- | --- |
| 0x00 | 4 | the file's size, 0x1884; LoadProfile compares it with the file's size |
| 0x04 | 20 | the signature of the block: XCalculateSignatureBegin(0) (roamable), Update over the 0x186c bytes, End |
| 0x18 | 0x186c | the profile block, a raw copy of the game's memory (player 1 at 0x00386260, player 2 at 0x003849f0) |

A file whose size, reads or signature do not check out is ignored (the
slot keeps what it had); SaveProfile deletes the save when a write fails.

## The profile block

What the code reads and writes (unit G33, `src/game/frontend/PlayerProfile.h`):

| Offset | Type | Meaning |
| --- | --- | --- |
| 0x014 | char[0x40] | the campaign.ini section the campaign is at; "StartCampaign" in a new profile |
| 0x054 | char[0x40] | that section's file (a level `.wdf` or a movie `.mgv`) |
| 0x094 | u8 | a mission's or movie's end is pending: the campaign manager's next Open records it and moves on |
| 0x095 | u8 | the campaign's END was reached (the extra 'Mechs are offered, World::firstAllowedMech) |
| 0x098 | u32 | the missions and movies ended |
| 0x11c | u8 | invert Y |
| 0x11d | u8 | vibration |
| 0x120 | u32 | thumbstick layout: 0 Normal, 1 Southpaw |
| 0x124 | u32 | button layout: 0 Normal, 1 Alternate, 2 Wacky |
| 0x128 | u8 | foot vibration (written with 0x11d) |
| 0x134 | u32 | difficulty: 0 Green, 1 Regular, 2 Veteran, 3 Elite |
| 0x138 | u32 | the last 'Mech's template (offered first in the next mission when allowed) |
| 0x13c | u32 | the vehicle's hit points at the end of the last mission won |
| 0x170 | u32 | the completed steps recorded |
| 0x178 | 0xc4 each | the records: +0x00 char[0x40] section, +0x40 char[0x40] file, +0x90 u32 the ended count then; 29 fit the block |

A new profile (MA 0x00088db0) is zero but for "StartCampaign" and the bytes
0x11c, 0x11d, 0x128 and the dword 0x134 set to 1. The RESET step of
campaign.ini clears the block but for "StartCampaign" (the controller
options and the difficulty too).

## OpenMA

The console's signature key is not available: OpenMA writes the engine
CRC-32 of the block in the signature's first dword and zeros in the rest
(as it does for T:\GlobalSettings.dat), and accepts only that. The save
games live in the user data's `U` folder, one folder per profile with
`SaveMeta.xbx` (UTF-16 `Name=<name>`) and `MASave.sav`.
