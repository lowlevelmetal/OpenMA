# Parity record: G27 (the mission root and the mission state)

## Scope

Unit G27 of the port plan: the root of every level (MARoot: the mission's
header and, through its keys, the mission's scripting state), the mission
state itself (thirty mission variables with their editor names, ten
objectives, the current objective, MissionObjectives::Update at the end of
each frame), the global and nation statistics the triggers and actions read,
the multiplayer game types, the game's ResourceCache (scene node trees,
effects and .mtb modifier trees loaded once and cloned per entity), and the
small mission entities: MAGroup, MAObjectiveType, MAResourceUpdate (the
resource pads), MALevelStart (the multiplayer start points), MALevelChange,
MATemplate, MarkerInfo and the art department's ArtTestEntity.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/mission/MissionState.h/.cpp` | 115 / 148 | P | the variables, names and objectives (0x00387ec8-0x00388aa0), Reset, MissionObjectives::Update and AdvanceCurrent, the "it" objective |
| `src/game/mission/MissionStats.h/.cpp` | 50 / 83 | P | MAGlobalStats (0x00388ad8), MANationStats |
| `src/game/mission/MPGameType.h/.cpp` | 54 / 176 | P | the game types' names and switch tables |
| `src/game/mission/ResourceCache.h/.cpp` | 112 / 265 | P | ResourceCache (World +0x58, 0x28 bytes) |
| `src/game/mission/MARoot.h/.cpp` | 129 / 297 | M | MARoot (0x11c bytes, 24 slots); OpenMA: `MissionHeader`, `headerOf` |
| `src/game/mission/MAGroup.h/.cpp` | 45 / 44 | P | MAGroup (0x98 bytes) |
| `src/game/mission/MAObjectiveType.h/.cpp` | 78 / 111 | P | MAObjectiveType (0xa0 bytes), its list 0x00389238 |
| `src/game/mission/MAResourceUpdate.h/.cpp` | 148 / 248 | P | MAResourceUpdate (0xc8 bytes), its list 0x0038924c |
| `src/game/mission/MALevelStart.h/.cpp` | 81 / 129 | P | MALevelStart (0xb0 bytes, 26 slots), the start points 0x00389270 |
| `src/game/mission/MALevelChange.h/.cpp` | 75 / 110 | P | MALevelChange (0xb8 bytes, 26 slots) |
| `src/game/mission/MATemplate.h/.cpp` | 43 / 54 | P | MATemplate (0x98 bytes) |
| `src/game/mission/MarkerInfo.h/.cpp` | 69 / 62 | P | MarkerInfo (0x80 bytes, 21 slots) |
| `src/game/mission/ArtTestEntity.h/.cpp` | 76 / 76 | P | ArtTestEntity (0x18c bytes, 42 slots), the art test list 0x00388ab0 |
| `src/game/mission/PropertyHelpers.h` | 21 | P | the loaders' string rule (up to the first NUL) |
| `src/game/mission/RegisterG27.cpp`, `G27.regunit` | 38 / 1 | P | the nine classes' factories |
| `src/game/mission/G27Pending.h/.cpp` | 89 / 116 | O | the stubs of G27's calls into code not ported yet |
| `tests/game/mission/*` | 991 | O | unit tests; `test_retail_mission.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0xfc1a0-0xfd3a5, 0xfd3d0-0xfdcc5, 0xfdea0-0xfe20d,
0xfe400-0xfe995, 0xfebe0-0x102508, 0x103100-0x10326e, 0x122250-0x122427,
0x126cb0-0x126cb5, 0x1779e0-0x177b7e, 0x177d00-0x17851e, 0x178980-0x179c8e,
0x17a350-0x17a386, 0x17a420-0x17a4ee, 0x17a620-0x17ac8d, 0x17b680-0x17b6a6,
0x17b790-0x17ba6e, 0x17bb00-0x17c118, 0x17c130-0x17c149, 0x17c680-0x17d642,
0x1ff670-0x1ff712 and the static initialisers 0x235440-0x236528 (162
functions). Three functions the plan's index files under STL and in no unit
are the classes' own and are ported here: 0x000fcef0 (the ResourceCache's
constructor), 0x000fd800 (ArtTestEntity's Activate; B01's record had it as a
container helper) and 0x00178f30 (MAResourceUpdate's Activate).

Classes: ArtTestEntity (vtables 0x2fef30, 0x2fef18 at +0x98, 0x2fef20 at
+0x24, 0x2fef28 at +0x20), MARoot (0x2ff3f8, 0x2ff3e4, 0x2ff3ec), MAGroup
(0x3037f8, 0x3037e4, 0x3037ec), MAObjectiveType (0x30f818, 0x30f808,
0x30f810), MAResourceUpdate (0x30f958, 0x30f948, 0x30f950), MALevelStart
(0x30fea8, 0x30fe94, 0x30fe9c), MALevelChange (0x3102a8, 0x310294,
0x31029c), MATemplate (0x310330, 0x310320, 0x310328), MarkerInfo (0x310478,
0x310468, 0x310470). Each class's slots were read from its vtable
(local/re/index/vtables.tsv); slots whose body is a jump to, a copy of or a
forward to what the class inherits (0x000fd3a0, 0x000fdcc0, 0x00122280,
0x0017b690, 0x00126800/0x00126810, 0x00126cb0/0x00126cc0, 0x00133f70,
0x00179cc0, 0x00124720, 0x00131b10, 0x001433e0, ...) are inherited and cited
in the headers. The editor slots 16-18 and the editor's choice lists are not
ported.

How it was read: every function with REA, pseudocode for the structure; the
assembly (or the bytes around a call, decoded by hand, where the pseudocode
hid the object a call was made on) for MissionObjectives::Update, Reset, the
objective-type callback and the rebuild in SaveProperties, the "it" objective
(0x000c8790's string targets), MPGameType::GetName's jump table,
LoadAndFlatten, FindOrCreateSubObject, InstantiateMTB, the PostLoad checks'
libraries, MATemplate::IsValidParent, MAGroup::IsValidParent, the resource
zone's Update, Enter, Inside and GetPosition, MALevelChange::Update and
FindVehicle, MALevelStart's helper drawing, and the thunks (jump targets of
0x000fd3a0, 0x000fdcc0, 0x00126cb0, 0x00126cc0, 0x00126800, 0x00126810,
0x0017b690). The format strings and literals ("am%d", "mf%d", "Root", "Heat",
"Variable %d", "Objective %d") were read from the executable.

x87: the unit has no `x87_review` entries. MALevelChange::Update (the one
FastLength3 caller) rounds each difference to float (by-value arguments) and
compares the unrounded length with the radius (ordered <). The resource
zone's Inside keeps the heat sum unrounded for the comparison with 0 and
compares the rounded value (FST) with the maximum; the jump-jet sum is clamped
and stored in the order the listing shows (notes on the rows). The loaders
store AsFloat's x87 result as a float.

Frame rate (port plan 4.11): everything here runs in game frames (the Update
pass, activation, the end-of-frame objectives). The only drawing is
MALevelStart's debug helper (slot 19), drawn from the current state.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MissionState::get` | `0x00235440 StaticInit_Array_388690`, `0x000fc370`/`0x000fc3d0` (a record's construction and destruction), `0x00238170` (the atexit) | verified | the ten records with their strings and an empty object list; every other field zero (the original's zeroed data) until Reset |
| `MissionState::reset` | `0x000fc440 MissionState::Reset` | verified | assembly read: each variable 1 and named "Variable %d" (strncpy 0x3c into 0x41 bytes); each objective named "Objective %d", disabled, desc and text 0, sound and image "", incomplete, +0x59 = 1, variable slots -1, no objects; the current objective 0 |
| `MissionState::updateObjectives` | `0x000fc210 MissionObjectives::Update` | deviation | assembly read: World::TrackItPlayerStats first; for each enabled, incomplete objective the ten slots, skipping -1 and slots of 30 or more (signed): the first slot ANDs its byte with 1, later ones with the running value; with at least one slot and a non-zero result the objective completes and, when it is the current one, AdvanceCurrent. Then, when some objective is enabled and every enabled one is complete, variable 29 (0x0038868d) is set. OpenMA: a negative slot other than -1 reads 0 (the original reads the bytes before the variables) |
| `MissionState::advanceCurrent` | `0x000fc1a0 MissionObjectives::AdvanceCurrent` | verified | current + 1, at most 9; then on past every objective both complete and enabled (stops at a disabled one), up to 10 |
| `MissionState::trackItVehicle` | `0x000c8790` (the objective writes of World::TrackItPlayerStats, unit G02) | verified | assembly read: slots 30, current 0, objective 0 incomplete and enabled, desc and text 0, sound, image, name "", objects cleared, the vehicle's UID appended |
| `MissionState::variable`, `setVariable`, `variableName`, `setVariableName` | the arrays 0x00388670 and 0x00387ed0 | openma | accessors for the triggers, actions and menus; out of range: 0 and nothing; names copied with strncpy's rule |
| `MAGlobalStats::get` | `0x00103100 MAGlobalStats::Get` | deviation | 8 TimeLeft (World's net hook slot 15, MA 0x000c72a0), 9 Alive (MA 0x00103090, G28), 10 Dead (players - Alive), else the stored value. OpenMA: an index outside 0-10 gives 0 |
| `MAGlobalStats::set` | `0x00103150 MAGlobalStats::Set` | deviation | stores at index (8-10 included), answers as Get. OpenMA: out of range nothing is stored |
| `MANationStats::get` | `0x00103200` (named maybe_MANationStats::Get) | verified | statistic 24 starts from MAObjectiveType::CountForNation; each player of the nation (+0x90) adds its statistics object's slot 0 (G03, pending) |
| `MANationStats::isNationPresent` | `0x001031a0` (unnamed) | verified | some player of the nation |
| `mp_game_type::name` | `0x000fdeb0 MPGameType::GetName` | verified | assembly read: the jump table 0x000fdf74 gives text ids 0x7d07, 0x7da3, 0x7d10, 0x7da2, 0x7d11, 0x7da4, 0x7d0d, 0x7d12, 0x7da5, 0x7d0f, 0x7d0a, 0x7d0c, 0x7d13; any other type the empty string 0x0052ab14 |
| `mp_game_type::teamName` | `0x000fdfb0` (unnamed) | verified | type 2: text 0x7d90 for team 0, 0x7d8f otherwise; else Nation::TeamName (G04) |
| `mp_game_type::isScoreLimited`, `isGrinder`, `isTerritories`, `isKingOfTheHill`, `isLastManStanding`, `isFreeForAll`, `isTeamGame`, `allowsTeamSelect`, `hasRespawn` | `0x000fdfe0`, `0x000fe020`, `0x000fe060`, `0x000fe080`, `0x000fe0a0`, `0x000fe0c0`, `0x000fe180`, `0x000fe1b0`, `0x000fe1f0` | verified | the switch tables (values outside 0-12 take the default branch: IsGrinder, IsScoreLimited, IsFreeForAll and AllowsTeamSelect true) |
| `mp_game_type::fromMenuIndex` | `0x000fe100 MPGameType::FromMenuIndex` | deviation | the table 6, 10, 3, 9, 1, 11, 5, 12, 8, 2, 4, 7, 0. OpenMA: a position outside 0-12 gives 0 (the original reads its stack) |
| `mp_game_type::maxSides` | `0x000fe400` (unnamed) | verified | 2, 4 or 12; the name is inferred from the multiplayer menus that compare a count with it less one |
| `ResourceCache::ResourceCache` | `0x000fcef0` (filed under STL) | verified | the two maps |
| `ResourceCache::~ResourceCache` | `0x000fce50` (unnamed) | verified | Clear, then the maps |
| `ResourceCache::clear` | `0x000fcb10 ResourceCache::Clear` | deviation | every cached scene node tree destroyed (slot 4, DestroyTree), both maps emptied. OpenMA: the cached .mtb libraries are freed (the original leaks them); the order of the destructions is the unordered map's (not observable) |
| `ResourceCache::findAndClone` | `0x000fc630 ResourceCache::FindAndClone` | verified | the cached tree's CloneTree (slot 7) |
| `ResourceCache::instantiateNode` | `0x000fc7e0 ResourceCache::InstantiateNode` | verified | CRC 0: null; a clone of the cached tree, else SceneMgr::LoadNodeFile(path, flags 1), not cached. OpenMA: null without a scene manager or before its Init made the node factory (Init fails while the animation manager, E10, is pending) |
| `ResourceCache::preloadNodeByPath`, `preloadNode` | `0x000fced0 ResourceCache::PreloadNodeByPath`, `0x000fcb90 ResourceCache::PreloadNode` | verified | the CRC is not checked here; cached: true; LoadNodeFile(flags 0), the node cached. OpenMA: without a scene manager with a node factory it fails (as above) |
| `ResourceCache::instantiateEffect` | `0x000fc680 ResourceCache::InstantiateEffect` | verified | CRC 0: null; a clone of the cached effect; else a new mgFX::SceneNode (E12, pending) loads the file, returned uncached, deleted when the load fails |
| `ResourceCache::preloadEffect` | `0x000fcc10 ResourceCache::PreloadEffect` | deviation | CRC 0: false; cached: true; else a new mgFX::SceneNode loads the file and is cached; a failed load deletes it and answers false. OpenMA: while mgFX is pending (no node can be made) an existing file counts as preloaded, as a successful load would |
| `ResourceCache::loadMtb` | `0x000fd190 ResourceCache::LoadMTB` | verified | CRC 0: false; cached: true; a new MAEntityLibrary (0x74 bytes, MA 0x001818d0) receives LoadAndFlatten's reference (no content cache) as its root and is cached; a failed load deletes the library |
| `ResourceCache::instantiateMtb` | `0x000fd290 ResourceCache::InstantiateMTB` | verified | assembly read: CRC 0: null; cached: the target library's CloneTree of the cached root; else LoadAndFlatten into the target library with the content cache, not cached |
| `ResourceCache::loadFile` | `0x000fc9b0 ResourceCache::LoadFile` | verified | the library's template library becomes the World's global one; MoeEntityLibrary::Load; FrameHashTable::Get around it while activating (0x00387aed) |
| `ResourceCache::loadAndFlatten` | `0x000fd0e0 ResourceCache::LoadAndFlatten` | verified | assembly read: LoadFile; PreActivate on every entity, pre-order (MA 0x000fc5e0, the walk never stops); a MoeEntityReference made in the library with a new UID, entered in the UID map; FlattenCallback over the tree with the reference; the loaded tree destroyed; the reference returned |
| `ResourceCache::findOrCreateSubObject` | `0x000fcf60 ResourceCache::FindOrCreateSubObject` | verified | assembly read: pre-order from the reference, the first exact MoeSubObject whose name matches without case (MA 0x000fc5f0, the find in 0x00388aa0); else one made in the reference's library, new UID, appended, entered in the UID map, description and name set |
| (callbacks) `preloadCallback`, `findSubObjectCallback` | `0x000fc5e0` (named maybe_ResourceCache::PreloadCallback), `0x000fc5f0 ResourceCache::FindSubObjectCallback` | verified | |
| `flattenCallback` | `0x000fd080 ResourceCache::FlattenCallback` | deviation | a modifier (kind of MoeEntityModifier) is unlinked and appended to the reference's sub-object named after its parent. OpenMA: a modifier whose parent is no MoeSubObject stays (the original reads the parent's +0x74 whatever it is); the retail test shows that every modifier of Mission01.mgf's 158 trees sits under a sub-object node |
| `ResourceCache` node map's `operator[]` | `0x000fca50` (unnamed) | verified | std::unordered_map's |
| `g27_pending::File_GetCrc` | `0x00026640 File::GetCrc` (a vfs foundation function, not ported) | open | stand-in: 0 for an empty or missing path, otherwise the CRC of the lower-cased absolute path; the original keys by the content CRC, so two files with the same content under different names share one entry there and two here. Fixed when vfs ports File::GetCrc |
| `ArtTestEntity::ArtTestEntity` | `0x000fd320` (unnamed) | verified | MACorporal's, +0x188 = -1 |
| `ArtTestEntity::create` | `0x000fd420 ArtTestEntity::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (memory only); likewise every Create below |
| `ArtTestEntity::~ArtTestEntity` | `0x000fd500`, `0x000fd360`, `0x000fd410` (the observer's thunk) | verified | |
| `ArtTestEntity::typeName` | `0x000fd390` | verified | "Test Art Marker" |
| `ArtTestEntity::activate` | `0x000fd800` (filed under STL) | verified | with a model left in the art test list: it becomes +0x120 (Corporal3DObj), the index advances, MACorporal::Activate, then LoadMTB(false, false); with none: true, nothing activated |
| `ArtTestEntity::copyFrom` | `0x000fd3d0` (unnamed) | deviation | +0x188 unless keepIdentity, then MACorporal's. OpenMA: only from an ArtTestEntity (the original asks IsKindOf and ignores the answer); the same guard in every CopyFrom below |
| `ArtTestEntity::classInfo` | `0x000fd310 ArtTestEntity::GetClassInfo` | verified | |
| `ArtTestEntity::buildArtList` | `0x000fda40` (unnamed), `0x000fd9f0` (the vector's erase) | verified | the list emptied, the index 0; the folders of the file manager's directory tree (FileManager +0x134), which retail never builds (files.md): no folder, nothing found, 0. The search (the first "TestArt" folder, the first ".NODE" file of each subfolder) is described in the header; OpenMA does not model the tree |
| (inherited) | `0x000fd3a0` (jump to MACorporal::Preload 0x000e9c20), `0x00126cb0`, `0x00126cc0` (jumps to MACorporal's Save/LoadProperties) | verified | |
| `MARoot::MARoot` | `0x000fe5c0 MARoot::MARoot` | verified | no mechs, five empty sounds, BriefingText and TitleText -1, MissionNumber 0, NumberFEMissionObjectives 1, types 0; flags & 0xfffffb5f \| 0x100 |
| `MARoot::create` | `0x000fed20 MARoot::Create` | deviation | allocator |
| `MARoot::~MARoot` | `0x000fe4f0`, `0x000fe440` | verified | |
| `MARoot::validate` | `0x000fe6f0` (named maybe_MARoot::PostLoad) | verified | assembly read: MAEntity's check; a parent: "MARoot can only be the root node"; the library's count of MARoot above 1: "Only one MARoot can exist in the database"; no MAPlayer: "There are no players in this database!  There should be at least one."; a named mission image, map image or briefing movie that File::Exists does not find: "... file is not found '%s'"; with a template library every allowed mech found there by UID, else "Selectable mech '%d' does not exist in the global database". Each sets the error and answers false. OpenMA: without a file manager nothing exists; an MARoot outside a library passes the library checks |
| `MARoot::isValidParent` | `0x0021cca0` (an ICF "false") | verified | |
| `MARoot::typeName` | `0x000fdea0` | verified | "Root" (0x002ff3dc) |
| `MARoot::copyFrom` | `0x000febe0 MARoot::CopyFrom` | deviation | without keepIdentity the three strings, the five sounds, the mechs (0x000e99c0, the vector's assignment) and the six header numbers; then MAEntity's; guard as above |
| `MARoot::classInfo` | `0x000fdcb0 MARoot::GetClassInfo` | verified | |
| `MARoot::saveProperties` | `0x000fedd0 MARoot::SaveProperties` | verified | MissionNumber, NumberFEMissionObjectives (uint32), AllowableMechs (int32 count), MissionImage, MissionMapImage, BriefingMovie, MissionType, MusicType, BriefingSound0-4, BriefingText, TitleText, am%d (uint32); NumMissionFlags 30, mf%d (int32 0/1), mfname%d; the objectives' object lists cleared and rebuilt from the library's tree, post-order (assembly read: the library's root, MA 0x000fe510); NumObjectiveItems 10 and per objective its name, ObjectiveEnabledBool%d (bool), texts (uint32), image, sound, NumObjectiveVars%d 10, ob%dvar%d, NumObjectiveObjects%d, ob%dobj%d (uint32); then MAEntity's |
| `MARoot::loadProperties` | `0x001007c0 MARoot::LoadProperties` | deviation | the header keys (current values by default; strings up to the first NUL); "BriefingSound" into sound 0 before BriefingSound0-4; the mechs cleared, AllowableMechs (default 0) am%d keys kept when not 0; NumMissionFlags variables from mf%d (default 0) and their names from mfname%d (strncpy 0x3c); NumObjectiveItems objectives: name, ObjectiveEnabledBool%d (default **0**), texts, image, sound, NumObjectiveVars%d slots, the objects cleared and ob%dobj%d (default -1, skipped) appended; then MAEntity's. Completion flags and the current objective are left. OpenMA: the counts stop at 30 variables, 10 objectives and 10 slots (the original writes past the arrays; no shipped root names more, retail test) |
| `MARoot::collectObjectiveTypeCB` | `0x000fe510` (unnamed) | verified | assembly read: an MAObjectiveType (by name, MA 0x0006ddb0; the port asks the class id, the same class) appends its parent's UID (0 without one) to the objects of objective ObjectiveNumber when it is 0-9 (MA 0x0006c460, the vector's push_back) |
| `MARoot::from`, `headerOf`, `MissionHeader` | | openma | the root as an MARoot; its header fields for Game::LoadLevelFile, LoadMissionHeader and the mech selection (G02), zero for another class |
| (inherited) | `0x000fdcc0` (jump to MAEntity::Activate), `0x00124670`, `0x00011690`, `0x00127bf0` | verified | |
| `MAGroup::MAGroup` | `0x001222a0` (unnamed) | verified | flag 0x80 cleared, 0x8 (group) set |
| `MAGroup::create` | `0x00122350 MAGroup::Create` | deviation | allocator |
| `MAGroup::~MAGroup` | `0x001222d0`, `0x00122260` | verified | |
| `MAGroup::isValidParent` | `0x001222f0 MAGroup::IsValidParent` | verified | assembly read: a parent there must be; a group with children: true; else a parent kind of MARoot, MAGroup or MATerrain |
| `MAGroup::typeName`, `classInfo` | `0x00122290`, `0x00122250` | verified | "Entity Group" |
| (inherited) | `0x00122280` (named MAEntityShared_Activate: MAEntity::Activate), `0x00133f70`, `0x00124720`, `0x00124670`, `0x00103380`, `0x00126800`, `0x00126810`, `0x00120500` | verified | also MADummyObj's, MALevelStart's and MALevelChange's slot 9 |
| `MAObjectiveType::MAObjectiveType` | `0x00177b20` (unnamed) | verified | number and type 0; flags & ~0x400 \| 0x108 |
| `MAObjectiveType::create` | `0x00177d80 MAObjectiveType::Create` | deviation | allocator |
| `MAObjectiveType::~MAObjectiveType` | `0x00177b60`, `0x001779f0` | verified | |
| `MAObjectiveType::isValidParent` | `0x00177a20 MAObjectiveType::IsValidParent` | verified | kind of MAGroup, MACorporal or MADummyObj |
| `MAObjectiveType::typeName`, `classInfo` | `0x00177a10`, `0x001779e0` | verified | "Objective Type" |
| `MAObjectiveType::activate`, `onRemove` | `0x00177ed0`, `0x00177e70` (named maybe_..._Activate, _Deactivate) | verified | the UID appended to / its first entry erased from 0x00389238 |
| `MAObjectiveType::copyFrom` | `0x00177ad0 MAObjectiveType::CopyFrom` | deviation | type and number whatever keepIdentity says; guard as above |
| `MAObjectiveType::saveProperties`, `loadProperties` | `0x00177f40`, `0x001780c0` | verified | ObjectiveType, ObjectiveNumber (int32) |
| `MAObjectiveType::countForNation` | `0x00177d00` (unnamed) | verified | 0 without the World's level library (+0x98); the listed UIDs it resolves that are exactly MAObjectiveType and of the nation |
| `MAResourceUpdate::MAResourceUpdate` | `0x00178460 MAResourceUpdate::MAResourceUpdate` | verified | type 0, MovementStop 1, rate 10, MaxUsage 1000, radius 3.0f (0x40400000), the rest 0; flags & ~0x400 \| 0x108 |
| `MAResourceUpdate::create` | `0x00178c90 MAResourceUpdate::Create` | deviation | allocator |
| `MAResourceUpdate::~MAResourceUpdate` | `0x00178500`, `0x00178260` | verified | |
| `MAResourceUpdate::isValidParent`, `typeName`, `classInfo` | `0x00178290`, `0x00178280`, `0x00178250` | verified | MACorporal or MADummyObj; "Resource Update Modifier" |
| `MAResourceUpdate::update` | `0x00178980 MAResourceUpdate::Update` | verified | assembly read: occupied and now - lastRefill >= UsageWait (unsigned): lastRefill = now, available = MaxUsage, or the pool when MaxResources is set and the pool is not above MaxUsage (signed); then MAEntity::Update |
| `MAResourceUpdate::activate` | `0x00178f30` (filed under STL) | verified | MAEntity's; the zone's pointer listed (0x0038924c); both clocks the game time |
| `MAResourceUpdate::onRemove` | `0x00178d40` (named maybe_..._Deactivate) | verified | the first entry of the pointer erased |
| `MAResourceUpdate::copyFrom` | `0x001783b0 MAResourceUpdate::CopyFrom` | deviation | every setting whatever keepIdentity says; guard as above |
| `MAResourceUpdate::saveProperties`, `loadProperties` | `0x00178fb0`, `0x001795e0` | verified | ResourceType, MovementStop, WeaponStop, ResourceRate2 (int32; the two bytes as != 0), MaxResources, MaxUsage, UsageWait (uint32), ResourceRadius (float), CurrentResources (int32), ResourcesSupportCollision (bool) |
| `MAResourceUpdate::enter` | `0x001789d0` (unnamed) | verified | assembly read: a mech's zone flag for the type set (0x000ef030, G05); the first occupant refills and starts the refill clock; occupants + 1 |
| `MAResourceUpdate::inside` | `0x00178a50` (unnamed) | verified | x87: assembly read: nothing available (0) or less than 250 ms (unsigned) since the last hand-out: false. available += rate, pool += rate (stored, then kept at 0 or more), last = now; a mech gets heat: sum heat + rate, stored rounded (FST) but compared with 0 unrounded (below: 0), then the rounded value against the maximum (above: the maximum), SetHeat; armour: MechArmor::ApplyDamage(\|rate\|, -1, -1) (G07); jump jets: sum = rate + charge, clamped = max(sum, 0) (NaN kept); not below the maximum: the maximum; below 0: 0; else the sum rounded. True |
| `MAResourceUpdate::leave` | `0x001782e0` (unnamed) | verified | the mech's flag cleared; occupants - 1 |
| `MAResourceUpdate::position` | `0x00178c00` (unnamed) | verified | assembly read: the parent's: MACorporal::GetPosition, an MADummyObj's slot 24, else zero. OpenMA: no parent gives zero |
| `MALevelStart::MALevelStart` | `0x0017a480 MALevelStart::MALevelStart` | verified | orientation 0, RandomDistance 25.0f (0x41c80000), team 0, +0x80 = 0; flags & ~0x80 \| 0x508 |
| `MALevelStart::create` | `0x0017a6b0 MALevelStart::Create` | deviation | allocator |
| `MALevelStart::~MALevelStart` | `0x0017a4d0`, `0x0017a360` | verified | |
| `MALevelStart::typeName`, `classInfo` | `0x0017a380`, `0x0017a350` | verified | "Level Start Point (Multiplayer)" |
| `MALevelStart::activate`, `onRemove` | `0x0017a7c0 MALevelStart::Activate`, `0x0017a760 MALevelStart::OnRemove` | verified | the UID appended to / its first entry erased from the start points 0x00389270 |
| `MALevelStart::copyFrom` | `0x0017a420 MALevelStart::CopyFrom` | deviation | without keepIdentity distance, orientation, team; then MADummyObj's; guard as above |
| `MALevelStart::drawHelper` | `0x0017a620` (unnamed) | verified | assembly read: RenderHelper (G01) circle at the position, radius RandomDistance, 20 segments, colour bytes 00 ff ff 40; an arrow along SetEuler(orientation, 0, 0), length 10, size 1, colour bytes ff ff 00 ff (E06, pending) |
| `MALevelStart::saveProperties`, `loadProperties` | `0x0017a830`, `0x0017aa50` | verified | StartOrientation, RandomDistance (float), TeamIndex (int32), then MADummyObj's |
| `MALevelStart::spawnPoints`, `orientationOf`, `randomDistanceOf`, `teamIndexOf` | the vector 0x00389270 and the fields +0xa4, +0xa8, +0xac | openma | for G02's respawn code; another class gives 0 |
| `MALevelChange::MALevelChange` | `0x0017b8a0 MALevelChange::MALevelChange` | verified | radius 5.0f, NextMission "", no vehicle; flags & ~0x8 \| 0x500 |
| `MALevelChange::create` | `0x0017b9a0 MALevelChange::Create` | deviation | allocator |
| `MALevelChange::~MALevelChange` | `0x0017ba50`, `0x0017b930` | verified | |
| `MALevelChange::typeName`, `classInfo` | `0x0017b6a0`, `0x0017b680` | verified | "Level Change Trigger" |
| `MALevelChange::update` | `0x0017b790 MALevelChange::Update` | deviation | x87: assembly read: with a vehicle, its body (+0x48) subtracted from the position, each difference rounded to float, FastLength3 below the radius (ordered): Game::RequestLevelChange(NextMission, the vehicle); then MAEntity::Update. OpenMA: a vehicle that is no MACorporal or has no body is out of range (the original reads +0xa0 whatever it is) |
| `MALevelChange::activate`, `findVehicle` | `0x0017b880`, `0x0017b830` (unnamed) | verified | assembly read: the parent of the library's first MAInput (post-order, exact class) is the vehicle; Activate answers true either way. The vehicle is kept as a pointer, as the original keeps it (no shipped level holds an MALevelChange) |
| `MALevelChange::copyFrom` | `0x0017bb00 MALevelChange::CopyFrom` | deviation | radius and NextMission whatever keepIdentity says; guard as above |
| `MALevelChange::saveProperties`, `loadProperties` | `0x0017bb60`, `0x0017bcc0` | verified | RadiusChange (float), NextMission (string up to the first NUL) |
| (inherited) | `0x0017b690` (jump to the no-op 0x00124670), `0x00179cc0`, `0x00131af0`, `0x00131b00`, `0x001433e0` | verified | MALevelStart likewise (and `0x00131b10`) |
| `MATemplate::MATemplate` | `0x0017be80` (unnamed) | verified | flags 0x80 and 0x20 cleared |
| `MATemplate::create` | `0x0017bed0 MATemplate::Create` | deviation | allocator |
| `MATemplate::~MATemplate` | `0x0017beb0`, `0x0017be60` | verified | |
| `MATemplate::validate` | `0x0017c050` (named maybe_MATemplate::PostLoad) | verified | MAEntity's, then fewer than two MATemplate in the library, else "Only one MATemplate can exist in the database". OpenMA: outside a library it passes |
| `MATemplate::isValidParent` | `0x0017bfa0 MATemplate::IsValidParent` | verified | assembly read: the parent is its library's root and the library has no MATemplate; then MoeEntity's (0x00070d30, true). OpenMA: a parent outside a library is refused |
| `MATemplate::classInfo` | `0x0017be50` | verified | |
| `MarkerInfo::MarkerInfo` | `0x0017c880` (unnamed) | verified | no markers; flag 0x80 cleared |
| `MarkerInfo::create` | `0x0017cad0 MarkerInfo::Create` | deviation | allocator |
| `MarkerInfo::~MarkerInfo` | `0x0017cbb0`, `0x0017c8c0` | verified | |
| `MarkerInfo::typeName`, `classInfo` | `0x0017c690`, `0x0017c680` | verified | "Markers" |
| `MarkerInfo::saveProperties` | `0x0017cdb0 MarkerInfo::SaveProperties` | verified | NumMarkers (uint32), m_pos%d (vec3), mname%d (string); then MoeEntity's default (0x00071750) |
| `MarkerInfo::loadProperties` | `0x0017d1b0 MarkerInfo::LoadProperties` | deviation | the markers erased, NumMarkers (default 0) appended, names empty by default. OpenMA: a missing m_pos%d gives zero (the original's default is stack garbage) |
| `MarkerInfo::m_markers` (std::vector) | `0x0017c6b0`, `0x0017c700`, `0x0017c710`, `0x0017c810`, `0x0017cbd0`, `0x0017ccfb` (its unwind funclet), `0x0017cd30`, `0x0017d160` | verified | STLport's vector of the 0x18-byte records |
| `MADummyObj::~MADummyObj` (unit G04) | `0x0017c130` (unnamed) | verified | the vtables reset, then MAEntity's; ported in G04's file (G04-entity.md) |
| std::vector | `0x000fd520` (deallocating a 12-byte-element array), `0x000fd5b0` (named maybe_EmptyVector::ctor, the three null words B01's static vectors start with) | verified | replaced by std::vector |
| `registerG27` | `0x00235490`, `0x002354b0`, `0x00235750`, `0x00236390`, `0x002363f0`, `0x00236450`, `0x002364b0`, `0x002364d0`, `0x00236510` StaticInit_Register_* | verified | the factories; the registrations are the registry's slots 157, 158, 179, 277, 280, 283, 286, 287, 289 |
| `dumpState` (port plan 4.5) | field dumps in offset order | open | deferred by the plan; members are in offset order with offset comments |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x001ff670` (named ResourceCache::FindOrLoadByCrc) | reassigned: it is slot 2 of the engine's resource managers (TextureManager 0x2ea854 and Class_2ea198, unit E04; MaterialManager 0x2ea2c0, E05; AnimationMgr 0x2ebdbc, E10; Class_32073c, Class_320760, E06), not the game's ResourceCache, and the engine module cannot call the game's: the first of those units ports it (E04). It needs File::GetCrc (vfs) and the managers' find and register helpers (0x00027680, 0x000276a0) |

## Not ported

| MA | Reason |
| --- | --- |
| `0x00177a80`, `0x00178320` | the editor's choice lists of ObjectiveType and ResourceType (no runtime caller) |
| slots 16-18 of the nine classes | the editor's DeclareAttributes, SetAttribute, GetAttribute |

## Calls into units not landed

The stubs of `G27Pending.h` (one per target, `MA_PENDING` with the target's
address):

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x00026640 File::GetCrc` | vfs | the ResourceCache | the stand-in above |
| the players' vector 0x00387cf4 (`0x00235320`), `0x000d2770 PlayerList::GetPlayer`, MAPlayer +0xec slot 0 (`0x000d3fe0`), `0x000d2880 MAPlayer::GetVehicle` | G03 | the nation statistics, Dead | 0 players, null, 0 |
| `0x00103090` (CountLivingMechs) | G28 | Alive, Dead | 0 |
| `0x000ef030`, `0x000ef050 MAMech::SetHeat`, MAMech +0x598, +0x590, +0x50c, +0x514 (`0x000f43b0`) | G05 | the resource zones | nothing, 0 |
| `0x001052f0 MechArmor::ApplyDamage` | G07 | the armour pads | nothing |
| `0x0020ea10 mgFX::SceneNode::SceneNode`, `0x0020e660 mgFX::SceneNode::Load` | E12 | InstantiateEffect, PreloadEffect | null (see PreloadEffect) |
| `0x00011900 RenderHelper::Get`, `0x0004aea0`, `0x0004aac0` | G01, E06 | MALevelStart::DrawHelper | nothing |

Calls into G02 (the World, Game::RequestLevelChange, World::TrackItPlayerStats,
the MAEntityLibrary), G04 (MAEntity, MADummyObj, MACorporal, the nations),
E07 (SceneMgr::LoadNodeFile, SceneNode's CloneTree and DestroyTree), E15 (the
library, the tree, the traversals) and E16 (MoeSubObject, the physics
body's position) are direct. This unit replaced the stubs that G02, G04 and
G22 had for its functions (the ResourceCache, the resource zones, the start
points, MARoot's header, the "it" objective).

## Name corrections

| MA | Was | Is |
| --- | --- | --- |
| `0x000ef030` | MAMech::AddWeaponHeat | MAMech::SetResourceZoneFlag (stores a byte at +0x4c0 + type; unit G05) |
| `0x001ff670` | ResourceCache::FindOrLoadByCrc | a resource manager's FindOrLoad (slot 2 of TextureManager and the others) |
| `0x000fd800` | FUN_000fd800 (classified STL) | ArtTestEntity::Activate |
| `0x000e99c0` | GameOptions::SetAllowedMechs | STLport's vector<uint32> assignment |

## Tests

`tests/game/mission/test_mission_state.cpp`: Reset; the 0x3c-character
names; an objective completing when all its variables are set and the
current one advancing, variable 29 once every enabled objective is complete;
skipped slots (-1, 30 and more) and disabled objectives; the byte AND (a
variable holding 2 is not set, in the first slot or a later one);
AdvanceCurrent's limits (9, then up to 10); the "it" objective; the global
statistics (stored user values, computed TimeLeft/Alive/Dead); the game
type tables. `test_mission_entities.cpp`: MARoot's constructor, its keys
into the root and the mission state (the legacy BriefingSound, am%d zeros
skipped, mf%d, ob%dobj%d -1 skipped, a missing ObjectiveEnabledBool
disabling), a save rebuilt from the MAObjectiveType entities and loaded
back, CopyFrom and keepIdentity, the PostLoad errors; MAGroup's parents;
MAObjectiveType's list and count per nation; the resource zone's keys,
pool, 250 ms hand-outs, refills after UsageWait and parent position; the
start points' order and fields; MALevelChange's keys and an activation
without an MAInput; MATemplate's parent and count rules; the marker list;
the art test marker with an empty list; FindOrCreateSubObject and the cache
without a file manager. `test_retail_mission.cpp` (gated): the root of every
level of Common.mgf loads as an MARoot whose header, mechs, variables and
objectives are its record's (with a dump of Mission01's five objectives);
Mission01.mgf's 158 .mtb trees, every modifier under a sub-object node,
flattened into the cache (one sub-object per name, 347 modifiers), cached
once and cloned into a level library.

## Summary

117 rows (covering 159 of the unit's 162 functions and the three it took
from STL): verified 87, fixed 0, deviation 25, inferred 0, open 2, openma 3;
not ported 2 (the editor's choice lists); missing 1 (reassigned to E04).
