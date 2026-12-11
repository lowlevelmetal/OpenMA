# Parity record: G33 (the campaign and the single-player menus)

## Scope

Unit G33 of the port plan: the campaign's runner (`MACampaignManager`,
MACampaignManager.cpp: campaign.ini, the mission select, the profiles and
their saves), the player profile block and MASave.sav, and every front-end
screen of the campaign and single player: the profile choice and set-up,
the difficulty, the on-screen keyboard, the campaign menu, the credits, the
campaign movies, the pause menu and the objectives, the options, volume and
controller menus (with their in-game variants), the 'Mech and mission
choice, the 'Mech statistics, the confirmation dialogs and the attract
screen.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/frontend/PlayerProfile.h/.cpp` | 189 / 224 | M | the profile block (0x00386260, 0x003849f0), the names (0x00384078, 0x00383ff8), 0x00088db0's body; MASave.sav (P layout, O signature) |
| `src/game/frontend/SaveGames.h/.cpp` | 76 / 265 | O | XCreateSaveGame / XFindFirstSaveGame / XDeleteSaveGame / GetDiskFreeSpaceExA("U:\") and the Z: utility drive (XAPI, replaced) |
| `src/game/frontend/MACampaignManager.h/.cpp` | 202 / 792 | P | 0x00088c90-0x0008b640, vtable 0x2f1370 |
| `src/game/frontend/MACampaignMovie.h/.cpp` | 70 / 127 | P | 0x00097870-0x00097c0d, vtable 0x2f2e90 |
| `src/game/frontend/MAPlayerProfileSelect.h/.cpp` | 159 / 506 | P | 0x00095460-0x00095fbf, 0x00098d90-0x00099a1c, vtables 0x2f27d0, 0x2f31c8 |
| `src/game/frontend/MAPlayerSetup.h/.cpp` | 186 / 482 | P | 0x00097c10-0x00098d86 (and 0x00098850), vtables 0x2f2f40, 0x2f3010, 0x2f30f0 |
| `src/game/frontend/MAMenuConfirm.h/.cpp` | 89 / 139 | P | 0x00096d60-0x0009709d, 0x000a2cd0-0x000a2e2d, vtables 0x2f2ad8, 0x2f2b98, 0x2f40a0 |
| `src/game/frontend/MAMenuSelect.h/.cpp` | 110 / 212 | P | 0x00096b80-0x00096d5e, 0x000a3c00-0x000a4079, vtables 0x2f2a10, 0x2f45a0, 0x2f4660 |
| `src/game/frontend/MAMenuOptions.h/.cpp` | 78 / 103 | P | 0x00099a20-0x00099bc3, 0x000a3a70-0x000a3bfe, vtables 0x2f32d8, 0x2f44d0 |
| `src/game/frontend/MAMenuCredits.h/.cpp` | 105 / 198 | P | 0x00097300-0x0009786a, vtable 0x2f2dd8 |
| `src/game/frontend/MAMenuPause.h/.cpp` | 120 / 414 | P | 0x000a17b0-0x000a2929, vtables 0x2f3d68, 0x2f3e58 |
| `src/game/frontend/MAGenericLoadingScreen.h/.cpp` | 58 / 103 | P | 0x000a2930-0x000a2b8e, vtable 0x2f3f38 |
| `src/game/frontend/MAMenuSettings.h/.cpp` | 237 / 446 | P | 0x000970a0-0x000972f6, 0x000a2e30-0x000a3a6d, vtables 0x2f4158, 0x2f2d38, 0x2f4228, 0x2f43e0, 0x2f2c78 |
| `src/game/frontend/RegisterG33.cpp`, `G33.regunit` | 87 / 1 | P | 0x002347a0, 0x002348e0, 0x00234920-0x00234a93, 0x00234bc0-0x00234c13, 0x00234c40-0x00234d13 |
| `src/game/frontend/G33Pending.h/.cpp` | 79 / 107 | O | pending stubs (PLAN 4.7) |
| `tests/game/frontend/test_campaign.cpp` | 341 | O | unit tests |
| `tests/game/frontend/test_retail_campaign.cpp` | 98 | O | the retail campaign.ini from a new profile to the Mission01 briefing, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0x88c90-0x8b640, 0x95460-0x95fbf,
0x96b80-0x99bc3, 0xa17b0-0xa2b8e, 0xa2cd0-0xa4079 and the static initialiser
stubs; 292 functions and 3 bodies without a function (0x98bc3, 0xa342b,
0xa36cb: all NOP padding, read with REA). One function outside every unit,
0x00098850 MAKeyboardNameEntry::OnActivate (the keyboard's slot 21; its
address range fell between two STLport helpers), is ported here.

Classes: `MACampaignManager` (0x74 bytes), `MAPlayerProfileCampaignSelect`
(0x7c), `MAPlayerProfileSelect` (0x7c), `MAPlayerSetupEdit` (0x58),
`MAPlayerDifficultySelect` (0x70), `MAKeyboardNameEntry` (0x74),
`MACampaignMenuMain` (0x54), `MACampaignMovie` (0x54), `MAMenuCredits`
(0x74), `MAMenuPause` (0x6c), `MAMenuObjectives` (0xb4),
`MAGenericLoadingScreen` (0x54), `MAMenuOptions` (0x54), `MAMenuVolume`
(0x80), `MAMenuInGameVolume` (0x80), `MAMenuControllerConfig` (0x78),
`MAMenuControllerOptions` (0x64), `MAMenuInGameControllerOptions` (0x64),
`MAMenuMechSelect` (0x5c), `MAMenuMechStats` (0x54), `MAMenuNewMission`
(0x54), `MAMenuConfirmRestart`, `MAMenuConfirmQuit`,
`MAMenuConfirmMechSelection` (0x54 each), all RuntimeClasses deriving from
MAGoGuiDispatch (27 slots). `Class_2f30e8` (vtable 0x2f30e8, the C++
`exception` the STLport string helpers throw) is library code: replaced.

How it was read: every function with REA (`batch_decompile` /
`procedure_pseudo_code`); the assembly of every function whose arguments
the pseudocode lost or that stores floats or calls `_ftol2` (0x00089d60,
0x0008a080, 0x0008a830, 0x00088db0, 0x00095470, 0x00095550, 0x00095640,
0x00095760, 0x00095890, 0x00095ec0, 0x00096c70, 0x00096ed0, 0x00097370,
0x00097df0, 0x00099690, 0x000a2110, 0x000a2f40, 0x000a3020, 0x000a3ff0);
the constants 0x002f2dd4 (480.0f), 0x002e8dc0 (1.0f), 0x002e97f8
(65535.0f, 0x477fff00), 0x002eebb0 (0x37800080, 1.5259022e-05f), the
static data 0x0034aeb8 (1), 0x0034aed8 (-2), 0x0034b18c (1), the
on-screen keyboard's key table 0x0034b1e4 (44 rows of 0x18 bytes; the
sixth dword of each row is a row number nothing reads), the strings
0x002f12f0-0x002f1370 ("file", "next", the step names, "mi") and the
ICF-shared setter 0x00216f80 (`mov [ecx+0x11c], arg`), as bytes; the
vtables from `local/re/index/vtables.tsv`; the class id globals through the
registration stubs.

x87: no function of the unit is on the plan's x87 review list. The two
`_ftol2` callers keep the x87 expression in `X87` and round where the
original stores: 0x00097370 (FLD 1.0f, FDIV the page time, FMUL the double
frame time, FMUL 480.0f, FADD the fraction; `ftol32`; the fraction FSUBR
then FSTP to a float) and 0x000a2f40 (the slider's float times 65535.0f,
`ftol32`). 0x000a3020's slider position is FILD of the volume times the
float 1.5259022e-05f, rounded once by the FSTP of the argument.

## Functions

### The profiles and the saves (`PlayerProfile`, `SaveGames`)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `PlayerProfile::setDefaults` | `0x00088db0 MACampaignManager::ResetProfile` (its body; inlined in 0x00088e10, 0x00089ac0, 0x0008b060) | deviation | 0x61b dwords zeroed, "StartCampaign" at +0x14 (14 bytes with the NUL), bytes +0x11d, +0x11c, +0x128 and dword +0x134 set to 1. OpenMA takes the four values (and the layouts +0x120/+0x124, 0 in the original) from `profiles::newProfileDefaults()`, the settings page's [Game]; their defaults are the original's |
| `PlayerProfile` accessors | the field reads and writes of the whole unit (0x00386260 + off) | verified | the block is kept as bytes (MASave.sav is a raw copy); offsets in the header. A record write past the block (the original writes on into the next globals after 29 records) is dropped (OpenMA) |
| `ProfileName` | the 64-wide-character names 0x00384078, 0x00383ff8 | verified | wcscpy cut to 63 characters (OpenMA: the original's sources are shorter); `readBytes` keeps the bytes it does not replace, as StreamIO::Read does |
| `profiles::reset` | — | openma | a new process's zeroed data (registerG33 runs it at every boot and relaunch) |
| `masave::encode` / `decode` | `0x00089150 SaveProfile` / `0x00088f90 LoadProfile` (the file) | deviation | size dword 0x1884, 20-byte signature, the 0x186c bytes; load needs size == file size, both reads whole and the signature. The signature is XCalculateSignature with the console's key in the original; OpenMA signs with the engine CRC-32 of the block in the first dword (as GlobalSettings.dat). A console's save is rejected, as a bad signature is |
| `savegames::*` | XCreateSaveGame, XFindFirstSaveGame/XFindNextSaveGame/XFindClose, XDeleteSaveGame, GetDiskFreeSpaceExA("U:\") (XAPI) | deviation | OpenMA's store: one folder per save under the user data's U folder (SaveMeta.xbx with the name, the game's files), in memory without a folder. Saves list in creation order, the folder's by folder name (the Xbox's directory order is not reproducible) |
| `utilitydrive::*` | StreamIO on Z: (0x00088cd0, 0x00088e10, 0x000895b0) | deviation | Z:\TempMAData\TempProfileNames.dat and z:\tempprofile.dat kept in memory for the process (files map 11: OpenMA's relaunch is in-process); `_mkdir` and SetPackagesEnabled around the write are not needed |

### MACampaignManager

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| ctor, `create`, dtor, `runtimeClass`, `description` | `0x0008a4e0 ctor`, `0x0008a780 Create`, `0x0008a530 dtor`, `0x0008a810 ScalarDeletingDtor`, `0x00088c90 GetRuntimeClass`, `0x0008a520 GetDescription` | verified | not kept on the back stack, no background; the dtor deletes the form (and STLport's vector dtor 0x0008a3a0 is std::vector's) |
| `cacheProfileNames` | `0x00088cd0 CacheProfileNames` | deviation | both names, 64 wide characters each (WriteWide), to Z:\TempMAData\TempProfileNames.dat (utility drive in memory) |
| `setProfileName` | `0x00088d70 SetProfileName` | verified | slot 0 or any other value player 2's, then the cache |
| `resetProfile` | `0x00088db0 ResetProfile` | verified | player 1's block new |
| `newProfile` | `0x00088e10 NewProfile` | verified | player 1's block new, written raw to z:\tempprofile.dat |
| `saveGameExists` | `0x00088f10 SaveGameExists` | verified | the saves enumerated until the name matches |
| `loadProfile` | `0x00088f90 LoadProfile` | verified | empty name, slot not 0/1 or no save: false and the slot untouched |
| `saveProfile` | `0x00089150 SaveProfile` | verified | OPEN_ALWAYS, the header and the block; a failed write deletes the save |
| `persistProfileNames` | `0x000892b0 PersistProfileNames` | verified | "profile_1"/"profile_2", (wcslen + 1) * 2 bytes, only non-empty names |
| `restoreProfileNames` | `0x00089330 RestoreProfileNames` | verified | |
| `reloadProfiles` | `0x000893a0 ReloadProfiles` | verified | player 1's LoadProfile inlined, player 2's called |
| `anySaveGameExists` | `0x00089560` (named Helper_89560) | verified | renamed AnySaveGameExists |
| `loadCurrentProfile` | `0x000895b0` (named LoadCurrentProfile) | verified | the original reads 0x40 bytes per name although 0x80 were written: player 2's name comes from bytes 0x40-0x7f, the second half of player 1's buffer (kept; test `CachedNamesReadBackAsTheOriginalDoes`) |
| `createDefaultProfile` | `0x00089ac0 CreateDefaultProfile` | verified | App::Run's start; "MechWarrior" saved unless it exists |
| `evaluateState` | `0x00089b40 EvaluateState`, with `0x000898c0 ReadState` and `0x000897d0 AdvanceState` (fmt's `Campaign::read`/`advance`, foundation-part) | verified | campaign.ini loaded per call (-1 without it); "Error" stops; INIT stepped over once; the file copied after each read that names one; a missing section renames the current one "Error" |
| `lookupMissionTitle` | `0x00089d00 LookupMissionTitle` | verified | outputs untouched when no row matches |
| `onMissionEnd` | `0x00089d60 OnMissionEnd` (assembly read) | verified | "mretry" off; not ended: +0x94 set; ended: +0x98 + 1 and by the end reason (+0x11c): 0 mission select; 1/3 mission select, or with the restart (+0x86) "mission_sel" 0 and "mretry" 1, the last 'Mech (+0x138); 2 +0x94 unless "mi", the last 'Mech and the vehicle's hit points (+0x13c), "mission_sel" (1 for a replay). The temporary copy of GameOptions' allowed 'Mechs is not made. The profile saved under player 1's name |
| `loadLevel` | `0x0008a830 LoadLevel` (assembly read) | verified | \Missions\<file> into GameOptions +0x00, the 0-23 counter 0x00383a70, the header (Verify "Campaign System - Level Not Found", line 0x296), then player 1's 'Mech: the profile's +0x138 when the mission allows it, else the first allowed one (the player's vehicle UID is read and dropped, as there) |
| `onActivate` | `0x0008aa40 OnActivate` | verified | item 0 continues from the profile's section (the profile's file for a movie), item n replays record n-1 ("mi" = n-1) |
| `loadMissionTitles` | `0x0008abf0 LoadMissionTitles` (fmt `readMissionTitles`, foundation-part), `0x0008aba0`, `0x0008a9e0` (STLport erase), `0x0008ac95`, `0x0008aca0` (the loop's tail) | verified | rows with three fields; 0 without [Missions] |
| `populateMissionSelect` | `0x0008ada0 PopulateMissionSelect` | verified | the barrel (the root's first exact MAComponentCycle) filled with the records' titles (values 1..n) and, unless the campaign is finished, "continue" (value 0) selected; the first record's (then the current) picture and description. The lookup's outputs carry over between rows, as there |
| `update` | `0x0008a080 Update` (assembly read) | verified | no form: the next command; a new barrel choice shows SelectMission%.2d.tif and title + 1 (0xe from mission 50). OpenMA: a file without a row shows mission 0 (the original's locals are uninitialised) |
| `open` | `0x0008b060 Open` | verified | music on, the profile reloaded, "mission_sel", the mission select or the step (END: finished, mission select; LEVEL with set-up: briefing; LEVEL: command 4; MOVIE: the movie; RESET: the profile cleared but for "StartCampaign" (the options too), saved, the step re-read, OnMissionEnd(false)); "menu_start". OpenMA: without a form no barrel is filled (the original reads the missing form) |
| `close` | `0x00088ca0 Close` | verified | OpenMA also forgets the form's components (the original keeps stale pointers until the next form's are found) |
| `campaign::*` | 0x00383a30, 0x003839f0, 0x00383a74-0x00383a76, 0x00383a70, 0x0034aeb8, 0x0034aed8 | verified | the globals; `campaign::gameFiles` is OpenMA's way to the engine's FileManager singleton (MA 0x00026790) |

### The screens

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| MACampaignMovie ctor/create/dtor/runtimeClass/description | `0x00097880`, `0x000978f0`, `0x00097960`, `0x00097af0`, `0x00097870`, `0x000978a0` | verified | |
| `MACampaignMovie::open` | `0x000979d0 Open` | verified | Movie\<name>\<file> (_splitpath's name); music paused while it plays |
| `MACampaignMovie::update` | `0x00097b10 Update` | verified | A, Back, B, Start let go or the end: unless replaying, mission select off, +0x98 + 1, OnMissionEnd(false); music resumed; MACampaignManager |
| `MACampaignMovie::renderUnderlay`, `close` | `0x000978e0`, `0x000978b0` | verified | the movie's place set in update (game frame), drawn in renderUnderlay |
| MAPlayerProfileCampaignSelect ctor/create/dtor/runtimeClass/description | `0x00095470`, `0x000956e0`, `0x000954f0`, `0x00095740`, `0x00095460`, `0x000954e0` | verified | |
| `hasEnoughFreeSpace` | `0x00095550` (named HasProfiles) | deviation | renamed HasEnoughFreeSpace; U: under 0xc000 free bytes: box 0x7e10/0x7ce0 (A, B4); B4 asked for the dashboard, which OpenMA does not have (the Verify is printed as the original prints it after a failed launch) |
| `canCreateProfile` | `0x00095640` (named CanCreateProfile) | verified | "SlotAvailTest" made and deleted; else box 0x7e46. Static with the owner: MAPlayerProfileSelect calls it on itself |
| `fillProfileList` | `0x00095760` (named FillProfileList) | verified | box 0x7e2e (320 x 240) without saves |
| `showProfileInfo` (both screens, `showProfileInfoOf`) | `0x00095a10 ShowProfileInfo`, `0x000992e0` (MAPlayerProfileSelect's copy) | verified | the focused barrel's profile loaded into slot 0; pictures by difficulty, texts 0x65/0x66, 0x3ac-0x3af, the mission: 0x7d94 (none, OpeningCinema), 0x7d95 (ClosingCinema), else the level's MARoot title (+0x108, header-only load 0x0036876c). OpenMA: the title only from an MARoot |
| `update` | `0x00095dc0 Update` | verified | 0x00383c88 back to the campaign; Y (channel 11) press/release |
| `open` | `0x00095ec0 Open` (assembly read) | verified | hidden while 0x00383c88 is set |
| `onActivate` | `0x00095890 OnActivate` (assembly read) | verified | no save and U: full: NewProfile and the campaign; no save: box 0x7e2e; a profile: loaded and named, else box 0x7e0e with the name |
| MAPlayerProfileSelect ctor/create/dtor/runtimeClass/description | `0x00098e30`, `0x00099140`, `0x00098ec0`, `0x000991a0`, `0x00098d90`, `0x00098eb0` | verified | |
| `MAPlayerProfileSelect::hasEnoughFreeSpace` | `0x00099050` (named Helper_99050) | deviation | as 0x00095550 (Verify line 0x22d) |
| `refillProfileList`, `fillProfileList` | `0x00098da0`, `0x000991c0` (named Helper_98da0, Helper_991c0) | verified | 0x00384100 |
| `MAPlayerProfileSelect::update` | `0x00099690 Update` (assembly read) | verified | the selection named player 1's (wcscpy, no cache); X let go deletes after box 0x7e0c + "\n" + name (A2/B2), box 0x7e0d, refill or 0x7e2e |
| `MAPlayerProfileSelect::open`, `onActivate` | `0x00099940 Open`, `0x00098f20 OnActivate` | verified | 0x0034b650 = -1 (no reader); a profile chosen: MAPlayerSetupEdit |
| MAPlayerSetupEdit ctor/create/dtor/runtimeClass/description | `0x00097cb0`, `0x00097d70`, `0x00097c20`, `0x00097cd0`, `0x00097c10`, `0x00097c80` | verified | |
| `MAPlayerSetupEdit::open`, `onAccept` | `0x00097cf0 Open`, `0x00097df0 OnAccept` (assembly read) | verified | tab 5 the name; tab 4 saves, box 0x7dcf / 0x7dd3 |
| `MAPlayerSetupEdit::updateForm`, `MAKeyboardNameEntry::updateForm` | `0x00097ca0 UpdateForm` | verified | an enabled form's slot 9 (the same as MAGoGuiDispatch's) |
| `MAPlayerSetupEdit::onActivate`, `MAMenuControllerConfig::onActivate` | `0x00097c90 OnActivate` | verified | 0 |
| MAPlayerDifficultySelect ctor/create/dtor/runtimeClass/description | `0x00097f30`, `0x00098170`, `0x00097eb0`, `0x00097f70`, `0x00097ea0`, `0x00097f10` | verified | REGULAR (1) selected at construction |
| `classify`, `classifyTree`, `showPicture` | `0x00097f90`, `0x00098200`, `0x00098090` (named Helper_*) | verified | GREEN..ELITE texts 0x28e-0x291, values 0-3, data -1 |
| `MAPlayerDifficultySelect::update`, `open`, `onAccept` | `0x00098120`, `0x00098230`, `0x00097f20` | verified | description 0x29b + n; the choice is +0x134 |
| MAKeyboardNameEntry ctor/create/dtor/runtimeClass/description | `0x00098b30`, `0x00098d30`, `0x000986c0`, `0x00098740`, `0x000982b0`, `0x00098730` | verified | |
| `keyText`, `relabelKeys`, `keys` | `0x000982c0`, `0x00098370` (named Helper_*), the table 0x0034b1e4 | verified | the label set by symbols (+0x52) and shift/caps |
| `MAKeyboardNameEntry::open`, `close` | `0x00098bd0 Open`, `0x00098cf0 Close` | verified | "MechWarrior", cursor 11; OpenMA checks the lamps 3000/3001 (read unchecked there) |
| `MAKeyboardNameEntry::onActivate` | `0x00098850 OnActivate` (no unit owned it), with STLport's wstring insert/erase `0x00098760`, `0x000983f0`, `0x00098330`, `0x000987d0` (std::u16string) | deviation | the keys 2-9 and the characters (12 at most); done (4): box 0x7dd1 (400 x 0x78, A2/B2), a new name saved with a new profile (MAPlayerSetupEdit), 0x7dd0 empty, 0x7dd2 taken. OpenMA: a label whose text is empty types nothing (the original inserts its NUL) |
| MACampaignMenuMain, MAMenuOptions boilerplate | `0x00099ae0`, `0x00099b20`, `0x00099a30`, `0x00099b00`, `0x00099a20`, `0x00099a90`; `0x000a3b30`, `0x000a3b90`, `0x000a3a80`, `0x000a3b50`, `0x000a3a70`, `0x000a3ae0` | verified | |
| `barrelOrButtonCommand` | `0x00099aa0 MACampaignMenuMain::OnActivate` (also MAMenuOptions' slot 21) | verified | a barrel's non-zero value, else 0 |
| `MACampaignMenuMain::open`, `MAMenuOptions::open` | `0x00099b90`, `0x000a3af0` | verified | |
| `MAMenuOptions::onAccept` | `0x000a3b70 OnAccept` | deviation | tab 3 launched d:\XDemos\Default.xbe; OpenMA logs it (no demo disc) |
| `openma_menus::addOptionsEntries` (in `MAMenuOptions::open`, after the form's load) | none | openma | VIDEO, KEYBOARD & MOUSE and ADVANCED after GAME DEMOS: copies of the form's first button (its focus sprite and FE_Activate sound), 36 pixels apart, tabs 4-6, each opening its OpenMA screen by class id |
| Credits boilerplate | `0x000975c0`, `0x00097670`, `0x00097610`, `0x00097700`, `0x00097300`, `0x00097600` | verified | page time 20.0f |
| `scrollStep` | `0x00097370` (named Helper_97370) | verified | x87 as above; ftol; 480-line pages |
| `shiftComponents`, `scroll`, `deletePages`, `loadPage`, `loadPages` | `0x000973e0`, `0x00097440`, `0x000974b0`, `0x00097720`, `0x000977c0` (named Helper_* / LoadForms_97720) | verified | components with flag 0x8 move; pages Credits%.2d.ggf from 00 |
| `MAMenuCredits::update`, `renderUnderlay`, `open`, `close` | `0x00097510`, `0x00097310`, `0x00097850`, `0x000975b0` | verified | 6 at the end or on any button release / pad change; the pages updated in update and drawn in renderUnderlay |
| MAMenuPause boilerplate | `0x000a17c0`, `0x000a18f0`, `0x000a1810`, `0x000a1980`, `0x000a17b0`, `0x000a1800` | verified | |
| `openma_menus::addPauseEntries` (in `MAMenuPause::open`, after the variant form's load) | none | openma | VIDEO, KEYBOARD & MOUSE and ADVANCED after VOLUME: copies of it 34 pixels apart; what is below it (QUIT MISSION, the legends) moved down, the pause box grown downwards (the current objective is above it) |
| `OpenMAMenuSettings` (`OpenMAMenus.h`), `openma_menus::registerScreens` | none (modelled on `0x000a2f40`-`0x000a3190` MAMenuVolume and `0x000a3730`-`0x000a39e0` MAMenuControllerOptions) | openma | OpenMA's option screens (Video, Keyboard & mouse, Key bindings, Advanced; front end and in game): rows of `ui::SettingsModel` as copies of the Volume and Controller Options forms' labels, sliders and barrels and the Options / pause buttons, scrolled; changes applied at once, A on a value accepts and saves, B puts the settings back (MAMenuVolume::Close's rule); the in-game variants as MAMenuInGameVolume (menu device kept, no background, controllers watched) in a copy of p_volume's frame |
| `MAMenuPause::open` | `0x000a1bc0 Open` | verified | menu device = pausing port + 1; the variant form (and MAGoGuiDispatch::Open) only the first time; the current objective's text; the friends button's state and its disabled colour (0x14, 0x14, 0x14, 0xff; alpha 1.0f) |
| `findFriendsButton` | `0x000a19a0` (unnamed) | verified | |
| `MAMenuPause::onActivate`, `update`, `close`, `showVoice` | `0x000a19e0`, `0x000a1df0`, `0x000a1890`, `0x000a1a50` (named ToggleVoice) | verified | renamed ShowVoice; network parts through the pending CD1Net/friends stubs; Close also forgets the form's components (OpenMA) |
| MAMenuObjectives boilerplate | `0x000a1ff0`, `0x000a28b0`, `0x000a20b0`, `0x000a2910`, `0x000a1f80`, `0x000a20a0` | verified | White (13) bound |
| `MAMenuObjectives::open`, `updateForm`, `update`, `close`, `stopVoice` | `0x000a2110` (assembly read), `0x000a2450`, `0x000a2870`, `0x000a1fc0`, `0x000a1f90` | verified | "COMPLETED", "NO IMAGE AVAILABLE"; the voice once per focus change unless the form's +0x3c. OpenMA checks the tab-3 notice (read unchecked) |
| MAGenericLoadingScreen boilerplate | `0x000a2940`, `0x000a29e0`, `0x000a2a50`, `0x000a2b70`, `0x000a2930`, `0x000a2960` | verified | |
| `MAGenericLoadingScreen::update`, `renderUnderlay` | `0x000a2b10 Update`, `0x000a29b0 RenderUnderlay` | deviation | the movie's update (slot 20), done after drawing in the original's RenderUnderlay, ends Update (PLAN 4.11): the same isPlaying/update sequence, the picture drawn one movie frame later |
| `MAGenericLoadingScreen::open`, `close` | `0x000a2ac0`, `0x000a2970` | verified | |
| MAMenuVolume / MAMenuInGameVolume boilerplate | `0x000a2fc0`, `0x000a3080`, `0x000a2e40`, `0x000a3000`, `0x000a2e30`, `0x000a2ea0`; `0x00097230`, `0x00097280`, `0x00097210`, `0x00097260`, `0x00097200`, `0x00097220` | verified | volumes 0xffff at construction |
| `MAMenuVolume::update` | `0x000a2f40 Update` (assembly read) | verified | ftol(position * 65535.0f); changed volumes applied at once. OpenMA: a missing slider (or one whose class is pending) changes nothing |
| `bindSlider`, `bindSliders`, `initSliders` | `0x000a3020`, `0x000a3110`, `0x000a3140` | verified | types 0, 2, 1 |
| `MAMenuVolume::open`, `close`, `onAccept` | `0x000a3190`, `0x000a2eb0`, `0x000a2ef0` | verified | the World's sound manager (+0x10); close puts the kept volumes back; accept keeps and writes GlobalSettings |
| MAMenuControllerConfig boilerplate | `0x000a32d0`, `0x000a34e0`, `0x000a31f0`, `0x000a3310`, `0x000a31e0`, `0x000a32a0` | verified | the dtor deletes the five diagrams |
| `initWidget`, `bindBarrels`, `updateDiagram`, `update`, `open`, `onAccept` | `0x000a3330`, `0x000a3570`, `0x000a3430`, `0x000a34b0`, `0x000a35a0`, `0x000a32b0 Apply` | verified | player 1's +0x120 / +0x124 |
| MAMenuControllerOptions / InGame boilerplate | `0x000a37d0`, `0x000a3920`, `0x000a3660`, `0x000a3810`, `0x000a3650`, `0x000a36c0`; `0x00097130`, `0x00097180`, `0x000970b0`, `0x00097160`, `0x000970a0`, `0x000970c0` | verified | |
| `isSecondPlayer`, `initWidget`, `bindBarrels`, `update`, `open`, `onAccept` | `0x000a36d0`, `0x000a3830`, `0x000a39b0`, `0x000a3730`, `0x000a39e0`, `0x000a3780` | verified | NO/YES 0xba/0xb9; +0x11c invert Y (tab 1), +0x11d and +0x128 the vibrations (tab 2); player 2's block for the second local pad in game |
| `MAMenuInGameControllerOptions::onAccept` | `0x000970d0 OnAccept` | verified | the player's controller told the invert Y (MAPlayer 0x000d2540) |
| MAMenuMechSelect boilerplate, `open`, `onAccept`, `update` | `0x000a3c80`, `0x000a3d30`, `0x000a3c10`, `0x000a3cb0`, `0x000a3c00`, `0x000a3c70`, `0x000a3cd0`, `0x000a3db0`, `0x000a3e00` | verified | Y (11) shows MAMenuMechStats |
| MAMenuMechStats boilerplate, `open`, `close` | `0x00096c30`, `0x00096cf0`, `0x00096b90`, `0x00096c50`, `0x00096b80`, `0x00096bf0`, `0x00096c70` (assembly read), `0x00096c00` | verified | MechStat%.2d.ggf by the 'Mech's type (G05 pending); OpenMA: type 0 without the 'Mech |
| MAMenuNewMission boilerplate, `open`, `onAccept` | `0x000a3f40`, `0x000a3f80`, `0x000a3ea0`, `0x000a3f60`, `0x000a3e90`, `0x000a3f00`, `0x000a3f10`, `0x000a3ff0` (assembly read) | verified | the campaign made inactive; \Missions\%s.wdf into GameOptions +0x00 and the header |
| MAMenuConfirmRestart / Quit / MechSelection | `0x00096d70`, `0x00096e30`, `0x00096da0`, `0x00096eb0`, `0x00096d60`, `0x00096d90`, `0x00096e00`; `0x00096f40`, `0x00097000`, `0x00096f70`, `0x00097080`, `0x00096f30`, `0x00096f60`, `0x00096fd0`; `0x000a2ce0`, `0x000a2da0`, `0x000a2d10`, `0x000a2e10`, `0x000a2cd0`, `0x000a2d00`, `0x000a2d70` | verified | |
| `MAMenuConfirmRestart::onActivate` | `0x00096ed0 OnActivate` (assembly read) | verified | tab 2 answers 2 (the tab id left in EAX); tab 1 end request 3; others the restart and "mretry" |
| `registerG33` | the 24 StaticInit_Register_* stubs (0x002347a0, 0x002348e0, 0x00234920-0x00234a80, 0x00234bc0-0x00234c00, 0x00234c40-0x00234d00) | verified | factories |
| `resetG33ProcessState` | the unit's zeroed and static data at a process's start (0x00383c88, 0x00383c89, 0x00383c90, 0x00383b88, 0x00384100, 0x003841b4, 0x00383da0; 0x0034b650 -1, 0x0034b18c 1) | fixed | registerG33 runs it at every boot and relaunch (the original relaunches after every mission): the profiles, the names, the campaign's globals, the movie file and the screens' globals. It reset only the first four before the review: the objectives' last focus (0x003841b4) survived the relaunch, so the first objective focused in the next mission did not count as a change and its voice did not play (MA 0x000a2450) |

## Not ported (replaced)

| MA | Why |
| --- | --- |
| `0x00098330`, `0x000983f0` (named Helper_*), `0x00098760`, `0x000987d0` | STLport's wide-string fill, insert and erase: std::u16string |
| `0x000983e0` (named Helper_983e0), `Class_2f30e8` (vtable 0x2f30e8, slots 0x00012a80/0x00012a70) | the C++ `exception` the string helpers throw: library code |
| `0x0008a9e0`, `0x0008aba0` (named Helper_*), `0x0008a3a0` | STLport's vector of mission titles: std::vector |
| `0x00098bc3`, `0x000a342b`, `0x000a36cb` | NOP padding |

## Names corrected (for `local/re/names/_merged.tsv`)

| MA | Old | New |
| --- | --- | --- |
| 0x00089560 | maybe_MACampaignManager::Helper_89560 | MACampaignManager::AnySaveGameExists |
| 0x0008a9e0 | maybe_MACampaignManager::Helper_8a9e0 | STLport vector<MissionTitle> copy (erase) |
| 0x0008aba0 | maybe_MACampaignManager::Helper_8aba0 | STLport vector<MissionTitle>::erase |
| 0x0008ac95, 0x0008aca0 | FUN_0008ac95, FUN_0008aca0 | MACampaignManager::LoadMissionTitles (loop tail) |
| 0x00095550 | maybe_MAPlayerProfileCampaignSelect::HasProfiles | MAPlayerProfileCampaignSelect::HasEnoughFreeSpace |
| 0x00097370 | maybe_MAMenuCredits::Helper_97370 | MAMenuCredits::ScrollStep |
| 0x000973e0 | maybe_MAMenuCredits::Helper_973e0 | MAMenuCredits::ShiftComponents |
| 0x00097440 | maybe_MAMenuCredits::Helper_97440 | MAMenuCredits::Scroll |
| 0x000974b0 | maybe_MAMenuCredits::Helper_974b0 | MAMenuCredits::DeletePages |
| 0x00097720 | maybe_MAMenuCredits::LoadForms_97720 | MAMenuCredits::LoadPage |
| 0x000977c0 | maybe_MAMenuCredits::Helper_977c0 | MAMenuCredits::LoadPages |
| 0x00097f90 | maybe_MAPlayerDifficultySelect::Helper_97f90 | MAPlayerDifficultySelect::Classify |
| 0x00098090 | maybe_MAPlayerDifficultySelect::Helper_98090 | MAPlayerDifficultySelect::ShowPicture |
| 0x00098200 | maybe_MAPlayerDifficultySelect::Helper_98200 | MAPlayerDifficultySelect::ClassifyTree |
| 0x000982c0 | maybe_MAKeyboardNameEntry::Helper_982c0 | MAKeyboardNameEntry::KeyText |
| 0x00098330 | maybe_MAKeyboardNameEntry::Helper_98330 | STLport wstring fill |
| 0x00098370 | maybe_MAKeyboardNameEntry::Helper_98370 | MAKeyboardNameEntry::RelabelKeys |
| 0x000983e0 | maybe_MAKeyboardNameEntry::Helper_983e0 | exception::~exception |
| 0x000983f0 | maybe_MAKeyboardNameEntry::Helper_983f0 | STLport wstring insert |
| 0x00098da0 | maybe_MAPlayerProfileSelect::Helper_98da0 | MAPlayerProfileSelect::RefillProfileList |
| 0x00099050 | maybe_MAPlayerProfileSelect::Helper_99050 | MAPlayerProfileSelect::HasEnoughFreeSpace |
| 0x000991c0 | maybe_MAPlayerProfileSelect::Helper_991c0 | MAPlayerProfileSelect::FillProfileList |
| 0x000992e0 | maybe_MAPlayerProfileSelect::Helper_992e0 | MAPlayerProfileSelect::ShowProfileInfo |
| 0x000a19a0 | FUN_000a19a0 | MAMenuPause::FindFriendsButton |
| 0x000a1a50 | maybe_MAMenuPause::ToggleVoice | MAMenuPause::ShowVoice |
| 0x000a1f90 | maybe_MAMenuObjectives::Helper_a1f90 | MAMenuObjectives::StopVoice |
| 0x000a3020 | maybe_MAMenuVolume::Helper_a3020 | MAMenuVolume::BindSlider |

## Pending calls (G33Pending)

Unit G35's MAComponentCycle (GetSelectedIndex 0x000b90f0, Clear 0x000bc4a0,
AddItem 0x000bc360, SetSelected 0x000b8440, 0x000b8340, GetSelectedText
0x000b86a0, 0x000b8630) and MAComponentSlider (GetValue 0x000a8980,
0x000a8990); G05's 'Mech type (+0x4bc); the network game of G40 (CD1Net
+0x701, +0x702, 0x001aba60, 0x001a9cd0, 0x001aedd0; the mode +0x358 and the
play mask are read from G40's `CD1Net`)
and G39's friends request; StreamIO::EnableOpenLog (vfs). The stubs that
units G01, G02, G03, G07 and G32 had for this unit's functions and data
(CreateDefaultProfile, OnMissionEnd, PersistProfileNames, the campaign's
flags, the profiles' invert Y, layouts, vibration, difficulty and extra
'Mechs) are replaced by the real calls, and G32's XFindFirstSaveGame stub
and the U: free space by the save store.

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | |

## Summary

Rows: 96. Verified 81, fixed 1, deviation 10, inferred 0, open 0, openma 4. Missing: 0.
