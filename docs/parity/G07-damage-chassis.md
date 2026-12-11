# Parity record: G07 (the damage chassis)

## Scope

Unit G07 of the port plan: MAMover, the corporal every unit and projectile
derives from (the AI's accuracy and engagement settings, the defensive
system: shield, Null Signature cloak, Target Jammer, their timing, sounds
and looks, the brain hook); the 'Mech location armour MechArmor (six
locations, the damage rule, the arm limbs); MAPhysicsBody, the game's
physics body every corporal owns (the ground probe through the scene, the
terrain-following move, the zones, the steep-slope slide, the pushes, the
'Mech's animation-driven drive speed) and its probe filter
MAGroundProbeFilter; the damage (0x65) and destroyed (0x66) messages.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/mech/MAMover.h/.cpp` | 218 / 650 | P | MAMover (0x1e4 bytes, 47 slots), MAGameState's UID list helper |
| `src/game/mech/MechArmor.h/.cpp` | 167 / 487 | P | MechArmor (0x7c bytes at MAMech +0x1e4), ArmorLocation's layout |
| `src/game/mech/MAPhysicsBody.h/.cpp` | 152 / 618 | P | MAPhysicsBody (0x2a4 bytes, 8 slots), MAGroundProbeFilter |
| `src/game/mech/MAMessages.h/.cpp` | 87 / 84 | P | MADamageMsg, MADestroyedMsg (0x6c bytes each) |
| `src/game/mech/RegisterG07.cpp`, `G07.regunit` | 15 / 1 | P | MAMover's factory |
| `src/game/mech/G07Pending.h/.cpp` | 134 / 203 | O | the stubs of G07's calls into code not ported yet |
| `tests/game/mech/*` | 905 | O | unit tests (no retail data: the classes' retail users are stand-ins yet) |

Original address ranges: 0xf10d0-0xf10ee, 0x104bb0-0x104cb0,
0x104cd0-0x105756, 0x105aa0-0x105c15, 0x105c30-0x105dee, 0x1067d0-0x108b4f,
0x186ed0-0x18885b, 0x235530-0x235548 (87 functions), and 0x189ed0-0x189f24
(ArmorLocation's constructor and Damage, filed with G11 by the plan and
moved to G07 at review: only MechArmor calls them).

Classes: MAMover (vtables 0x300058, 0x30003c at +0x98, 0x300044 at +0x24,
0x30004c at +0x20, read from the executable: slots 0-46), MAPhysicsBody
(0x2fd518), MAGroundProbeFilter (0x311618), MADamageMsg (0x311628),
MADestroyedMsg (0x311600). MAMover keeps MACorporal's slots 0, 4-6, 8, 12,
13, 15, 19, 21-37, 39 and 40; its slot 2 (MA 0x0017ad30) and slot 10 (MA
0x00126ca0) are /OPT:ICF copies of MACorporal's Validate and OnRemove filed
with units G21 and G19, which it inherits; it introduces slots 42 (the
brain, `return 0` in MAMover), 43 (SetDefense), 44 (SetTurn), 45
(SetThrottle) and 46 (no-op). MAPhysicsBody's slot 3 is MoePhysicsBody's
IsAirborne and slot 6 (MA 0x00187100) a jump to MoePhysicsBody's
ResetKinematicOverrides, both inherited.

Every function was read in the assembly except the trivial ones marked
"decomp" below (field copies, getters, a switch of two strings); the x87
review function (ResolveSteepSlope) and every function that stores a float
were read instruction by instruction, with the stores and the comparison
polarities noted per row. The constants were read from the executable
(0x300700-0x300713, 0x34c540-0x34c577, 0x34da80-0x34da8f, 0x3115f8-0x311637,
0x2e95d0, 0x2e8db8, 0x2e9558, 0x2f6cc0).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MADamageMsg::MADamageMsg` | `0x00188670 MADamageMsg::MADamageMsg` | verified | MoeMsg(sender, receiver) from (receiver, sender); MoeImpactInfo::InitFromBody(null); +0x68 = 0, +0x69 = 1; type 0x65 |
| `MADamageMsg::~MADamageMsg` | `0x001886e0`, `0x00188740` (scalar deleting) | verified | the impact's no-op destructor, MoeMsg's |
| `MADamageMsg::isValid` | `0x00195180 MAMsg::IsValid` (slot 1) | verified | unit G28's; through a pending stub that answers MoeMsg's check, which is all MAMsg::IsValid does |
| `MADamageMsg::post` | `0x00188760 MADamageMsg::Send` | deviation | the copy (marker, type, sender, receiver, magic, the 0x50-byte impact, both flags) comes from the C++ allocator instead of the "Moe\MoeMsg" pool (E01): memory only |
| `MADestroyedMsg::MADestroyedMsg` | `0x00186ed0 MADestroyedMsg::MADestroyedMsg` | verified | +0x18 = 1, the impact empty, type 0x66 |
| `MADestroyedMsg::~MADestroyedMsg` | `0x00186f40`, `0x00186fa0` (scalar deleting) | verified | |
| `MADestroyedMsg::isValid` | `0x00195180 MAMsg::IsValid` | verified | as above |
| `MADestroyedMsg::post` | `0x00186fc0 MADestroyedMsg::Post` | deviation | as Send (the flag and the impact copied) |
| `MADamageMsg::from`, `MADestroyedMsg::from` | — | openma | the message read as its class when its type is 0x65 / 0x66 |
| `ArmorLocation` (member initialisers) | `0x00189ed0` (ArmorLocation::ArmorLocation) | verified | decomp: +0x0 = 1, +0x4 = 1, +0xc = 0, +0x10 = 0, +0x8 = 100. Filed with G11 by the plan's address ranges; only MechArmor's constructor calls it (review: moved to G07 in `segments.py`) |
| `ArmorLocation::damage` | `0x00189ef0 ArmorLocation::Damage` | verified | assembly read: +0x10 set: false, nothing changed; otherwise hp = hp - amount (SUB, 32-bit wrap), masked to 0 when at or below 0 (SETLE/DEC/AND), percent = hp * 100 / max (IMUL, IDIV: `hitPercentOf`), true. Filed with G11 by the plan's address ranges; only MechArmor 0x1051a0 and 0x1052f0 call it (review: moved to G07 in `segments.py`, ported here) |
| `MechArmor::MechArmor` | `0x00104bb0 MechArmor::MechArmor` | verified | decomp: owner; the six locations constructed (MA 0x00189ed0: 1, 1, 100, 0, 0 — the members' initialisers), then the masks 0x800, 0x800, 0x1000, 0x2000, 0x4000, 0x8000 |
| `MechArmor::~MechArmor` | `0x00104c00 MechArmor::~MechArmor` | verified | the locations' no-op destructors |
| `MechArmor::findLocationStateCallback` | `0x00104c20 MechArmor::FindLocationStateCallback` | verified | decomp: an MAModSubObjectState whose flags (+0xe0, unit G25) carry the location's bit is kept in 0x388b24, false stops the walk; locations 0 and 1 share 0x800, 5 tests bit 15 |
| `MechArmor::applyTemplateCB` | `0x00104ca0` | verified | the entity's library (+0x68) applies its template; true |
| `MechArmor::locationFromNodeMask` | `0x00104cd0 MechArmor::LocationFromNodeMask` | verified | the first of 0x800, 0x1000, 0x2000, 0x4000, 0x8000; -1 |
| `MechArmor::isVibrationEnabled` | `0x00104d20 MechArmor::IsVibrationEnabled` | verified | 0x38637d read first; under an MAPlayer whose MAMech rumble byte (0xef5c0) is on and whose local index (0xd2700 of its +0xa8, `MAPlayer::localIndex`, unit G03, called directly) is above 0: 0x384b0d |
| `MechArmor::damageRumble` | `0x00104d70 MechArmor::DamageRumble` | verified | the player's +0xc2 (G03's `isLocal`: a human on this console; G07 had called it the rumble byte); x87/ftol: the amount capped at 300 above 160; strength = float(amount * 0.0033333334f) stored, duration = ftol(strength * 400.0f); Rumble::Start(port, 1, strength, 100 (unused), duration, 0) through the input layer at the game's ms |
| `MechArmor::setMaxHitPoints`, `setHitPoints` | `0x00104e00 SetMaxHP`, `0x00104e30 SetCurHP` | verified | 0..5; the percentage hit points * 100 / maximum in 32-bit integers (SetCurHP computes it twice, the same). OpenMA: a maximum of 0 (a division fault) gives 0, as MAEntity's |
| `MechArmor::maxHitPoints`, `percent`, `hitPoints` | `0x00104e70 GetMaxHP`, `0x00104e90 GetPercent`, `0x00104eb0 GetCurHP` | verified | -1, 0, -1 outside 0..5 |
| `MechArmor::findStateForHitNodeCallback` | `0x00104ed0 MechArmor::FindStateForHitNodeCallback` | verified | decomp: a state modifier with a bit in 0xf800 and a node (slot 29) that is the hit node or one of its ancestors (SceneNode +4) gives its flags to 0x388b20 |
| `MechArmor::locationFromHitNode` | `0x00104f30 MechArmor::LocationFromHitNode` | verified | -1 without mech or node; post-order over the mech; 0 when no bit of 0xf800 |
| `MechArmor::isLocationDestroyed`, `isDestroyed` | `0x00104f80`, `0x00104fb0` | verified | below 1 (-1 outside 0..5); either torso |
| `MechArmor::detachArm` | `0x00104fd0 MechArmor::DetachArm` | verified | the limb template (MAMech +0x970 left, +0x974 right) spawned (scene nodes, no loadouts, not activated), IsKindOf(MACorporal) asked and dropped, templates applied (0x104ca0), MAMech 0xf5f30 prepares it, activated (MAEntity::ActivateCB), described "Left Arm"/"Right Arm" (0x300030/0x300024), attached to the mech at the end, its node (+0xa8) added to the arm's parent node (slot 1). OpenMA: a limb without a node adds nothing |
| `MechArmor::destroyArmLocation` | `0x001050f0 MechArmor::DestroyArmLocation` | verified | false only without mech or mech node; arms (4, 5) with a state: IsKindOf(MAModSubObject) dropped, its node (slot 29), its **parent** marked for deletion, World 0xc8010(mech, node), DetachArm(location == 4, node's parent), the node's DestroyTree (slot 4), `0x00053d30 AnimNode::BindBones` on the mech's node (called directly since E10's review; OpenMA: only when it is an animation node), 0xc6110 on the loadout; the second argument is never read |
| `MechArmor::damageLocationWith` | `0x001051a0` | verified | decomp: a location with hit points takes ArmorLocation::Damage (its answer dropped); left at 0: DestroyArmLocation's answer |
| `MechArmor::setLocationHitPoints` | `0x00105200` | verified | assembly: location 0 needs no state; another must find its state (else false); a location with hit points takes the value and value * 100 / max; at 0 DestroyArmLocation(location, node, state) |
| `MechArmor::damageLocation` | `0x00105290 MechArmor::DamageLocation` | verified | decomp: as 0x105200's search, then 0x1051a0 |
| `MechArmor::applyDamage` | `0x001052f0 MechArmor::ApplyDamage` | verified | x87/ftol: assembly read. The port (0xef5f0) first; nothing at or below 0; the limb {4, 5, 2, 3}[GameRandom::Get()->Next() & 3] is drawn **before** the network checks (mech.md said CRT rand(): it is the game RNG); network: only the host, and a player's mech ignores hits within 0.3f s of the player's +0xe8 (G03's `respawnTime`; `!(t - last < 0.3)`, NaN applies); the front torso takes the damage when its hit points are not 0 (had > 0 remembered); the limb for a mech without a player, or in a network game for a leg draw (> 1); the rumble above 160 without a cap, unless the tag is -1, with the strength stored as a float in the argument slot; network: the damage report (0xc7350: the attacker's vehicle, the mech, front, the limb's hit points or -1, the limb) when the front had hit points, and when that destroyed the front: +0x110 = attacker, the kill report (0xc72b0) unless type 0x16, the destroyed report (0xc7330(mech, 1, 1, 0, attacker, -1)) |
| `MechArmor::damageFromMessage` | `0x00105530` (named MAMover::PreDamageLocations; ECX is the armour) | verified | x87/ftol: the default amount ftol(impact +0x4c); projectile (exactly): splash +0x1f0 or +0x218, attacker +0x258, a player's statistic 0x11 incremented (slot 0, slot 1, slot 0 again: AddStat's body, `player_access::addStat`); MABuildingDestroyed / MACorporalDestroyed (exactly): ftol(rate * frameDt (double)), attacker +0x110; MAEffect (kind): splash +0x190 or +0x220, attacker +0x22c; MAMech (exactly) under an exact MAPlayer: its +0xa8. Single player, the receiver a 'Mech under a player: ftol(GetScale(5, 4) * amount as unsigned (+2^32 when negative)); ApplyDamage(amount, attacker, 1). OpenMA: a null sender (a crash) applies the default |
| `MAMover::MAMover` | `0x00105ca0 MAMover::MAMover` | verified | decomp: flags (& ~0xc) \| 0x13; 100, 0, 0, 20, 10, zeros to +0x1c0, 0.5, 0, (+0x1cc not set), 0, 1.0, 0, 0, 0; MoeEntity flag 0x8 cleared; MoeEntity::SetCollidable(1) (not the slot), the node's bits when there is a node |
| `MAMover::create` | `0x00107040 MAMover::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap: memory only |
| `MAMover::~MAMover` | `0x00105710`, `0x00105dd0` (scalar deleting), `0x00105c90` (the observer's slot 0 thunk) | verified | |
| `MAMover::isValidParent` | `0x00105740 MAMover::IsValidParent` | verified | false without a parent, else MACorporal's |
| `MAMover::update` | `0x00107410 MAMover::Update` | verified | UpdateDefense, then MACorporal::Update |
| `MAMover::activate` | `0x00107470 MAMover::Activate` | verified | x87: assembly read. MACorporal's; the brain (slot 42, asked twice) gets +0x84 = flags & 1; nation not 5 nor 0: the UID tracked by MAGameState (0x107430); an exact MATurret's +0x1a0 = its +0x890; +0x1cc = the node's world radius (+0xe4); with a library, outside the editor and in single player: +0x1ac, +0x1b0, +0x18c = float(GetScale(2/1/0, 4) * value) |
| `MAMover::preActivate` | `0x00106870` (named MAEntityShared_OnRemove_106870; slot 11, Preload) | verified | assembly read: World::Get and its +0x14 getter (dropped); with ShieldUID the template spawned (nodes, loadouts, not activated); an exact MAEffectShield is preloaded (PreActivateTree's answer & 1) and destroyed; otherwise the error "Failed to create destroyed object from template ID %d for precaching" (0x2fcb38) **with the destroyed template's id** (+0xd0, the original's copy) and false; MACorporal's Preload runs either way and ANDs. OpenMA: E15's PreActivateTree drops its answer, so the same walk is made through traversePreOrder (as G04 does) |
| `MAMover::copyFrom` | `0x00105aa0 MAMover::CopyFrom` | deviation | the fourteen settings and bits 0x4, 0x8 always, 0x1, 0x2 without keepIdentity; then MACorporal::CopyFromTemplate. OpenMA: taken from an MAMover only (the original asks IsKindOf, drops the answer and reads the fields), as G22's |
| `MAMover::classInfo` | `0x00105700 MAMover::GetClassInfo` | verified | 0x34c51c |
| `MAMover::preDamage` | `0x00105c30 MAMover::PreDamage` | verified | decomp: an MARubble sender whose +0x230 is above the threshold (+0xdc, unsigned) hurts a mover with hit points: slot 23 (TakeDamage)(+0x230, null); then MACorporal's |
| `MAMover::postDamage` | `0x001070f0 MAMover::PostDamage` | verified | assembly read: the brain (slot 42) first; a projectile sender: +0x1c4 = 0.7f (0x34c54c) and, with a brain, NotifyAttacker(projectile +0x228); PushOffBlocker(sender); the no-op 0x11b30 |
| `MAMover::brain` | `0x00105c20` (slot 42, an ICF "return 0") | verified | MAAIBrain (unit G11) is declared, not defined |
| `MAMover::setDefense` | `0x00107320` (named MAMover::DeactivateDefense; slot 43) | verified | x87: assembly read. Nothing in the editor (0x368630); a local change in a network game is reported (0xc72d0(mover, on)); recharging: "Wpn-TooFast-Defensive" (0x300778); no hit points: nothing; off: recharging, end = float(gameTime + recharge); on: already on is too fast, else PowerUpSound and end = float(gameTime + duration); then type 1 SpawnShield, 2 SetCloak, 4 SetJammer. Name corrected: it switches on as well as off |
| `MAMover::setTurn` | `0x001067d0` (slot 44) | verified | ftol: with a body not steering to an angle and not airborne: SetTurnPercent(ftol(fraction * 100.0f), 0, 0, 1); the second argument unused |
| `MAMover::setThrottle` | `0x00106820` (slot 45) | verified | ftol: SetThrottlePercent(ftol(fraction * 100.0f), 1) under the same conditions |
| `MAMover::slot46` | `0x00011b30` (slot 46) | fixed | no-op; its one argument is the lateral input as a float (MoverController::OnTurn 0x00184ff0 stores it with FSTP; MAMech's 0x000ef160 forwards it): the first port declared an untyped word |
| `MAMover::setEngageRadius` | +0x1a0 written by MAActionAttribute's "Engage Radius" (0x0016e7a0, unit G29) | openma | the field write as a member |
| `MAMover::saveProperties` | `0x00107570 MAMover::SaveProperties` | verified | decomp: BaseAccuracy, AccuracyBonus, AccuracyTimeout, AccuracyRadius, AccuracyOverrideRadius (float), m_bAIEnabled, OverrideEnable (int32 bits), EngageRadius, DisengageRadius, PreferredRange (float), ShieldUID (uint32), DefensiveDuration, DefenseRechargeTime (float), DefenseType (int32), FireTime, FireDelay (float), ShieldUID again; then MACorporal's |
| `MAMover::loadProperties` | `0x00107fe0 MAMover::LoadProperties` | verified | decomp: the same keys in the same order, each with the current value as its default (ShieldUID read twice); then MACorporal's |
| `MAMover::setBaseAccuracy` | `0x00105bd0` | verified | decomp: 100 when above 100, then 0 when below 0 (NaN stays) |
| `MAMover::updateCloak` | `0x00106990 MAMover::UpdateCloak` | verified | x87: assembly read. Only while on (bit 8); speed / max speed (+0x114) > 0.9f or airborne: alpha = float(frameDt * 0.02f + alpha), else float(alpha - frameDt * 0.3f); floor = 0.03f + heat bonus (unrounded); floor > alpha gives the floor, alpha > 0.9f gives 0.9f; the result stored (FST) and, unless < 0.0 or > 1.0 (doubles; NaN passes), mask \| 0x40 and the alpha; the node's slot 15. OpenMA: a mover without a model or body (the resource cache, G27, makes no models yet) skips its looks; the original always has them once activated |
| `MAMover::spawnShield` | `0x00106ac0 MAMover::SpawnShield` | verified | x87: assembly read. On with ShieldUID: spawned (activated), the terrain looked up under the library's root (answer dropped), attached at the end, its body at (x, float(radius * 0.6666667f + y), z) with no rotation, its +0x230 = radius, its flag 0x1000 cleared, bit 8 set. Off: the first MAEffectShield below the mover marked for deletion, bit 8 cleared. OpenMA: a shield not ported yet (a stand-in) has no body or flags to set |
| `MAMover::setJammer` | `0x00106bf0` | verified | decomp: on: the render state set again unchanged, pulse 1, falling; off while on: mask bit 0x80 cleared; bit 8 = on. OpenMA: without a model the node is skipped (as UpdateCloak) |
| `MAMover::updateJammerPulse` | `0x00106cc0 MAMover::UpdateJammerPulse` | verified | x87: assembly read: float(step +- pulse) with step = frameDt * 5.0f; `pulse <= 0.2f` turns up at 0.2f, else `pulse >= 5.0f` turns down at 5.0f (NaN neither); not `< 0.0`: mask \| 0x80 and scale (+0xc) = pulse. OpenMA: without a model nothing happens (as UpdateCloak) |
| `MAMover::playDefensePowerUpSound`, `playDefensePowerDownSound` | `0x00106db0`, `0x00106e00` | verified | decomp: "Wpn-Def-NullSig-PwrUp/PwrDown" (2), "Wpn-Def-TargetJam-PwrUp/PwrDown" (4); power-up clears bit 0x10 only for those types, power-down sets it first for any |
| `MAMover::isDefenseAboutToExpire` | `0x00106e60 MAMover::IsDefenseAboutToExpire` | verified | x87: (end - 1.5f or 1.85f) < gameTime at 53 bits, types 2 and 4 |
| `MAMover::defenseMeter` | `0x00106ec0` | verified | x87: assembly read: types 1, 2, 4: left = float(end - gameTime) with the comparison on the unrounded value; on: left / duration (1 for a zero duration, 0 when time is up); recharging: 1 - left / recharge (0 for a zero recharge); idle 1; type 3: MACorporal 0xe61a0(4); others 0 |
| `MAMover::pushOffBlocker` | `0x00106f90` | verified | x87: assembly read: a blocked body steering to an angle damaged by an exact MACorporal or MABuilding: (float(mz - oz) and float(mx - ox), 0) normalized, SetPush(1, it). OpenMA: a building not ported yet has no body and pushes nothing |
| `MAMover::setCloak` | `0x00107170` | verified | decomp: on: bits (& ~0x410) \| 0xc, mask \| 0x102, alpha 5.0, the lights hidden; off while on: mask & ~2, bits & ~0x1c, the lights shown; bit 8 = on. OpenMA: without a model the node is skipped (as UpdateCloak) |
| `MAMover::updateDefense` | `0x00107270 MAMover::UpdateDefense` | verified | x87: assembly read: duration > 0.0f; recharging and gameTime > end: cleared; on: the warning once (bit 0x10), gameTime > end: slot 43(0, 0) and return; then the cloak's or jammer's update |
| `MAMover::hideLightsWhileCloaked` | `0x00106910` | verified | nodes of type 6 (light) and 9 (effect) get SetVisible(!cloaked, 1); active children recursively |
| `trackEntityUid` | `0x00107430` (MAGameState's push_back) | verified | the UID goes to MAGameState +0x9e4, whose entries are UIDs since unit G29 retyped them (wave 3 merge). Callers: MAMover::Activate and MA 0x001682d0 (unit G29, called directly) |
| `asMover` | — | openma | the entity as an MAMover |
| `registerG07` | `0x00235530 StaticInit_Register_MAMover` | verified | the factory; the class registration is the registry's (slot 162) |
| `MAPhysicsBody::MAPhysicsBody` | `0x001871a0 MAPhysicsBody::MAPhysicsBody` | verified | MoePhysicsBody's, owner, +0x278..+0x2a1 cleared |
| `MAPhysicsBody::~MAPhysicsBody` | `0x001870c0`, `0x000f10d0` (scalar deleting) | verified | |
| `MAPhysicsBody::setOwner` | `0x001870d0 MAPhysicsBody::SetOwner` | verified | |
| `MAPhysicsBody::computeDriveVelocity` | `0x001872d0 MAPhysicsBody::ComputeDriveVelocity` (slot 1) | verified | x87: assembly read: MoePhysicsBody's into a local; an exact MAMech with drive, slide time == 0.0f (NaN not) and target speed != 0 (NaN passes): speed = float(Vector3::Length(drive)), negated (float(* -1.0f)) when (fz*dz + fy*dy) + fx*dx < 0; MAMech::ApplyAnimSpeed(speed, &forward) and the forward vector is the answer. The "anim root speed" of mech.md 3.8 is the drive velocity's length (0x37c20) |
| `MAPhysicsBody::move` | `0x00188150 MAPhysicsBody::Move` (slot 2) | verified | x87: assembly read in full (see the comment at the definition for the structure). Projectiles, flyers (exact) and bodies without gravity keep MoePhysicsBody's move; the slide time is saved and cleared; on a surface above the terrain (`ground > terrain` and `y >= ground`) without push, contact or impassable zone the move stays; the climbing 'Mech (animation 0x15) and the on-ground terrain follow with their exact rounding (the follow's y is float(len * 0.0f) + y); the zone decision (impassable or player zone 8 blocks; a masked zone stops when steering, slides on the ground unless the climbing 'Mech); an AI 'Mech with slot 57 and a brain in mode 2 is never blocked; then ResolveSteepSlope, ApplyPush, or the stop (x, z back, vx = vz = 0 when the velocity's squared length is not 0). OpenMA: an ownerless body keeps the base move (the original has none); a missing parent is no player |
| `MAPhysicsBody::groundHeight` | `0x00187d60 MAPhysicsBody::GetGroundHeight` (slot 4) | verified | x87: assembly read. See the definition: the probe from 1.25 (double) above, reach max(2.5 or \|vy\| when vy <= -2.5 (NaN), (y - ground) + 5.0f), wantDetails, the filter on the stack; hit y + 0.1f; slope contact when normal y < 0.9f, distance < float(\|vy\| * float(frameDt) + 2.0f) and vy <= 0; Stomp, bridge (+0x16d), PushOffMover, PushOffBuilding; resting = !(ground > terrain); the larger of terrain and ground (`terrain > ground`). mech.md 3.7's "only for players" is wrong: movers, power-ups and falling wrecks probe unless resting within 0.5 without contacts |
| `MAPhysicsBody::groundNormal` | `0x001870e0` (slot 5) | verified | MATerrain::GetNormal (unit G17) at the state |
| `MAPhysicsBody::resetKinematicOverrides` | `0x00187100` (slot 6) | verified | a 5-byte jump to MoePhysicsBody's (E16), inherited |
| `MAPhysicsBody::applyCorrectionSpeed` | `0x001876f0` (slot 7) | verified | x87: the dot (fy*vy + fz*vz) + fx*vx; the speed negated when < 0; MAMech::ApplyAnimSpeed |
| `MAPhysicsBody::inImpassableZone` | `0x00187110` | verified | MATerrainInfo zone (0, 0) at x, z |
| `MAPhysicsBody::setSlopeContact`, `setPush` | `0x00187140 MAPhysicsBody::AddSlopeContact`, `0x00187170` | verified | the flag and the direction (+0x294), the other flag cleared |
| `MAPhysicsBody::terrainSlopeNormal` | `0x001873e0 MAPhysicsBody::TerrainSlopeNormal` | verified | x87: assembly read (cdecl): heights (Terrain::GetHeight, unit E13, on the terrain global 0x387d38, which MATerrain makes: pending G17; 0 without it) at x+d, x-d, z+d (each rounded) and z-d (unrounded; GetHeight answers a float, so all four are); s = float(2d), b = float(h1 - h2), e = h3 - h4; (float(e*0 - s*b), float(s*s), float(b*0 - e*s)) normalized |
| `MAPhysicsBody::isOnGround` | `0x00187520 MAPhysicsBody::IsOnGround` | verified | x87: y - MATerrain::GetHeight < 0.05f (0x2e854c) |
| `MAPhysicsBody::computeZoneMask` | `0x00187550` | verified | assembly read: layer 0; a player's layer 8; non-flyer movers layers 1, 4 (not tank +0x8a5, not player), 7 (not player); non-mechs also 6 (not player), 2, 3 (not tank +0x8a5); valid also without terrain info. OpenMA: a missing parent (a crash) is no player |
| `MAPhysicsBody::zoneMask` | `0x001880b0` | verified | |
| `MAPhysicsBody::isZoneAllowed` | `0x001880d0` | verified | decomp: false where mask & zone, or for a tank with +0x8a5 on zone-less ground |
| `MAPhysicsBody::resolveSteepSlope` | `0x00187790 MAPhysicsBody::ResolveSteepSlope` | verified | x87 review (fastlen3, transc), assembly read: Terrain::GetHeightAndNormal (E13, called directly, with a copy of the position) then TerrainSlopeNormal(6.0f) (the first's normal overwritten), or the contact's normal; horizontal = float(SqrtClamped(float(nx² + nz²))); slope = float(Atan2(horizontal, ny) * 57.29578f); \|slope\| > 7.0f or a contact; r = (0, float(c*ny - s*h), float(c*h + s*ny)) with SinCos(pi/2); heading float(Atan2(nx, nz)); q = (float(rz*sh + rx*ch), ry, rz*ch - rx*sh **unrounded in the dot, stored rounded**); dot (qy*vy + qz*vz) + qx*vx <= 0 or a contact; speed float(50 * t), 70 unless `< 70`; q normalized, x and y float(q*k*dt) unrounded in between, z float(float(q*k)*dt); FastLength3(x, 0, z) != 0 as "moved"; ResolveContacts; pos += q; terrain height unless a contact; time = float(dt + time); after a move the contact clears and a zero FastLength3 zeroes the time. ulp-level: FSIN/FCOS/FPATAN through core::math |
| `MAPhysicsBody::applyPush` | `0x00187aa0` | verified | x87: assembly read: x rounded before its sum (float(dx*k*dt)), y unrounded, z float(dz*k) then * dt unrounded; the push cleared always |
| `MAPhysicsBody::pushOffMover` | `0x00187b80 MAPhysicsBody::PushOffMover` | verified | assembly read: a mover hit with distance < 2.0f: unless an MATank with +0x8a5 or a crusher (+0x9c bit 6), push away level (Vec3::Sub, y = 0, normalized); true for any mover within 2. OpenMA: a mover without a body pushes nothing |
| `MAPhysicsBody::pushOffBuilding` | `0x00187c60 MAPhysicsBody::PushOffBuilding` | verified | assembly read: only an exact MAMech steering to an angle, not under an exact MAPlayer; an MABuilding (kind) that is no bridge, distance < 2.0f. OpenMA: an ownerless node (a crash) is no building |
| `MAGroundProbeFilter::accept` | `0x00187210 MAGroundProbeFilter::Accept` | verified | decomp: owner (+0x150) not null nor the prober; not MATerrain, collidable (slot 6), not an exact MACorporal with bit 28, not MAEffectShield, not MABuildingDestroyed, not a crushing mover, not MAPowerUp |

## Not ported

None: the editor's slots of MAMover (MA 0x00105760 DeclareAttributes,
0x00105df0 SetAttribute, 0x00106320 GetAttribute) are the plan's NP:editor
and not in the unit.

## Calls into other units (pending stubs, `src/game/mech/G07Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| the profile bytes 0x38637d/0x384b0d | G03 (the profile blocks are G33's) | MechArmor | false |
| `0x000ef5c0`, `0x000ef5f0`, `0x000eeef0`, `0x000f25f0 MAMech::ApplyAnimSpeed`, `0x000f15d0 MAMech::Stomp`, MAMech +0x970/+0x974/+0x4bc and slot 57 (`0x000f3cd0`), `0x000f5f30` (no unit) | G05 | MechArmor, MAPhysicsBody | true, -1, 0, the vector unchanged, nothing, 0, false |
| `0x000c6110` | G08 | DestroyArmLocation | nothing |
| MAProjectile +0x1f0/+0x218/+0x228/+0x258 (`0x00128ee0`) | G09 | the damage readers | 0, -1 |
| MATurret +0x890, MATank +0x8a5 (`0x001381b0`, `0x001399e0`) | G10 | Activate, the zones, the pushes | 0, false |
| MAAIBrain +0x84/+0x100 (`0x0018a230`), `0x0018ac50 NotifyAttacker` | G11 | MAMover, Move | replaced by unit G11 (the brain's fields and NotifyAttacker) |
| `0x000de590 MATerrain::GetHeight`, `0x000de9d0 GetNormal`, `0x0013b9f0 MATerrainInfo::Get`, `0x0013baa0`, `0x0013ba70`, `0x0013bb00`, TerrainLayer +0x10, the terrain global 0x387d38 (`0x000dea40 MATerrain::Activate`) | G17 | MAPhysicsBody | 0, (0, 1, 0), none (no zones); without the terrain global the heights are 0 and the normal unchanged |
| MABuildingDestroyed +0x194 (`0x00126fd0`), MAEffect +0x190/+0x220/+0x22c (`0x001309f0`), MAEffectShield +0x230 (`0x00130180`), MARubble +0x230 (`0x0012faa0`), MACorporalDestroyed +0x190 (`0x0017aca0`) | G20/G21 | the damage readers, SpawnShield | 0, -1 |
| MAModSubObjectState +0xe0 (`0x0015d530`) | G25 | the armour's callbacks | 0 |
| `0x00195180 MAMsg::IsValid` | G28 | the messages' slot 1 | MoeMsg's check |

Called directly: GameOptions, the player list and MAPlayer's members (G03,
through `PlayerAccess.h`), ChatterBox (G30), Terrain::GetHeight and
GetHeightAndNormal (E13), MACorporal (G04: Update, Activate, Preload, CopyFromTemplate,
Save/LoadProperties, PreDamage, the flags, the body, the last attacker),
MAEntity::TakeDamage and ActivateCB, MAModSubObject::GetNode (G22), the
World (G02: SpawnTemplate, RemoveModifiersUnderNode, ReportError, the net
hook's IsHost, SendDamage, SendKill, SendDestroyed, SendDefense, the scene
manager), MAGameState and MADifficulty::GetScale, GameRandom (G02), E15's
entity tree, library and message queue, E16's MoePhysicsBody, E07/E08's
scene nodes, render state, ray query and SceneQuery, E03's Vector3::Length,
the input layer's Rumble, core's math, Ray and Vec3.

Unit G02's `World::netSendKill` and `netSendDefense` (and the net hook's
slots 10 and 12) took integers where the original passes entities (the
destroyed mech and the attacker's vehicle; the mover); they take
`MoeEntity*` now.

## Stubs of other units replaced by this unit

G04's MAPhysicsBody (constructor, SetOwner, deleting destructor,
IsOnGround), MADamageMsg (constructor, Send, fields) and MADestroyedMsg
(constructor, Post, fields) stubs; G22's MechArmor::GetPercent and
LocationFromHitNode (behind G22's MAMech +0x1e4 stub, so a mech's armour
reads as 0 / -1 until G05); G02's MAMover slot 42 (the brain; its +0x188 is
MAAIBrain's, still a G11 stub) and the armour restore of PlayYouAreIt (MA
0x000c73c0: MechArmor's SetCurHP/GetMaxHP/GetCurHP called directly, the
armour itself and the arm bytes behind G05 stubs). Every corporal now gets
an MAPhysicsBody when it activates (MACorporal::CreatePhysicsBody).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the terrain | heights 0, normal up, no zones: the move's terrain rules and the slope slide act on flat ground | units G17, E13 |
| the arm limbs | no MAModSubObjectState is ported, so no arm location finds its modifier | units G25, G05 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/mech/test_damage_messages.cpp`: the messages' constructors
(type, swapped receiver and sender, magic, flags, empty impact), the posted
copy and its delivery in order with every field, the drop for a receiver
without flag 0x800, the follow-up posted by a handler delivered in the same
DispatchAll. `test_mech_armor.cpp`: the constructor's six locations and
masks, the accessors and their bounds (-1 / 0 / -1), the percentage in
integers, IsLocationDestroyed/IsDestroyed, LocationFromNodeMask, the
location-0 path of 0x105200, ArmorLocation::Damage (the clamp at 0, the
wrap, the lock), ApplyDamage's front-torso damage and its single game-RNG
draw per hit
(none at or below 0) against a reference MT19937, the limb table, and
DamageFromMessage's truncated amount. `test_mover.cpp`: the constructor's
values, the factory, IsValidParent, the properties (keys, defaults, the two
bits), CopyFrom's bits with and without keepIdentity, SetBaseAccuracy (NaN
kept), SetDefense's state machine (on, off and recharging, too fast, no hit
points), UpdateDefense's timing, IsDefenseAboutToExpire's 1.5 / 1.85 s, the
defense meter, the cloak's looks on a node (additive, the fade and its 0.9
ceiling, the floor with a heat bonus above 1 kept off the node, off) and
the jammer's pulse (the fall, the turn at 0.2, the scale on the node). `test_ma_physics_body.cpp`: the constructor, the slope
contact and push flags, IsOnGround's strict 0.05, TerrainSlopeNormal on flat
ground, ApplyPush's rounding and cap, ResolveSteepSlope on flat ground and
on a slope contact (down the slope at the ramped speed), Move on flat ground
and without gravity, GetGroundHeight's resting rule, the probe filter.

## Summary

85 rows (covering the 87 functions of the unit and ArmorLocation's two,
0x189ed0 and 0x189ef0, moved from G11 at review): verified 77, fixed 1,
deviation 4, inferred 0, open 0, openma 3; not ported 0; missing 3.
