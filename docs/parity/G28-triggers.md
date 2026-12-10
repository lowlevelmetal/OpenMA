# Parity record: G28 (the mission triggers)

## Scope

Unit G28 of the port plan: the triggers of the mission scripting
(local/re/maps/ai.md 3.2, objects.md 7, vtables.md 5.2). There is no
interpreter: a level wires MATrigger entities into its tree; each condition
class tests its condition in Update and calls MATrigger::Fire, which runs
its MAAction children (their slot 21) and posts an MATriggerMsg to the
entities that registered with it (MASpawner, MAEvent). The unit also holds
the shared MAMsg::IsValid slot of the game's messages and three statistics
helpers that sit next to MATriggerTimer in the executable.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/mission/triggers/MATrigger.h/.cpp` | 158 / 201 | P | MATrigger (0x90 bytes, 23 slots): Fire, SetEnabled, the targets and their messages, the properties |
| `src/game/mission/triggers/MATriggerPoint.h/.cpp` | 55 / 59 | P | MATriggerPoint (0xa0 bytes) |
| `src/game/mission/triggers/MATriggerTimer.h/.cpp` | 94 / 140 | P | MATriggerTimer (0xa0 bytes) and the HUD's time left (0x0034c3e4) |
| `src/game/mission/triggers/MATriggerStatCompare.h/.cpp` | 81 / 101 | P | MATriggerStatCompare (0xa4 bytes) |
| `src/game/mission/triggers/MATriggerGameTime.h/.cpp` | 60 / 75 | P | MATriggerGameTime (0x94 bytes) |
| `src/game/mission/triggers/MATriggerHeight.h/.cpp` | 90 / 154 | P | MATriggerHeight (0xa0 bytes) |
| `src/game/mission/triggers/MATriggerDestroyed.h/.cpp` | 91 / 172 | P | MATriggerDestroyed (0x9c bytes) |
| `src/game/mission/triggers/MATriggerRadius.h/.cpp` | 149 / 311 | P | MATriggerRadius (0xd0 bytes), AnyOfNationInRadius |
| `src/game/mission/triggers/MATriggerNationRadius.h/.cpp` | 100 / 151 | P | MATriggerNationRadius (0xb4 bytes), CollectMechsInRadius |
| `src/game/mission/triggers/MAMsg.h/.cpp` | 56 / 28 | P | MAMsg::IsValid (the shared slot 1 of the MA messages), MATriggerMsg (0x18 bytes) |
| `src/game/mission/triggers/TriggerHelpers.h/.cpp` | 84 / 67 | M | the helper sphere, the stat names, the alive-'Mech count; OpenMA: the spatial database seam for tests |
| `src/game/mission/triggers/RegisterG28.cpp`, `G28.regunit` | 35 / 1 | P | the nine classes' factories |
| `src/game/mission/triggers/G28Pending.h/.cpp` | 91 / 91 | O | the stubs of G28's calls into code not ported yet |
| `tests/game/mission/*` | 1372 | O | unit tests; `test_retail_triggers.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x102520-0x1025d5, 0x102650-0x1026f8,
0x102800-0x102f43, 0x103070-0x1030fc, 0x16fc10-0x16fcb6, 0x16fe70-0x16ff4e,
0x1700e0-0x170996, 0x170af0-0x170b6e, 0x170cd0-0x171716, 0x171780-0x17182e,
0x1718c0-0x171bf6, 0x171ce0-0x171dbe, 0x171f00-0x172726, 0x172800-0x17288e,
0x1729a0-0x1732c5, 0x173560-0x1736c3, 0x173a10-0x175046, 0x1750f0-0x17519e,
0x175370-0x1757a6, 0x1758e0-0x1759c1, 0x175b50-0x1766c8, 0x195110-0x1951ff,
0x2354d0-0x2354e8, 0x236250-0x236348 (135 functions). The plan's range
0x195290-0x196349 (26 functions) is the decal manager's buffer pool and is
reassigned (below).

Classes (primary vtable, property interface at +0x20, message receiver at
+0x24): MATrigger (0x30f448, 0x30f43c, 0x30f434), MATriggerPoint (0x30f2c8,
..), MATriggerTimer (0x2ff7a8, ..), MATriggerStatCompare (0x30e6d0, ..),
MATriggerNationRadius (0x30e8a8, ..), MATriggerGameTime (0x30ea48, ..),
MATriggerHeight (0x30eb58, ..), MATriggerDestroyed (0x30ed28, ..),
MATriggerRadius (0x30eea0, ..); MATriggerMsg (0x311e1c, 3 slots). Each
class's slots were read from local/re/index/vtables.tsv: MATrigger adds slot
21 (+0x54, told of a change of the enabled state; MATriggerTimer restarts
its clock) and slot 22 (+0x58, FireOnTarget). Slots whose body is a shared
stub the base already has (slots 2 0x0016dee0/0x00070e90, 3 0x001025d0 and
0x001732c0, 7 0x00104630, 9 0x001044c0, 10 0x00124670/0x0017b690, 11
0x001025c0/0x001732b0/0x001433e0, +0x24 slot 0 0x00127bf0/0x00126890/
0x00131b00) are inherited and cited in the headers. The editor slots 16-18
are not declared (not in the unit).

How it was read: every function with REA, the pseudocode for structure and
the assembly for every function that stores a float, compares floats or
where the pseudocode hides an argument or a branch (0x102800, 0x1026c0,
0x1700e0, 0x1712c0, 0x170dc0, 0x170cd0, 0x171780, 0x171ce0, 0x171f00,
0x1729a0, 0x172b70, 0x173640, 0x173a10, 0x173b20, 0x173c80, 0x174780,
0x175b50, 0x175be0, 0x175c10); bytes for the constants (60.0f, -1.0f,
100.0f, 2^32) and the stat name tables 0x0034c3e8 / 0x0034c418 and their
strings. The class ids are the registry's (slots 159, 267-274).

x87: the unit has no `x87_review` entries; the stores were checked in the
assembly all the same (notes on the rows): the timer's start time is the
game clock rounded to a float, the time left and the elapsed time come from
the unrounded clock and duration * 60 at the x87's precision, the HUD time
is rounded when stored; the radius tests store each coordinate difference
as a float before Math::FastLength3 and compare its unrounded result with
the float radius (a tie is inside); IsDestroyed rounds a 'Mech's current hit
points to a float before the division and keeps the other quotients
unrounded; the random reset time is the draw plus the unrounded clock,
rounded when stored; the nation zone's last fire time is the clock rounded
to a float. Comparisons keep the original's polarity, so NaN makes each one
false as the `test ah` idioms do.

Frame rate (port plan 4.11): triggers run in game frames only (the Update
pass) and draw nothing (the helper sphere is the editor's). Nothing here
keeps a drawn state.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAMsg::isValid` | `0x00195180 MAMsg::IsValid` | verified | MoeMsg's IsValid (the magic) as a bool; slot 1 of MADamageMsg, MADestroyedMsg, MAInputMsg, MACameraActiveMsg, MATriggerMsg. OpenMA gives the shared slot a class (MAMsg) that the message classes derive from |
| `MATriggerMsg::MATriggerMsg` | `0x00195110` (named maybe_MATriggerMsg::MATriggerMsg) | verified | (receiver, sender) handed to MoeMsg swapped; type 0x6a through the folded "+8" setter |
| `MATriggerMsg::~MATriggerMsg` | `0x00195190` (scalar deleting), `0x00195170` (the destructor) | verified | MoeMsg's |
| `MATriggerMsg::post` | `0x001951b0` (named maybe_MATriggerMsg::Post) | deviation | a new message takes +0x04..+0x14 and goes to MoeMsgQueue::Post. The C++ allocator instead of the "Moe\MoeMsg" pool (memory only); the original answers true, E15's slot is void |
| `MATrigger::MATrigger` | `0x00175d20 MATrigger::MATrigger` | verified | no targets; not fired, no auto reset, enabled; triggering entity 0; mission variable -1, state 0; +0x35 cleared; flags & ~0x80 |
| `MATrigger::create` | `0x00175ec0 MATrigger::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (memory only). Likewise every Create below |
| `MATrigger::~MATrigger` | `0x00175f70` (scalar deleting), `0x00175d90` (the destructor) | verified | |
| `MATrigger::isValidParent` | `0x00175df0 MATrigger::IsValidParent`; the copies `0x001025d0`, `0x001732c0` | verified | an MAGroup or an MARoot. The original asks MA 0x0006ddb0 (E15, not ported: the class infos walked by name without case); IsKindOf by id answers the same for the registered classes |
| `MATrigger::typeName` | `0x001757a0` (slot 4) | verified | "Trigger (Generic)" |
| `MATrigger::replaceSetMember` | `0x00175be0` (named MAEntityShared_RemapEntityUID) | deviation | the first target, when it is the old UID, becomes the new one; then MoeEntity's. The original's search never advances (it compares the first entry again and again): a list whose first entry is another UID hangs the game. OpenMA leaves the list alone then. Game::ReplaceSetMemberCB calls the slot on level changes |
| `MATrigger::copyFrom` | `0x001758e0 MATrigger::CopyFrom` | deviation | auto reset, fired, enabled, variable, state unless keepIdentity. OpenMA: taken from a trigger only (the original asks IsKindOf, ignores the answer and reads src's fields); the same guard in every CopyFrom below, as E15's and G22's |
| `MATrigger::classInfo` | `0x00175790 MATrigger::GetClassInfo` | verified | |
| `MATrigger::onEnabledChanged` | `0x00011b30` (slot 21, the shared no-op) | verified | |
| `MATrigger::fireOnTarget` | `0x00175b50` (named MAEntityShared_FireOnTarget) | verified | assembly read: the argument is ignored and every target found in the library gets an MATriggerMsg (receiver its +0x24, sender this +0x24), posted then destroyed. Fire calls it once per live target, so n targets get n messages each (kept) |
| `MATrigger::saveProperties` | `0x00175ff0 MATrigger::SaveProperties` | verified | TriggerFired, TriggerAutoReset, TriggerEnabled, MissionVariable, VariableState (int32) |
| `MATrigger::loadProperties` | `0x00176340 MATrigger::LoadProperties` | verified | the same keys, the field as default |
| `MATrigger::isIdle` | `0x00175950 MATrigger::IsIdle` | verified | disabled, or fired |
| `MATrigger::setTriggeringEntityUid` | `0x00175970` (unnamed) | verified | +0x84 (CD1Net for a relayed trigger) |
| `MATrigger::triggeringEntity` | `0x00175980 MATrigger::GetTriggeringEntity` | verified | FindByUID through the UID map; none for 0 |
| `MATrigger::setEnabled` | `0x001759a0 MATrigger::SetEnabled` | verified | slot 21 on a change, then the store |
| `MATrigger::fire` | `0x00175c10 MATrigger::Fire` | verified | assembly read: unless forced, a fired trigger stops; World::Get first; on a network game (GameOptions +0x84, pending G03: false) only the host fires and it relays (World +0x48 slot 14) instead, marked fired unless Auto Reset; a variable in 1..29 (0 < v < 30) whose byte differs from the state stops (the variables pending G27: 1). Then fired unless Auto Reset; dead targets erased (memmove), live ones to slot 22 in order; each child kind of MAAction performs (its slot 21 with the trigger, pending G29), the next sibling read after the call |
| `MATrigger::addTarget` | `0x00175f90` (unnamed) | verified | the UID unless listed (MASpawner::Activate, MAEvent::Activate) |
| `MATrigger::hasMissionVariable`, `missionVariableMatches`, `findEntity`, `heldBySpawner`, `asTrigger` | parts of the functions above and below | openma | helpers. OpenMA: a trigger without a library finds nothing (the original calls FindByUID on the null library) |
| `MATriggerPoint::MATriggerPoint` | `0x00175150` (unnamed; inlined in Create) | deviation | ForceUpToLandHeight on. The original leaves the point (+0x90..+0x98) as the "Moe\MoeEntity" heap gave it (made without the zero-fill flag 0x2); OpenMA starts it at the origin. Only a record without TriggerPoint sees the difference (LoadProperties defaults to the field); MATriggerRadius and MATriggerNationRadius inherit it |
| `MATriggerPoint::create` | `0x00175370 MATriggerPoint::Create` | deviation | allocator, as above |
| `MATriggerPoint::~MATriggerPoint` | `0x00175180` (scalar deleting), `0x00175020` | verified | |
| `MATriggerPoint::typeName` | `0x00175040` (slot 4) | verified | "Trigger Point (Generic)" |
| `MATriggerPoint::copyFrom` | `0x001750f0 MATriggerPoint::CopyFrom` | deviation | point and ForceUpToLandHeight unless keepIdentity; guard as above |
| `MATriggerPoint::classInfo` | `0x00175010` | verified | |
| `MATriggerPoint::saveProperties`, `loadProperties` | `0x00175440`, `0x001755d0` | verified | TriggerPoint (vec3), TriggerForceUpToLandHeight (int32) |
| `MATriggerPoint::setPoint` | `0x00173180` (unnamed) | verified | |
| `MATriggerTimer::MATriggerTimer` | `0x00102650 MATriggerTimer::MATriggerTimer` | verified | not started, start 0, 2.5 minutes, not on the HUD; flags \| 0x8 |
| `MATriggerTimer::create` | `0x00102910 MATriggerTimer::Create` | deviation | allocator |
| `MATriggerTimer::~MATriggerTimer` | `0x001026a0`, `0x00102530` | verified | |
| `MATriggerTimer::typeName` | `0x001025b0` | verified | "Trigger Timer" |
| `MATriggerTimer::update` | `0x00102800 MATriggerTimer::Update` | verified | assembly read; x87: see the scope. Idle: nothing. A variable in 1..29 that differs stops; the first match restarts the clock (+0x9c, +0x94) and ends the frame. On the HUD: time left = duration * 60 - (now - start) replaces 0x0034c3e4 when smaller or when it is -1. Fires when duration * 60 <= now - start (the HUD time -1 first) |
| `MATriggerTimer::activate` | `0x001026c0` (named maybe_MATriggerTimer::Activate) | verified | MoeEntity's Activate; outside the editor (0x368630) and not started: started at the clock rounded to a float. True |
| `MATriggerTimer::copyFrom` | `0x00102550 MATriggerTimer::CopyFrom` | deviation | started, start, duration, HUD unless keepIdentity (not +0x9c); guard as above |
| `MATriggerTimer::classInfo` | `0x00102520` | verified | |
| `MATriggerTimer::onEnabledChanged` | `0x001028f0` (unnamed) | verified | started at the clock, whichever way the state changed; then the base no-op |
| `MATriggerTimer::saveProperties`, `loadProperties` | `0x001029c0`, `0x00102c70` | verified | TriggerStarted (int32), TrgTimerStart, TrgTimerDuration (float), TrgTimerDisplayOnHUD (int32); the floats stored from the x87 return |
| `MATriggerTimer::hudTimeLeft`, `setHudTimeLeft`, `start` | the global 0x0034c3e4 (statically -1.0f); the common part of 0x001026c0 and 0x001028f0 | openma | accessors for MASingleHUDScreen::Update (G32) |
| `MATriggerStatCompare::MATriggerStatCompare` | `0x0016fee0` | verified | no nation statistic, no global statistic (-1), value 0, equal, nation 1; flags \| 0x8 |
| `MATriggerStatCompare::create` | `0x00170170` | deviation | allocator |
| `MATriggerStatCompare::~MATriggerStatCompare` | `0x0016ff30`, `0x0016fc20` | verified | |
| `MATriggerStatCompare::typeName` | `0x0016fcb0` | verified | "Trigger Stat Comparison" |
| `MATriggerStatCompare::update` | `0x001700e0 MATriggerStatCompare::Update` | verified | assembly read: a nation statistic (index >= 0; MANationStats::Get(stat, nation), pending G27) that compares fires; else a global statistic (index >= 0; MAGlobalStats::Get, pending G27) |
| `MATriggerStatCompare::copyFrom` | `0x0016fc40` | deviation | the five fields; guard as above |
| `MATriggerStatCompare::classInfo` | `0x0016fc10` | verified | |
| `MATriggerStatCompare::saveProperties`, `loadProperties` | `0x00170220`, `0x00170550` | verified | m_nStat, m_nGlobalStat, m_nValue, m_nCompare, m_nNation (int32) |
| `MATriggerStatCompare::compare` | `0x0016fe70 MATriggerStatCompare::Compare` | verified | <, ==, >, != for 0..3; false otherwise (the original's this is unused: static) |
| `MATriggerGameTime::MATriggerGameTime` | `0x001717e0` (unnamed; inlined in Create) | verified | 10 percent; flags \| 0x8 |
| `MATriggerGameTime::create` | `0x001718c0` | deviation | allocator |
| `MATriggerGameTime::~MATriggerGameTime` | `0x00171810`, `0x001716b0` | verified | |
| `MATriggerGameTime::typeName` | `0x00171710` | verified | "Trigger GameTime Left (multplayer)" (sic) |
| `MATriggerGameTime::update` | `0x00171780 MATriggerGameTime::Update` | verified | assembly read: World +0x48 slot 16 (the limit) non-zero; slot 15 (the time left) * 100 (32-bit IMUL) / the limit read again (IDIV) < the percentage fires. OpenMA: INT32_MIN / -1, an x86 fault, wraps |
| `MATriggerGameTime::copyFrom` | `0x001716d0` | deviation | the percentage; guard as above |
| `MATriggerGameTime::classInfo` | `0x001716a0` | verified | |
| `MATriggerGameTime::saveProperties`, `loadProperties` | `0x001719a0`, `0x00171a80` | verified | m_nPercentLeft (int32) |
| `MATriggerHeight::MATriggerHeight` | `0x00171d50` | verified | combine 1, no set, height 0, below; flags \| 0x8 |
| `MATriggerHeight::create` | `0x00172070` | deviation | allocator |
| `MATriggerHeight::~MATriggerHeight` | `0x00171da0`, `0x00171b70` | verified | |
| `MATriggerHeight::validate` | `0x00172ee0` (named MAEntityShared_PostLoad; shared with Destroyed) | verified | MoeEntity's ResolveTemplate (0x00070e90); a set UID not found: "Destroyed set does not exist" (the text for both classes) |
| `MATriggerHeight::typeName` | `0x00171bf0` | verified | "Trigger Height" |
| `MATriggerHeight::update` | `0x00171f00 MATriggerHeight::Update` | deviation | assembly read: references (children exactly MoeEntityReference), then the set's members; the spawner test is on the member's PARENT (the pseudocode hides it); one passing counts and, combining any (1), becomes the triggering entity and fires; one failing ends the frame combining all (2); an empty set counts as passed; combining all with a pass, the set's UID is the triggering entity. OpenMA: an entity that is no MoeEntitySet is passed over (the original asks, ignores the answer and reads its +0x74/+0x78 as members) |
| `MATriggerHeight::replaceSetMember` | `0x00172800` (named MAEntityShared_RemapEntityUID; shared with Destroyed) | verified | the set UID, then MATrigger's |
| `MATriggerHeight::copyFrom` | `0x00171b90` | deviation | combine, set, height, below; guard as above |
| `MATriggerHeight::classInfo` | `0x00171b60` | verified | |
| `MATriggerHeight::saveProperties` | `0x00172120 MATriggerHeight::SaveProperties` | verified | CombineMethod (int32), HeightSet (uint32), TriggerHeight (float), BelowHeight (bool) |
| `MATriggerHeight::loadProperties` | `0x001723c0 MATriggerHeight::LoadProperties` | verified | the set is read from "DestroySet", not the "HeightSet" Save writes (kept); BelowHeight through Variant::AsBool |
| `MATriggerHeight::passes` | `0x00171ce0` (unnamed) | verified | assembly read: a corporal whose y < height (below) or y > height; NaN false |
| `MATriggerDestroyed::MATriggerDestroyed` | `0x00172830` (unnamed; inlined in Create) | verified | combine 1, no set, level 0; flags \| 0x8 |
| `MATriggerDestroyed::create` | `0x00172a80` | deviation | allocator |
| `MATriggerDestroyed::~MATriggerDestroyed` | `0x00172870`, `0x001726a0` | verified | |
| `MATriggerDestroyed::validate` | `0x00172ee0` (shared with Height) | verified | as Height's |
| `MATriggerDestroyed::typeName` | `0x00172720` | verified | "Trigger Destroyed" |
| `MATriggerDestroyed::update` | `0x00172b70 MATriggerDestroyed::Update` | verified | assembly read: as Height's, without a triggering entity; an entity that is no set: its slot 4 asked and dropped, the frame ends; an empty set counts and fires at once combining any |
| `MATriggerDestroyed::replaceSetMember` | `0x00172800` (shared with Height) | verified | |
| `MATriggerDestroyed::copyFrom` | `0x001726c0` | deviation | combine, set, level; guard as above |
| `MATriggerDestroyed::classInfo` | `0x00172690` | verified | |
| `MATriggerDestroyed::saveProperties`, `loadProperties` | `0x00172cd0`, `0x00172f50` | verified | CombineMethod (int32), DestroySet, DamageLevel (uint32) |
| `MATriggerDestroyed::isDestroyed` | `0x001729a0` (named maybe_MATriggerDestroyed::IsDestroyed) | verified | assembly read; x87: see the scope. None: destroyed. An MAEntity without flag 0x100: health = hit points / maximum, a 'Mech's (exactly MAMech) armour current / maximum of location 0 (pending G05, G07) or 0 without armour; destroyed when health * 100 <= level (int read, 2^32 added when negative) |
| `MATriggerRadius::MATriggerRadius` | `0x00173590 MATriggerRadius::MATriggerRadius` | verified | radius 50, combine 1, state 0, check 1, state change only, not inverse, no set, nation -1, no random reset, no radius entity; flags \| 0x8 |
| `MATriggerRadius::create` | `0x00173a70` | deviation | allocator |
| `MATriggerRadius::~MATriggerRadius` | `0x00173620`, `0x001731b0` | verified | |
| `MATriggerRadius::validate` | `0x00174780` (named maybe_MATriggerRadius::PostLoad) | verified | assembly read: the error "Radius set does not exist" is given when the set IS found (the test is inverted against Destroyed's; kept: nothing at run time calls slot 2) |
| `MATriggerRadius::typeName` | `0x001732a0` | verified | "Trigger Radius" |
| `MATriggerRadius::update` | `0x00173c80 MATriggerRadius::Update` | deviation | assembly read: see the comment at the port. FastLength3 of the float differences <= radius is inside (1), else outside (2); combining any with check inside and a nation: AnyOfNationInRadius (the frame ends either way); references then set members (no corporal or not found: passed over; held by a spawner: passed over); the set path does not fire while the state already matches; a mismatch combining all clears the state; the state is cleared at the end (also after a combine-all fire). OpenMA: the radius entity's body is read only for a corporal with a body (the original reads the physics body of whatever it found, unchecked) |
| `MATriggerRadius::activate` | `0x00173640` (named maybe_MATriggerRadius::Activate) | verified | assembly read: MoeEntity's Activate; a radius entity not found or no corporal is dropped; otherwise the point is the body's position (+0x48), else the physics info's (+0xa4) when there is one. True |
| `MATriggerRadius::replaceSetMember` | `0x00173560 MATriggerRadius::RemapEntityUID` | verified | the set UID, then MATrigger's |
| `MATriggerRadius::copyFrom` | `0x001731d0 MATriggerRadius::CopyFrom` | deviation | every field but the reset time; guard as above |
| `MATriggerRadius::drawHelper` | `0x00170cd0` (slot 19) | verified | drawTriggerSphere |
| `MATriggerRadius::classInfo` | `0x001731a0` | verified | |
| `MATriggerRadius::saveProperties`, `loadProperties` | `0x00174000`, `0x001747f0` | verified | the twelve keys in the original's order (EncounterRadius .. RadiusEntity); StateChangeOnly and NationInverse are kept but nothing reads them |
| `MATriggerRadius::fireOnStateChange` | `0x00173a10` (named maybe_MATriggerRadius::FireAndScheduleReset) | verified | assembly read: only when the state is not the check; the state becomes it, Fire; with a random reset, reset time = (float)(GameRandom RandFloatRange(min, max) + clock) |
| `MATriggerRadius::anyOfNationInRadius` | `0x00173b20` (named maybe_MATriggerPoint::AnyOfNationInRadius) | verified | assembly read: the World's spatial database's sphere query (slot 5); the first node whose owner (+0x150) is a corporal of the nation (inverse: of another) is remembered in 0x3891ec; no distance test of its own |
| `MATriggerRadius::lastNationHit`, `stateOf` | the global 0x003891ec; part of 0x00173c80 | openma | accessor and helper |
| `MATriggerNationRadius::MATriggerNationRadius` | `0x00170af0` | verified | MATriggerPoint's; radius 50, nation -1, exclusive, 2 s, last fire 0; flags \| 0x8 |
| `MATriggerNationRadius::create` | `0x00170d10` | deviation | allocator |
| `MATriggerNationRadius::~MATriggerNationRadius` | `0x00170b50`, `0x001708d0` | verified | |
| `MATriggerNationRadius::typeName` | `0x00170990` | verified | "Trigger Nation Radius" |
| `MATriggerNationRadius::update` | `0x001712c0 MATriggerNationRadius::Update` | verified | assembly read: with 'Mechs found, Auto Reset holds it unless now - last > the constant fire time (NaN holds); last = (float)now, the first 'Mech the triggering entity, Fire |
| `MATriggerNationRadius::activate` | `0x001708f0` (named maybe_MATriggerNationRadius::Activate) | verified | MoeEntity's Activate; last fire time 0 |
| `MATriggerNationRadius::copyFrom` | `0x00170910` | deviation | radius, nation, constant fire time, exclusive; guard as above |
| `MATriggerNationRadius::drawHelper` | `0x00170cd0` (slot 19) | verified | drawTriggerSphere |
| `MATriggerNationRadius::classInfo` | `0x001708c0` | verified | |
| `MATriggerNationRadius::saveProperties`, `loadProperties` | `0x00171010`, `0x001713b0` | verified | m_fRadius (float), m_nNation (int32), m_fConstantFireTime (float), m_bExclusive (int32) |
| `MATriggerNationRadius::collectMechsInRadius` | `0x00170dc0` (unnamed) | verified | assembly read: out cleared; the sphere query; owners kind of MAMech within FastLength3 <= radius; not exclusive: the nation's (all when negative); exclusive: one nation (the first decides; a second empties the list and stops), the asked nation consulted only after a 'Mech of nation < -1 (as the original) |
| `drawTriggerSphere` | `0x00170cd0` (unnamed) | verified | RenderHelper::Get (pending G01), then the 20-segment sphere in the colour ff 00 00 40 (pending E06, MA 0x0004aea0) |
| `globalStatName`, `nationStatName` | `0x00103070`, `0x00103080` (unnamed) | deviation | the tables 0x0034c3e8 (11 names) and 0x0034c418 (25 names, the original's spellings). OpenMA: an index outside a table answers "" (the original reads past it) |
| `countAlivePlayerMechs` | `0x00103090` (unnamed) | verified | the players (pending G03) whose vehicle is kind of MAMech with +0x8ec set (pending G05); MAGlobalStats::Get answers it for "Alive" and players minus it for "Dead" |
| `triggerSpatialDatabase`, `setTriggerSpatialDatabaseForTests` | World::Get (MA 0x000cb000) and its +0x18 getter (MA 0x00070b30) | openma | the database the radius triggers query; a test may put its own in the World's place |
| `registerG28` | `0x002354d0 StaticInit_Register_MATriggerTimer`, `0x00236250`-`0x00236330` (the other eight) | verified | the factories; the class registrations are the registry's (slots 159, 267-274) |

Folded into the rows above (no OpenMA function of their own): MA
0x001025c0 and 0x001732b0 (slot 11, true: MoeEntity's PreActivate),
0x001025d0 and 0x001732c0 (MATrigger::IsValidParent's copies), 0x00170970
(slot 2 of MATriggerNationRadius and MAModSubObject: the wrapper of
MoeEntity's ResolveTemplate, inherited).

## Reassigned

| MA | What | Owner |
| --- | --- | --- |
| `0x00195290`-`0x00196160` (26 functions: 0x195290, 0x195330, 0x1953c0, 0x195410, 0x195490, 0x1954d0, 0x195580, 0x195590, 0x1955e0, 0x195690, 0x195790, 0x1957e0, 0x195860, 0x1958c0, 0x1958f0, 0x195950, 0x195980, 0x1959e0, 0x195a10, 0x195ae0, 0x195b50, 0x195da0, 0x195ecd, 0x195f00, 0x1960c0, 0x196160) | the decal manager's vertex and index buffer pool (deques of buffers keyed by vertex and index counts, made through the renderer) and the decal quad builder; their callers are DecalMgr::DecalMgr/~DecalMgr (0x182620, 0x182520), ConformingTerrainDecal::Update (0x196810), TerrainDecal::BuildMesh (0x1971d0), SurfaceDecal (0x196140, 0x196430) | unit G09 (projectiles and decals). The plan put them in G28 by address next to MATriggerMsg; the segment rule in local/work/scripts/port/segments.py should move them |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the actions | Fire performs the MAAction children through a stub: no action runs until G29 lands | unit G29 |
| the mission variables, the statistics | every variable reads 1 and every statistic 0 | unit G27 |
| the network game | Fire never relays (GameOptions +0x84) | unit G03 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/mission/test_triggers.cpp`: the constructors' defaults and the
type names of every class; IsIdle and SetEnabled; the properties of every
class (Height's load from "DestroySet", its Bool key); Fire's gates (fired,
Auto Reset, the mission variable in 1..29, forced), its messages (n targets
get n each, dead targets erased) and its children (a stand-in action does
nothing); the triggering entity; ReplaceSetMember (first entry only, no
hang); CopyFrom; IsValidParent; MATriggerMsg and its Post. The timer: the
start at Activate, firing exactly at duration * 60, the restart on a change
of the enabled state, the smallest HUD time and its clearing, the variable
start. StatCompare's Compare and Update; GameTime against a fake net hook
(9 % fires, 10 % does not). Height's test (strict, both ways), any/all over
references and a set (an empty set passes). IsDestroyed (none, flag 0x100,
the level as unsigned, the tie) and Destroyed's any/all with a removed
entity. Radius: FastLength3 instead of the true length ((3, 4, 0) is inside
4.95; (0, 0, 10.5) is inside 10), the change-of-state rule with Auto Reset,
the out check, combine all over a set, the random reset, the inverted
validation, Activate following the radius entity, the nation compare over a
spatial database. NationRadius: the collector (nation, exclusive, the
radius) and the constant fire time. The stat names and the factories.
`test_retail_triggers.cpp` (gated): Mission01's 56 triggers (20 timers, 21
radius, 15 destroyed) load as their classes with their records' fields, and
ten minutes of game time run through Game::Update/PostUpdate with every
timer that fired having run its duration.

## Summary

113 rows (covering the 135 ported functions): verified 85, fixed 0,
deviation 24, inferred 0, open 0, openma 4; reassigned 26 (G09); missing 4.
