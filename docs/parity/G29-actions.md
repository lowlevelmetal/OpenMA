# Parity record: G29 (the actions of the level scripts)

## Scope

Unit G29 of the port plan: MAAction, the base of the "then" half of the
level scripts, and its 19 action classes. A trigger that fires
(MATrigger::Fire, unit G28) calls slot 21 (Perform) of each of its children
that is kind of MAAction and passes itself; the action then acts on the
entities its fields name by UID (an entity and/or the members of a
MoeEntitySet, looked up in its own library) or on the trigger's triggering
entity: enabling AI, spawners and triggers, removing entities, changing
nations and attributes, playing sounds, starting camera sequences, setting
mission variables, ending the mission, changing level.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/mission/actions/MAAction.h/.cpp` | 86 / 72 | P | MAAction (0x74 bytes, 22 slots), the subclasses' shared slot copies, the shared slot 12 (0x169a00); OpenMA: the library lookup and set helpers |
| `src/game/mission/actions/MAActionNationWin.h/.cpp` | 56 / 90 | P | MAActionNationWin (0x7c), the winning nation 0x388b18 |
| `src/game/mission/actions/MAActionSwitchModel.h/.cpp` | 55 / 85 | P | MAActionSwitchModel (0x80) |
| `src/game/mission/actions/MAActionBroadcast.h/.cpp` | 61 / 68 | P | MAActionBroadcast (0x7c) |
| `src/game/mission/actions/MAActionStatInc.h/.cpp` | 61 / 86 | P | MAActionStatInc (0x80) |
| `src/game/mission/actions/MAActionDropShip.h/.cpp` | 61 / 87 | P | MAActionDropShip (0x7c) |
| `src/game/mission/actions/MAActionNation.h/.cpp` | 71 / 129 | P | MAActionNation (0x84), SetEntityNation |
| `src/game/mission/actions/MAActionPopupMenu.h/.cpp` | 65 / 72 | P | MAActionPopupMenu (0x80), the message 2 payload |
| `src/game/mission/actions/MAActionMissionVariableSet.h/.cpp` | 49 / 67 | P | MAActionMissionVariableSet (0x7c) |
| `src/game/mission/actions/MAActionRemoveEntity.h/.cpp` | 70 / 110 | P | MAActionRemoveEntity (0x80), RemoveOne |
| `src/game/mission/actions/MAActionMoeEFX.h/.cpp` | 60 / 103 | P | MAActionMoeEFX (0x78) |
| `src/game/mission/actions/MAActionCamera.h/.cpp` | 60 / 76 | P | MAActionCamera (0x84) |
| `src/game/mission/actions/MAActionAI.h/.cpp` | 64 / 112 | P | MAActionAI (0x80) |
| `src/game/mission/actions/MAActionResponse.h/.cpp` | 63 / 103 | P | MAActionResponse (0x80) |
| `src/game/mission/actions/MAActionGameCondition.h/.cpp` | 50 / 60 | P | MAActionGameCondition (0x84) |
| `src/game/mission/actions/MAActionLights.h/.cpp` | 61 / 112 | P | MAActionLights (0x7c), ApplyLightAction |
| `src/game/mission/actions/MAActionSound.h/.cpp` | 77 / 124 | P | MAActionSound (0x84), the interruptible sound list 0x389168 |
| `src/game/mission/actions/MAActionMovie.h/.cpp` | 55 / 75 | P | MAActionMovie (0x8c) |
| `src/game/mission/actions/MAActionNewZone.h/.cpp` | 52 / 66 | P | MAActionNewZone (0x80) |
| `src/game/mission/actions/MAActionAttribute.h/.cpp` | 86 / 202 | P | MAActionAttribute (0x84), Apply |
| `src/game/mission/actions/ActionClassIds.h` | 38 | P | the class-id globals the actions test against |
| `src/game/mission/actions/RegisterG29.cpp`, `G29.regunit` | 63 / 1 | P | the 20 classes' factories |
| `src/game/mission/actions/G29Pending.h/.cpp` | 149 / 180 | O | the stubs of G29's calls into code not ported yet |
| `tests/game/actions/*` | 1129 | O | unit tests; `test_retail_actions.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x104490-0x104525, 0x104640-0x1046fe,
0x1047d0-0x104bab, 0x165cc0-0x165d46, 0x165df0-0x165e3e, 0x165f40-0x166556,
0x1665e0-0x16665e, 0x166720-0x166c33, 0x166d30-0x166d7e, 0x166e80-0x1674b6,
0x167580-0x16762e, 0x167780-0x167eb6, 0x168050-0x1680ae, 0x1681f0-0x168bae,
0x168d30-0x1691d6, 0x1692d0-0x16933e, 0x169410-0x169876, 0x169950-0x169a7e,
0x169b80-0x16a236, 0x16a2b0-0x16a37e, 0x16a410-0x16a786, 0x16a870-0x16ad46,
0x16ae30-0x16ae7e, 0x16af80-0x16b736, 0x16b800-0x16b84e, 0x16b950-0x16c046,
0x16c0f0-0x16c103, 0x16c1a0-0x16c576, 0x16c650-0x16c71e, 0x16c7e0-0x16cca6,
0x16ce10-0x16d1ef, 0x16d2e0-0x16d846, 0x16d920-0x16db77, 0x16dc20-0x16df06,
0x16dfb0-0x16e226, 0x16e290-0x16e4a6, 0x16e600-0x16e65e, 0x16e7a0-0x16f451,
0x235510-0x235528, 0x235fb0-0x236188, 0x2361b0-0x236228 (241 functions).

Classes (vtables primary, +0x20, +0x24): MAAction 0x30e4a0, 0x30e494,
0x30e48c; MAActionNationWin 0x2ffe90..; MAActionSwitchModel 0x30cbc0..;
MAActionBroadcast 0x30cd38..; MAActionStatInc 0x30ce48..; MAActionDropShip
0x30cf80..; MAActionNation 0x30d150..; MAActionPopupMenu 0x30d2e8..;
MAActionMissionVariableSet 0x30d3e0..; MAActionRemoveEntity 0x30d540..;
MAActionMoeEFX 0x30d6e8..; MAActionCamera 0x30d820..; MAActionAI 0x30d898..;
MAActionResponse 0x30d9f8..; MAActionGameCondition 0x30dc08..;
MAActionLights 0x30dc90..; MAActionSound 0x30df20..; MAActionMovie
0x30e028..; MAActionNewZone 0x30e100..; MAActionAttribute 0x30e188... Each
class's slots were read from its vtable (local/re/index/vtables.tsv) and
declared in slot order on E15's MoeEntity: slot 21 (+0x54, `perform`) is
introduced by MAAction. The subclasses' slots 2, 3, 7, 9, 10, 11 and +0x24
slot 0 are one set of shared copies (0x16dee0, 0x104520, 0x104630,
0x1044c0, 0x124670, 0x1025c0, 0x126890) whose bodies are MoeEntity's
(0x104520 is MAAction::IsValidParent again); they are inherited and cited
in MAAction.h. The editor slots 16-18 are not declared.

How it was read: every function with REA, pseudocode for the structure and
the assembly wherever the pseudocode lost a branch, an argument or a
register (0x104640, 0x165f40, 0x1665e0,
0x166e80, 0x167580, 0x1682d0, 0x168600, 0x169950, 0x16a300, 0x16a410, 0x16a870,
0x16af80, 0x16c650 with its jump table 0x16c6a8, 0x16d010, 0x16d140,
0x16e7a0 with its jump table 0x16e9ec, 0x16eb00, 0x16ee60, and the callers'
0x175c10 MATrigger::Fire and 0x6be30 PreActivateTree); bytes for the key
0x30d0ec ("Land") and the constants 0x2e83ac (0.0f), 0x2e8dc0 (1.0f),
0x2e8393 (""). The data-section double 0x364600 is the timer's frame step.
The body without a function 0x16c509 (units.json `nofunc_bodies`) was
carved and read: it is the NOP padding after MAActionLights::GetClassInfo.

x87: the unit has no `x87_review` entries; the float code was read in the
assembly all the same: MAActionAttribute's Accuracy passes float(+0x18c +
delta) (FSTP to the argument), its Heat stores frameDt (double) * delta +
heat to a float local and compares that float (ordered compares, `test ah,
0x41` / `test ah, 5; jp`, so an unordered sum floors to itself and caps at
the capacity), its zero tests (`test ah, 0x44; jnp`) treat NaN as non-zero,
its upgrade level converts delta - 1.0f with `_ftol2` (`ftolU32`); the
camera's Delay and the attribute's ModifierDelta store Variant::AsFloat's
x87 answer as a float.

Frame rate (port plan 4.11): the actions run in game frames only (inside a
trigger's Update or Execute); they keep no drawn state. What they start
(effects, camera sequences, sounds, movies) belongs to the units that draw
it.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAAction::MAAction` | `0x0016f220` (the constructor) | verified | MoeEntity's; no flag of its own (the subclasses set 0x8) |
| `MAAction::create` | `0x0016f2a0 MAAction::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" pool (E01): memory only. Likewise every Create below |
| `MAAction::~MAAction` | `0x0016f370 MAAction::ScalarDeletingDtor`, `0x0016f240` (the destructor) | verified | |
| `MAAction::isValidParent` | `0x0016f390 MAAction::IsValidParent`, its copy `0x00104520` (every subclass's slot 3) | verified | null refused; a parent kind of MAGroup or MATrigger. The original compares the class names of the parent's chain without case (0x6ddb0); the class ids answer the same for registered classes |
| `MAAction::typeName` | `0x0016f290` | verified | "Action (Generic)" |
| `MAAction::copyFrom` | `0x0016f260 MAAction::CopyFrom` | verified | MoeEntity's (the IsKindOf answer is dropped) |
| `MAAction::classInfo` | `0x0016f210 MAAction::GetClassInfo` | verified | |
| `MAAction::perform` | `0x00011b30` (MAAction's slot 21) | verified | no-op. The argument is the performing entity: MATrigger::Fire (0x175c10) passes the trigger (assembly read) |
| (inherited) | `0x0016dee0` (slot 2), `0x001044c0` (slot 9), `0x00104630` (slot 7), `0x00124670` (slot 10), `0x001025c0` (slot 11) | verified | MoeEntity's Validate (0x70e90) and Activate (0x70d10) answers, two no-ops, true: MoeEntity's bodies, inherited |
| `MAAction::replaceTargetUids` | `0x00169a00` (named maybe_MAEntityShared_RemapEntityUID; slot 12 of RemoveEntity and Attribute) | verified | +0x74 and +0x78 follow the replacement, then MoeEntity's ReplaceSetMember |
| `MAAction::findInLibrary`, `asSet`, `markAsSubclass` | (FindByUID on +0x68; the set casts; the constructors' flag) | openma | helpers. A UID naming an entity that is no set has no members here (the original asks IsKindOf(MoeEntitySet), ignores the answer and reads +0x74 of whatever it is) |
| `registerG29` | `0x00235510`, `0x00235fb0`..`0x00236170`, `0x002361b0`..`0x00236210` StaticInit_Register_* | verified | the class registrations are the registry's slots (161, 246-260, 262-265); the factories are attached here |
| `MAActionNationWin::MAActionNationWin`, `create`, `~` | `0x001046b0`, `0x001047d0 Create`, `0x001046e0`, `0x001044a0` | deviation | flag 0x8; the original leaves the two fields unset (whatever the pool held; assembly read); OpenMA sets 0 and false, which shows only when a record lacks a key |
| `MAActionNationWin::typeName`, `classInfo` | `0x00104510`, `0x00104490` | verified | "Action - Nation Win" |
| `MAActionNationWin::copyFrom` | `0x001044d0 MAActionNationWin::CopyFrom` | deviation | nation and flag unless keepIdentity. OpenMA: taken from an MAActionNationWin only (the original asks IsKindOf, ignores the answer and reads src's fields); the same guard in every CopyFrom below, as E15's and G22's |
| `MAActionNationWin::perform` | `0x00104640 MAActionNationWin::Execute` | verified | assembly read: without the flag or a trigger source: 0x388b18 = own nation; else the triggering entity, when an MAEntity, gives its nation (+0x90); none: unchanged |
| `MAActionNationWin::saveProperties`, `loadProperties` | `0x001048a0`, `0x00104a20` | verified | m_nWinNation, m_bUseTriggerNation (int32; the flag loads as != 0) |
| `MAActionNationWin::winningNation`, `setWinningNation` | the static 0x388b18 | openma | accessors of the global G32 and G40 read |
| `MAActionSwitchModel::MAActionSwitchModel`, `create`, `~` | `0x00165df0`, `0x00165fc0 Create`, `0x00165e20`, `0x00165cd0` | verified | the three fields 0, flag 0x8 |
| `MAActionSwitchModel::typeName`, `classInfo` | `0x00165d40`, `0x00165cc0` | verified | "Action - Switch Model" |
| `MAActionSwitchModel::copyFrom` | `0x00165cf0` | deviation | three fields unless keepIdentity; guard |
| `MAActionSwitchModel::perform` | `0x00165f40 MAActionSwitchModel::Execute` | verified | assembly read: the index is the own one, or with m_bUseNation and an MAEntity source Nation::ToTeamIndex(source +0x90); the entity must be a corporal whose node (+0xa8) has type 7: SwitchNode::Select (E10, pending) |
| `MAActionSwitchModel::saveProperties`, `loadProperties` | `0x001660a0`, `0x001662b0` | verified | m_nEntityID (uint32), m_nSwitchIndex, m_bUseNation (int32, kept as an int) |
| `MAActionBroadcast::MAActionBroadcast`, `create`, `~` | `0x00166600`, `0x00166720 Create`, `0x00166640`, `0x001664f0` | verified | text id 0, 3 seconds, flag 0x8 (review: the assembly stores +0x74 = 0; it is not left unset) |
| `MAActionBroadcast::typeName`, `classInfo` | `0x00166550`, `0x001664e0` | verified | "Action - Broadcast msg" |
| `MAActionBroadcast::copyFrom` | `0x00166510` | deviation | guard |
| `MAActionBroadcast::perform` | `0x001665e0 MAActionBroadcast::Execute` | deviation | assembly read: World::GetText(id), then the application's message 0 (0xc7e30) with the text and the seconds. OpenMA: GetText answers a copy, which the action keeps (m_text) so that the pointer handed over lives as long as the action (the original's points into the level's string table) |
| `MAActionBroadcast::saveProperties`, `loadProperties` | `0x00166800`, `0x00166980` | verified | m_nTextID (uint32), m_nSeconds (int32) |
| `MAActionStatInc::MAActionStatInc`, `create`, `~` | `0x00166d30`, `0x00166f10 Create`, `0x00166d60`, `0x00166b20` | verified | the three fields 0 (review: the assembly stores them; they are not left unset), flag 0x8 |
| `MAActionStatInc::typeName`, `classInfo` | `0x00166b90`, `0x00166b10` | verified | "Action - Stat Increment" |
| `MAActionStatInc::copyFrom` | `0x00166b40` | deviation | guard |
| `MAActionStatInc::perform` | `0x00166e80 MAActionStatInc::Execute` | verified | assembly read: stat != -1 and a trigger source: from the triggering entity up the parents, the first exactly MAPlayer gets AddStat(stat, amount); global stat != -1: Set(Get + amount) (a wrapping add), then Get again (answer dropped) |
| `MAActionStatInc::saveProperties`, `loadProperties` | `0x00166ff0`, `0x00167200` | verified | m_nStat, m_nGlobalStat, m_nAmount (int32) |
| `MAActionDropShip::MAActionDropShip`, `create`, `~` | `0x001675d0`, `0x00167780 Create`, `0x00167610`, `0x00167440` | verified | the entity UID 0 and the three flags false (review: the assembly stores them; they are not left unset), flag 0x8 |
| `MAActionDropShip::validate` | `0x00167b00` (named maybe_MAActionDropShip::PostLoad) | verified | MoeEntity's, then "DropShip Entity is not found in current database" |
| `MAActionDropShip::typeName`, `classInfo` | `0x001674b0`, `0x00167430` | verified | "Action - DropShip TakeOff/Land" |
| `MAActionDropShip::copyFrom` | `0x00167460` | deviation | guard |
| `MAActionDropShip::perform` | `0x00167580 MAActionDropShip::Execute` | verified | assembly read: an MAFlyer entity takes +0x447 = take-off, +0x446 = land, +0x445 = crash (G10, pending) |
| `MAActionDropShip::saveProperties`, `loadProperties` | `0x00167860`, `0x00167b60` | verified | TakeOff, Land (the 4-byte string 0x30d0ec), Crash (int32), ActionEntity (uint32) |
| `MAActionNation::MAActionNation`, `create`, `~` | `0x00168050`, `0x001681f0 Create`, `0x00168090`, `0x00167e40` | verified | four fields 0, flag 0x8 |
| `MAActionNation::validate` | `0x00168710` (named maybe_MAActionNation::PostLoad) | verified | the entity first ("Nation entity is not found in current database"), then the set ("Nation set does not exist") |
| `MAActionNation::typeName`, `classInfo` | `0x00167eb0`, `0x00167e30` | verified | "Action - Nation Set" |
| `MAActionNation::copyFrom` | `0x00167e60` | deviation | guard |
| `MAActionNation::setEntityNation` | `0x001682d0` (unnamed) | deviation | assembly read: MAGameState::Get first; a player with a vehicle stands for it (GetVehicle asked twice); a new side nation (not 0, not 5) appends the UID (+0x28) to MAGameState's tracked list (0x107430, G07, pending), an old side nation forgets it (0x181fe0); then +0x90. OpenMA: a vehicle that stands in for a class not ported yet has no nation to change |
| `MAActionNation::perform` | `0x00168600 MAActionNation::Execute` | verified | assembly read: the trigger nation as NationWin's; the set's MAEntity members, then the entity |
| `MAActionNation::saveProperties`, `loadProperties` | `0x00168360`, `0x001687b0` | verified | AISet, ActionEntity (uint32), Nation, m_bUseTriggerNation (int32) |
| `MAActionPopupMenu::MAActionPopupMenu`, `create`, `~` | `0x00168b60`, `0x00168d70 Create`, `0x00168b90`, `0x00168a90` | verified | both ids 0, +0x7c set, flag 0x8 |
| `MAActionPopupMenu::typeName`, `classInfo` | `0x00168af0`, `0x00168a80` | verified | "Popup Menu" |
| `MAActionPopupMenu::copyFrom` | `0x00168ab0` | deviation | the two ids unless keepIdentity (+0x7c never); guard |
| `MAActionPopupMenu::perform` | `0x00168d30 MAActionPopupMenu::Execute` | verified | with an application: HandleMessage(2, &{caption, body, +0x7c}, 0); the 12-byte record is `PopupMenuMessage` |
| `MAActionPopupMenu::saveProperties`, `loadProperties` | `0x00168e50`, `0x00168fd0` | verified | CaptionTextID, BodyTextID (uint32) |
| `MAActionMissionVariableSet::MAActionMissionVariableSet`, `create`, `~` | `0x001692f0`, `0x00169410 Create`, `0x00169320`, `0x00169170` | deviation | flag 0x8; the original leaves the two fields unset (whatever the pool held; assembly read); OpenMA sets 0 and false, which shows only when a record lacks a key |
| `MAActionMissionVariableSet::typeName`, `classInfo` | `0x001691d0`, `0x00169160` | verified | "Action - Set Mission Variable" |
| `MAActionMissionVariableSet::copyFrom` | `0x00169190` | deviation | both fields whatever keepIdentity says; guard |
| `MAActionMissionVariableSet::perform` | `0x001692d0 MAActionMissionVariableSet::Execute` | verified | 0 <= variable < 30: the byte 0x388670 + variable = state (G27's array, pending) |
| `MAActionMissionVariableSet::saveProperties`, `loadProperties` | `0x001694e0`, `0x00169660` | verified | MissionVariableSet, VariableState (int32) |
| `MAActionRemoveEntity::MAActionRemoveEntity`, `create`, `~` | `0x00169a30`, `0x00169c00 Create`, `0x00169a60`, `0x00169800` | verified | UIDs 0, ShowKillEffect, flag 0x8 |
| `MAActionRemoveEntity::validate` | `0x00169ef0` | verified | the entity first, then the set ("Remove entity is not found in current database", "Remove entity set is not found in current database") |
| `MAActionRemoveEntity::typeName`, `classInfo` | `0x00169870`, `0x001697f0` | verified | "Action Remove Entity" |
| `MAActionRemoveEntity::replaceSetMember` | `0x00169a00` | verified | `replaceTargetUids` |
| `MAActionRemoveEntity::copyFrom` | `0x00169820` | deviation | without keepIdentity the UIDs and **ShowKillEffect = src's entity UID != 0** (the original reads +0x78 for +0x7c: kept); guard |
| `MAActionRemoveEntity::removeOne` | `0x00169950` (unnamed) | verified | assembly read: ShowKillEffect and a corporal: an MADestroyedMsg from this action, its +0x18 byte the flag, posted (G07, pending); otherwise SetPendingDelete(1) |
| `MAActionRemoveEntity::perform` | `0x00169b80 MAActionRemoveEntity::Execute` | verified | both looked up first; the entity, then the set's members |
| `MAActionRemoveEntity::saveProperties`, `loadProperties` | `0x00169ce0`, `0x00169f90` | verified | ActionSet, ActionEntity (uint32), ShowKillEffect (int32) |
| `MAActionMoeEFX::MAActionMoeEFX`, `create`, `~` | `0x0016a2b0`, `0x0016a4b0 Create`, `0x0016a2e0`, `0x0016a1d0` | verified | no effect, flag 0x8 |
| `MAActionMoeEFX::typeName`, `classInfo` | `0x0016a230`, `0x0016a1c0` | verified | "Action Moe EFX" |
| `MAActionMoeEFX::preActivate` | `0x0016a300` (named maybe_MAActionMoeEFX::OnRemove; it is slot 11, PreActivate) | verified | assembly read: the World's +0x14 read (dropped); with an effect id the template spawned (scene nodes, loadouts, not activated); an MAEffect is pre-activated (the answer kept, via 0x6be30, whose return E15 now passes on) and destroyed; no spawn or no MAEffect: false (a non-effect is left alive, as in the original); and-ed with the base's true (0x1433e0) |
| `MAActionMoeEFX::copyFrom` | `0x0016a1f0` | deviation | the id whatever keepIdentity says; guard |
| `MAActionMoeEFX::perform` | `0x0016a410 MAActionMoeEFX::Execute` | deviation | assembly read: an id and an MATriggerPoint source: spawn and activate; attached last under FindFirstOfClass(library root, MATerrain); body +0x48 = trigger +0x90 (G28, pending); corporal flag 0x1000 cleared. OpenMA: no terrain entity (a stand-in until it is ported) or no body leaves those steps out where the original would crash |
| `MAActionMoeEFX::saveProperties`, `loadProperties` | `0x0016a580`, `0x0016a660` | verified | "Moe Effect ID" (uint32) |
| `MAActionCamera::MAActionCamera`, `create`, `~` | `0x0016a8d0`, `0x0016a970 Create`, `0x0016aa50`, `0x0016a910` | verified | delay 0, empty list, flag 0x8 |
| `MAActionCamera::typeName`, `classInfo` | `0x0016a780 MAActionCamera::GetTypeName`, `0x0016a740` | verified | "Action - Activate Camera" |
| `MAActionCamera::activate` | `0x0016aa70 MAActionCamera::Activate` | verified | MoeEntity's first; each child exactly MoeEntityReference appends its +0x74; the list is not emptied (a second activation appends again) |
| `MAActionCamera::copyFrom` | `0x0016a750` | verified | MAAction's only |
| `MAActionCamera::perform` | `0x0016a870 MAActionCamera::Execute` | verified | assembly read: the first UID's entity, when an MACamera, gets slot 27 (StartSequenceDelayed, 0x13fff0, G15, pending)(delay, 0, &list, 0) |
| `MAActionCamera::saveProperties`, `loadProperties` | `0x0016aaf0`, `0x0016abd0` | verified | Delay (float) |
| `MAActionAI::MAActionAI`, `create`, `~` | `0x0016ae30`, `0x0016b0f0 Create`, `0x0016ae60`, `0x0016acd0` | verified | UIDs 0, disable, flag 0x8 |
| `MAActionAI::validate` | `0x0016b3e0` | verified | "AI Entity is not found in current database", "AI enable/disable set does not exist" |
| `MAActionAI::typeName`, `classInfo` | `0x0016ad40`, `0x0016acc0` | verified | "Action - Entity Enable/Disable" |
| `MAActionAI::copyFrom` | `0x0016acf0` | deviation | guard |
| `MAActionAI::apply`, `perform` | `0x0016af80 MAActionAI::Execute` | verified | assembly read: per target, MASpawner SetEnabled (0x119280, G20), else MAMover: slot 42's object +0x84 written only when it differs (G07), else MATrigger SetEnabled (0x1759a0, G28); the set's members, then the entity (all pending) |
| `MAActionAI::saveProperties`, `loadProperties` | `0x0016b1d0`, `0x0016b480` | verified | AISet (uint32), EnableAI (int32), ActionEntity (uint32) |
| `MAActionResponse::MAActionResponse`, `create`, `~` | `0x0016b800`, `0x0016ba30 Create`, `0x0016b830`, `0x0016b6c0` | verified | UIDs 0, activate, flag 0x8 |
| `MAActionResponse::validate` | `0x0016bd20` | verified | "AI Entity is not found in current database" (the AI action's text, in the original too), "Response set does not exist" |
| `MAActionResponse::typeName`, `classInfo` | `0x0016b730`, `0x0016b6b0` | verified | "Action - Object Response" |
| `MAActionResponse::copyFrom` | `0x0016b6e0` | deviation | guard |
| `MAActionResponse::request`, `perform` | `0x0016b950 MAActionResponse::Execute` | verified | corporals with flag 0x4000000: RequestRespondState(activate ? 1 : 2) (G04); the set's members, then the entity |
| `MAActionResponse::saveProperties`, `loadProperties` | `0x0016bb10`, `0x0016bdc0` | verified | ResponseSet, ResponseActivate, ActionEntity saved; ResponseSet, ActionEntity, ResponseActivate loaded |
| `MAActionGameCondition::MAActionGameCondition`, `create`, `~` | `0x0016c1a0`, `0x0016c270 Create`, `0x0016c320`, `0x0016c210` | verified | condition 0, an empty string at +0x78 (no reader), flag 0x8 |
| `MAActionGameCondition::typeName`, `classInfo` | `0x0016c040`, `0x0016bff0` | verified | "Action - Game Conditions" |
| `MAActionGameCondition::copyFrom` | `0x0016c000` | deviation | the condition whatever keepIdentity says; guard |
| `MAActionGameCondition::perform` | `0x0016c0f0 MAActionGameCondition::Execute` | verified | GameOptions::Get() +0x11c = condition, through the ICF setter 0x216f80 (G03, pending) |
| `MAActionGameCondition::saveProperties`, `loadProperties` | `0x0016c340`, `0x0016c420` | verified | GameCondition (int32) |
| `MAActionLights::MAActionLights`, `create`, `~` | `0x0016c6c0`, `0x0016c840 Create`, `0x0016c700`, `0x0016c510` | verified | no set, action 2, flag 0x8 |
| `MAActionLights::validate` | `0x0016caa0` | verified | "Light set does not exist" |
| `MAActionLights::typeName`, `classInfo` | `0x0016c570`, `0x0016c500` | verified | "Lights" |
| `MAActionLights::copyFrom` | `0x0016c530` | deviation | guard |
| `MAActionLights::applyLightAction` | `0x0016c650` (unnamed) | verified | assembly and jump table read: 0, 1 SetLightsDisabled(0 / 1); 2, 3 SetLightsOn(0 / 1) (G04); the editor's labels "Light On" = 2, "Light Off" = 3 are the other way round |
| `MAActionLights::perform` | `0x0016c7e0 MAActionLights::Execute` | verified | the set's members only |
| `MAActionLights::saveProperties`, `loadProperties` | `0x0016c920`, `0x0016cb00` | verified | LightSet (uint32), LightAction (int32) |
| `MAActionSound::MAActionSound`, `create`, `~` | `0x0016ce60`, `0x0016cf40 Create`, `0x0016cff0`, `0x0016cee0` | verified | interruptible, interrupting, not stopping the music, flag 0x8 |
| `MAActionSound::validate` | `0x0016d140` (named maybe_MAActionSound::PostLoad) | verified | assembly read: with a name, the error "Sound event not available '<name>'" when ChatterBox::HasEvent answers **true** (0xd1670 answers whether the event map holds the name: the check is inverted in the executable, kept; no runtime caller) |
| `MAActionSound::typeName`, `classInfo` | `0x0016cca0`, `0x0016cc90` | verified | "Action Sound" |
| `MAActionSound::copyFrom` | `0x0016d0d0` | deviation | the name always (unless the same object), the flags unless keepIdentity; guard |
| `MAActionSound::stopInterruptibleSounds` | `0x0016ce10 MAActionSound::StopInterruptibleSounds` | verified | each handle stopped (ChatterBox::Get per handle), the list emptied (G30, pending) |
| `MAActionSound::perform` | `0x0016d010 MAActionSound::Execute` | deviation | assembly read: with a name: interrupting stops the list; stopping the music disables GameOptions +0x124 (the Game)'s music controller (+0x88); PlayEvent(name, null, 0); an interruptible handle is appended. OpenMA: the music step waits for the game options (G03): nothing until then |
| `MAActionSound::interruptibleSounds` | the static vector 0x389168 | openma | accessor |
| `MAActionSound::saveProperties`, `loadProperties` | `0x0016d2e0`, `0x0016d570` | fixed | SoundEvent (string of the characters, 0x2bb70; loaded up to the first NUL), InterruptableSound, InterruptsOtherSound, StopsMusic (int32). Review (assembly read): unlike every other action, the three flags load with the constant defaults 1, 1 and 0, not the members' values; the port used the members and now uses the constants |
| `MAActionMovie::MAActionMovie`, `create`, `~` | `0x0016d950`, `0x0016da40 Create`, `0x0016daf0`, `0x0016d9d0` | verified | two empty strings, flag 0x8 |
| `MAActionMovie::typeName`, `classInfo` | `0x0016d840`, `0x0016d830` | verified | "Action Movie" |
| `MAActionMovie::copyFrom` | `0x0016db10` | deviation | both strings whatever keepIdentity says; guard |
| `MAActionMovie::perform` | `0x0016d920 MAActionMovie::Execute` | verified | with an application: HandleMessage(1, movie, target) |
| `MAActionMovie::saveProperties`, `loadProperties` | `0x0016dc20`, `0x0016dd50` | verified | Movie, Target (strings of the characters; loaded up to the first NUL) |
| `MAActionNewZone::MAActionNewZone`, `create`, `~` | `0x0016dfb0`, `0x0016e110 Create`, `0x0016e1c0`, `0x0016e020` | verified | empty name, flag 0x8 |
| `MAActionNewZone::typeName`, `classInfo` | `0x0016df00`, `0x0016ded0` | verified | "Action New Zone" |
| `MAActionNewZone::copyFrom` | `0x0016e1e0` | deviation | the name whatever keepIdentity says; guard |
| `MAActionNewZone::perform` | `0x0016e080 MAActionNewZone::Execute` | verified | PlayerList::GetPlayer(0, null) with a vehicle (asked twice): Game::RequestLevelChange(name's characters, vehicle) (G03 pending; the request is G02's) |
| `MAActionNewZone::saveProperties`, `loadProperties` | `0x0016e290`, `0x0016e340` | verified | NextMission (a string of the whole STL string, 0x2c950; loaded up to the first NUL) |
| `MAActionAttribute::MAActionAttribute`, `create`, `~` | `0x0016e600`, `0x0016ea10 Create`, `0x0016e640`, `0x0016e430` | verified | four fields 0, flag 0x8 |
| `MAActionAttribute::validate` | `0x0016ee60` | verified | assembly read: entity, set, then modifier 6 needs the delta's bits 0x40000000 or 0x40400000 ("Minimum Weapon Upgrade Level must be set to 2 or 3!") |
| `MAActionAttribute::typeName`, `classInfo` | `0x0016e4a0`, `0x0016e420` | verified | "Action Attribute" |
| `MAActionAttribute::replaceSetMember` | `0x00169a00` | verified | `replaceTargetUids` |
| `MAActionAttribute::copyFrom` | `0x0016e450` | deviation | guard |
| `MAActionAttribute::apply` | `0x0016e7a0` (unnamed; ftol) | verified | x87: assembly and jump table read: 0 mover accuracy float(+0x18c + delta) to 0x105bd0 (G07); 1 mover +0x1a0 = delta; 2 mech heat (`heatAfter`) to MAMech::SetHeat (G05); 3 MAEntity +0x94 = delta != 0 (G04); 4 mech slot 47(delta != 0); 5 mover slot 43(delta != 0, 0); 6 corporal with delta bits 2.0f / 3.0f: RefillWeaponGroups(ftol(delta - 1.0f)) (G04); 7 corporal 0xe62d0 (ResetWeaponGroups, G04); other modifiers nothing |
| `MAActionAttribute::heatAfter` | `0x0016e7a0` (modifier 2) | verified | x87: float(frameDt double * delta + heat) stored; floored at 0 unless unordered; the capacity when the floored value is not below it, else the sum floored again |
| `MAActionAttribute::perform` | `0x0016eb00 MAActionAttribute::Execute` | verified | assembly read: both looked up; the entity, then the set's members; without either a trigger source's triggering entity: a set gives its members, anything else is applied |
| `MAActionAttribute::saveProperties`, `loadProperties` | `0x0016ebc0`, `0x0016ef40` | verified | ActionSet, ActionEntity, Modifier (uint32), ModifierDelta (float) |

Not ported: `0x00166ba0`, `0x00166bf0` (MAActionStatInc's editor choice
lists of the stats, used by DeclareAttributes 0x166c40), `0x00168b00`,
`0x00168b30` (the editor's text choice list of MAActionPopupMenu's and
MAActionBroadcast's DeclareAttributes 0x168bb0, 0x166560). Not code:
`0x0016c509` (padding).

Changes outside the unit, with their evidence:

* E15 `MoeEntityLibrary::preActivateTree` (MA 0x0006be30) answers the
  traversal's answer: the original tail-calls TraversePreOrderThis and
  MAActionMoeEFX::PreActivate reads EAX.
* G02 `MAGameState`'s tracked-entity vector (+0x9e4) holds UIDs, not
  pointers: MA 0x00107430 (called by MAMover::Activate 0x107470) appends a
  mover's +0x28 and MA 0x001682d0 forgets one by +0x28 through
  `forgetEntity` (MA 0x00181fe0), whose parameter is now the UID.

Foundation and other units' code the unit uses: E15's MoeEntity, library,
sets, references and AppBase; G02's World (GetText, PostAppMessage,
SpawnTemplate), Game (RequestLevelChange, the music controller) and
MAGameState; G04's MAEntity, MACorporal (lights, respond states, weapon
groups, the body) and Nation::ToTeamIndex; core's timer and `_ftol2`;
moe's Variant and PropertyBag.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x00175980`, `0x001759a0`, MATriggerPoint +0x90 | the triggering entity, trigger enabling, the point's position: the actions that read the trigger do nothing until it lands | unit G28 |
| `0x000d2770`, `0x000d2880`, `0x000e5850`, GameOptions +0x11c / +0x124 | players, stats, the game condition, the Game for the music | unit G03 |
| `0x00103100`, `0x00103150`, the mission variables 0x388670 | global stats and mission variables | unit G27 |
| `0x00107430`, `0x00105bd0`, MAMover slots 42 / 43 and +0x18c / +0x1a0, `0x00186ed0` | movers' AI, accuracy, engagement, defence; the destroyed message; the tracked list | unit G07 |
| `0x000ef050`, MAMech +0x590 / +0x598 and slot 47 | heat and jump jets | unit G05 |
| MAFlyer +0x445..+0x447, `0x0013fff0`, `0x00119280` | drop ships, camera sequences, spawners | units G10, G15, G20 |
| `0x000d2220`, `0x000d2060`, `0x000d1290`, `0x000d1670`, `0x00181570` | sound events and the music | unit G30 |
| `0x00058150` | the switch node's selection | unit E10 |
| App::HandleMessage 0, 1, 2 | the receivers of the broadcast, movie and popup messages | unit G01 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/actions/test_actions.cpp`: the factories (no stand-ins, flag
0x8 on the subclasses only); the type names; the constructors' defaults;
IsValidParent (group, trigger, others, null); the properties of every
class (keys, types, missing keys keeping the constructors' values, strings
up to the first NUL, the response's save order); CopyFrom with and without
keepIdentity (the classes that copy regardless, the camera that copies
nothing, RemoveEntity's ShowKillEffect from src's entity UID, another
class's fields not read); slot 12's remap; NationWin's winner; SwitchModel
on plain and switch nodes; the application messages 0, 1 and 2 (the popup
payload read during the call); Nation over a set and an entity with
MAGameState's tracked list; RemoveEntity's deletion order and the
destroyed-message path; the validate texts; the camera's reference
collection and re-collection; the lights' four actions on a corporal; the
response's states 1 and 2 on corporals with and without respond states;
AI's dispatch by class; the attribute's heat clamp (rounding the sum once,
NaN to the capacity) and Invulnerable (-0.0 as zero, NaN as non-zero); the
sound's interruptible list; MoeEFX's preload answer; the pending targets.
`test_retail_actions.cpp` (gated): Mission01's 82 actions (37 AI, 1
attribute, 2 camera, 1 drop ship, 2 game condition, 5 mission variable, 1
MoeEFX, 4 popup, 11 remove, 2 response, 16 sound) are made as their classes
with the fields their records hold, save the same values back, sit under a
trigger or a group, and the two camera actions collect references that
name entities of the level.

## Review

An independent review re-read these functions with REA (the assembly for
each): 0x16e7a0 with its jump table 0x16e9ec and the double 0x364600, 0x16eb00,
0x16e450, 0x16c650 with its jump table 0x16c6a8, 0x16c7e0, 0x1682d0, 0x168600,
0x104640, 0x169950, 0x169b80, 0x169820, 0x16a410, 0x16a300, 0x16af80,
0x16b950, 0x16aa70, 0x16a870, 0x165f40, 0x166e80, 0x1665e0, 0x167580,
0x168d30, 0x1692d0, 0x16c0f0, 0x16d920, 0x16e080, 0x16d010, 0x16d0d0,
0x16d140 (and its strings 0x2fa2a8, 0x2fa2ac), 0x16ce10, 0x16ce60, 0x16d570,
0x169190, 0x16db10, the constructors 0x166600, 0x166d30, 0x1692f0, and outside
the unit 0x6be30; the pseudocode of every Save/LoadProperties (keys, order,
Variant types, defaults), every constructor and Create, and the validate
texts; and the vtables 0x30e4a0 and 0x30e188 slot by slot. Findings:
MAActionSound::LoadProperties used the members as the three flags' defaults
where the original uses the constants 1, 1 and 0 (fixed); MAActionBroadcast,
MAActionStatInc and MAActionDropShip do initialise their fields (the record
said they were left unset); MAActionNationWin and MAActionMissionVariableSet
really leave theirs unset, so their constructor rows are deviations. The
tracked-entity change in G02 is confirmed by MAAIBrain::GatherTargets
(0x18c0d0), which looks each entry of +0x9e4 up as a UID.

## Summary

127 rows (covering the 237 ported functions): verified 98, fixed 1,
deviation 25, inferred 0, open 0, openma 3; not ported 4 (editor), not code
1; missing 9.
