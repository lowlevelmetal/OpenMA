# Parity record: G05 (MAMech)

## Scope

Unit G05 of the port plan: MAMech, the player's and the AI's 'Mech: the
location armour it owns (MechArmor, unit G07), the attributes and their
properties, the skins (skins.ini), the frame (MAMech::Update in the order
of gameobj.md 6.1), the jump jets and the air control, the throttle and the
body turn, the torso that turns on its own physics body and its aim, heat,
the terrain zones (water and lava), the animation-driven ground speed and
the 26-entry animation table, the falls and the getting up, the hit
reactions, the footfalls with their footprints, effects, rumble and sounds,
the stomp, the building check, the sun-shadow dimming, the hit box that
follows the torso, and the embedded AI brain's hooks (MAMechAIBrain at
+0x5a0, unit G11).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/mech/MAMech.h` | 581 | P | MAMech (0xa18 bytes, 59 slots), the animation table's record, the type and animation indices |
| `src/game/mech/MAMech.cpp` | 935 | P | the table, lifetime, Validate, Preload, Activate, CopyFromTemplate, the dispatching slots, the messages and damage, the skins, the helpers |
| `src/game/mech/MAMechMotion.cpp` | 771 | P | Update, the jets and the air control, throttle and turns, the torso, heat, the terrain zones, the jump's reach, the stomp, the building check, the model sync, the sun shadow |
| `src/game/mech/MAMechAnim.cpp` | 851 | P | the animation choice and rates, the ankles, the falls and the getup, the hit reactions, the footfalls and their effects |
| `src/game/mech/MAMechProperties.cpp` | 182 | P | Save/LoadProperties |
| `src/game/mech/RegisterG05.cpp`, `G05.regunit` | 14 / 1 | P | MAMech's factory |
| `src/game/mech/G05Pending.h/.cpp` | 112 / 142 | O | the stubs of G05's calls into code not ported yet |
| `tests/game/mech/test_mech.cpp`, `test_retail_mech.cpp` | 341 / 152 | O | unit and retail tests |

Original address ranges: 0xeec30-0xf10c3, 0xf1110-0xf1745,
0xf2000-0xf5520, 0xf63f0-0xfba08, 0x235420-0x235438 (104 functions), and
two MAMech functions the plan's index classifies as STLport and files in no
unit: 0xf5f30 (the limb's skin) and 0xf6150 (slot 11, Preload).

Class: MAMech (vtables 0x2fda50, 0x2fda38 at +0x98, 0x2fda40 at +0x24,
0x2fda48 at +0x20, read from the executable: slots 0-58). It keeps slots 0,
5, 6, 8, 12, 13, 15, 19, 22-29, 31-33, 37, 39, 40 and 44 of MACorporal and
MAMover; slot 3 is MA 0x00137910, an /OPT:ICF copy of MACorporal's
IsValidParent filed with unit G10 (inherited). It introduces slots 47-58
(the jets' recharge, the projectile hit, the throttle on the ground, the
jump throttle, the two air inputs, the body turn, the torso aim, the jets,
the air inputs cleared, thrusting, jumping).

Every function that stores or compares a float was read in the listing
(REA `procedure_assembly`); MAMech::Activate (0xf4f10) has no Ghidra
function and was read in the listing carved with `tools/re/carve.py` (a
copy with a 0x10 section alignment, so that the listing has no padding) and
REA `inspect_with_objdump`. The pseudocode export served for the integer-
and pointer-only functions and the 2 x 10 KB of property keys (read in
order and cross-checked against each other). The constants were read from
the executable (0x34bf28-0x34c337 the animation table, 0x34c338-0x34c36b,
0x34c568-0x34c56f, 0x2fd040-0x2fd047, 0x2fd480, 0x2fd4d0-0x2fd517,
0x2fda10-0x2fda17, 0x2fdb40-0x2fdbbf, 0x2e9aa8, 0x2e83ac, 0x2fc344).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mechAnimTable` | `0x0034bf28` (data) | verified | 26 records of 40 bytes: name, key, min and max percent, natural percent, leg set, direction, three links; the last entry's key is "AnimGetup" again |
| `MAMech::MAMech` | `0x000f3cd0 MAMech::MAMech` | verified | listing read: every field as declared (offsets in the header); MoePath at +0x1ec, the torso body at +0x23c (rotation accel 1000, speed 60, linear step frozen +0x266), the brain at +0x5a0 (MA 0x00189220, pending G11), MADestroyedMsg(0, 0) at +0x8f4, the 26 natural speeds 1.0, the box's vtable at +0x9d8, collision type 2, MoeEntity flag 0x8, the armour last. Not set: +0x4f4, +0x4f8, +0x584, +0x8a8, +0x8c0, +0x8f0, +0x97c-+0x983 (Activate sets some) |
| `MAMech::create` | `0x000f43b0 MAMech::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap: memory only |
| `MAMech::~MAMech` | `0x000f6a00`, `0x000f6b40` (scalar deleting), `0x000f41d0` (the observer's thunk) | verified | the armour, the skin choices (editor), the strings, the kept message, the brain (MA 0x001891b0, pending), the torso body, the path; MAMover's |
| `MAMech::classInfo`, `typeName` | `0x000eec30`, `0x000eecb0` | verified | 0x34c33c; "Mech" (0x2fd480) |
| `MAMech::validate` | `0x000f5420 MAMech::Validate` | verified | MACorporal's (the ICF copy 0x17ad30); the post-fall effect, the hit effect, the right arm, the left arm must be templates, with the original's four messages |
| `MAMech::onRemove` | `0x000eec70` (named MAMech::Deactivate) | verified | each cooling steam marked stopped and destroyed (the node's slot 4); MACorporal's OnRemove. OpenMA: the pointers cleared (the original keeps them) |
| `MAMech::preActivate` | `0x000f6150` (named maybe_MAMech__OnRemove; slot 11; filed as STLport and in no unit, ported here) | verified | decomp: the network skin and LoadSkinIni as Activate; each limb spawned (nodes, no loadouts), re-skinned (0xf5f30), preloaded and destroyed (the first limb's answer replaces, the rest AND); the hit effect and the post-fall effect as MAEffects (nodes and loadouts); the footprint's material (Renderer slot 14); the cooling steam and the leaf scatter preloaded; in a network game, once per process (0x387ec4), the type-22 mech spawned activated; MAMover's last |
| `MAMech::forgetSpecialMechPreload` | (none) | openma | the soft relaunch (G01's teardown): the byte 0x00387ec4 (PreActivate preloads the type-22 mech once per process in a multiplayer game) cleared as a new process finds it. |
| `MAMech::activate` | `0x000f4f10 MAMech::Activate` (no Ghidra function; listing carved) | verified | see the comment at the definition; listing: MAMover's and the brain's slot 5 first; +0x554 the body's gravity y, the hit weights 1.0, the fall direction 2; outside the editor with node and model: the torso steers to an angle, the torso node, "lankle"/"rankle" (node slot 21), the base rotation limits, the ankles' bones, each ankle's rest height float(y - body y) and its cooling steam started at rate 0; the 26 handles by name; the level's MADirectionalLight (library root post-order, MA 0x000eec40); the jets full; +0x568/+0x56c from 0xf1110; the body's ground height (slot 4) stored; flag 0x8000000 for an executing player's mech; MaxFireSpeed strictly between 0 and 40 becomes 40 (NaN stays); a remote player's mech flag 0x20000; the footprint's material; heat and AIWeaponChange by the difficulty's rows 6 and 3 in single player; the hit box from the model (0xf2000) |
| `MAMech::copyFrom` | `0x000f63f0 MAMech::CopyFromTemplate` | deviation | decomp: the settings (+0x590, the effective heat maximum, too; AIWeaponChange and the AI's jump-jet values), the armour location by location (maximum then hit points), the skin only without keepIdentity, the 26 natural speeds, the base turn rate from the template's body (+0x120) or its physics info (+0x18); MAMover's. OpenMA: from an MAMech only (the original asks, drops the answer and reads it as one) |
| `MAMech::setThrottle`, `slot46` | `0x000ef140`, `0x000ef160` (slots 45, 46) | verified | not thrusting: slots 49 / 51; thrusting: slots 50 / 52 |
| `MAMech::setJumpRecharge` | `0x000ef4c0` (slot 47) | verified | on: recharge, fuel = duration; off: no recharge, fuel 0 |
| `MAMech::clearAirLateral`, `setAirLateral`, `clearAirInputs` | `0x000ef180`, `0x000ef190`, `0x000ef1a0` (slots 51, 52, 56) | verified | +0x548 (and +0x54c) |
| `MAMech::isThrusting`, `isJumping`, `brain` | `0x000f41b0`, `0x000f41c0`, `0x000f41a0` (slots 57, 58, 42) | verified | +0x506, +0x505, +0x5a0 (null while MAMechAIBrain is pending) |
| `MAMech::freezeSteer`, `toggleSteer` | `0x000eefb0`, `0x000eef90` (slots 34, 35) | verified | the brain's +0x84 (pending G11): cleared after MACorporal's freeze; the steer bit read before MACorporal's toggle |
| `MAMech::getTargetPoint` | `0x000ef440` (slot 36) | verified | listing: no node, false; the target node's or the torso node's world position; else the node's, y float(y + 6.0f) |
| `MAMech::setDefense` | `0x000ef4f0` (named maybe_MAMech__ActivateSpecial; slot 43) | verified | type 22: TakeDamage(hit points, null) and 0xc7330(mech, 1, 1, 0, -1, -1); else MAMover's |
| `MAMech::handleMessage` | `0x000f2a60 MAMech::HandleMessage` | verified | type 0x66: OnDestroyedMsg; else MACorporal's |
| `MAMech::preDamage` | `0x000f2c90 MAMech::PreDamage` | verified | unless indestructible: MechArmor::DamageFromMessage, UpdateLegDamageSpeed |
| `MAMech::postDamage` | `0x000f2a90 MAMech::PostDamage` | verified | decomp: no sender: ApplyImpact(impact, 0); a projectile: slot 48; a power-up under a player's mech: picked up (G21, pending) and, in a network game, only by the host through the net hook's slot 9 (its +0x1b8 clear); a tree group: +0x984 set and nothing else (no MAMover::PostDamage); a building (exactly): BodyCheckBuilding then ApplyImpact(impact, 1); a toppling or crushable corporal under a mech other than type 22: a destroyed message to it with the impact unless its +0x81, dying or toppling, and nothing else; anything else ApplyImpact(impact, 1); then MAMover's. The impact is the message's own (BodyCheckBuilding writes it, as the original does) |
| `MAMech::onDestroyedMsg` | `0x000f2940 MAMech::OnDestroyedMsg` | verified | decomp: hit points 0; the message kept (MADestroyedMsg's copy, MA 0x000f0730) with this mech as its sender (the folded setter 0x71670); the fall direction from the impact's velocity, StartFall(true); the post-fall effect (slot 29) at the torso's world position, or the node's local position without a torso, with the body's angles, attached, unless type 21 or 22 |
| `MAMech::updateLegDamageSpeed` | `0x000f0960 MAMech::UpdateLegDamageSpeed` | verified | a destroyed torso: hit points 0, the percentage twice; else the first lost leg sets both gimp flags from locations 2 and 3 and the speed cap float(cap * 0.75) |
| `MAMech::setRunning`, `running` | `0x000eecd0`, `0x000eecc0` | verified | the previous flag kept at +0x1e8 |
| `MAMech::resourceInUse`, `setResourceInUse` | `0x000ef020`, `0x000ef030 MAMech::SetResourceZoneFlag` | verified | the bytes +0x4c0 + type |
| `MAMech::setControlInputs` | `0x000ef110` | verified | +0x558 jump, +0x560 forward, +0x55c lateral (called by the brain and the network, units G11/G41) |
| `MAMech::playerRumbleOn`, `playerPort`, `playerIndex` | `0x000ef5c0`, `0x000ef5f0`, `0x000ef620` | verified | an exact MAPlayer parent's +0xc2 / port; a kind-of MAPlayer parent with flag 0x800's index; true / -1 / -1 otherwise |
| `MAMech::findSpecialMechTemplateCB`, `specialMechTemplate` | `0x000ef660`, `0x000ef690` | verified | listing: post-order from the World's global library's root (World +0x4, its +0x8): the first exact MAMech of type 22 gives its template id |
| `MAMech::findVolumeNode` | `0x000ef6c0` | verified | decomp: a node with bounds and its own volume and not volume-less, else its children (all, mode 2) in order |
| `MAMech::findHitBox` | `0x000f2000` (named maybe_MAMech__FindModelVariant) | verified | decomp: that node marked dirty; a compound volume whose part 0 is a box |
| `MAMech::updateHitBox` | `0x000f2fe0` | verified | listing: the box at activation (+0x9d8) through the torso node's local transform becomes the volume's local box (MA 0x000ef540, the box's copy). OpenMA: nothing without a torso node (the original reads it) |
| `MAMech::findTorsoNode`, `findTorsoNodeCallback` | `0x000eef70`, `0x000eef30 MAMech::FindTorsoNodeCallback` | verified | the modifier tree post-order: an MAModSubObjectState (unit G25) with bit 0 of its +0xe0 gives its node (slot 29); the walk goes on |
| `MAMech::torsoTwist` | `0x000f09f0 MAMech::GetTorsoTwist` | verified | the torso body's heading, 0 without a torso |
| `MAMech::isVibrationEnabled` | `0x000f0a10 MAMech::IsVibrationEnabled` | verified | the first profile's byte read first; an exact remote MAPlayer: off; a local player above the first: the second profile's |
| `MAMech::hasMoveInput` | `0x000f0b40` | verified | fastlen3: Math::FastLength3 != 0 (MechController calls it) |
| `MAMech::gimpAnimation` | `0x000eee80` | verified | left leg: stand/back 10, turn 19, else 11; right leg: 14, 20, 15 |
| `MAMech::animationIndex` | `0x000eeef0 MAMech::GetAnimationIndex` | verified | the primary animation among the 26 handles, 0 |
| `MAMech::setMultiplayerSkin` | `0x000f4eb0 MAMech::GetMultiplayerSkinName` | verified | listing: index + 1 below 10 "MP0%d", else "MP%d", into +0x9ac |
| `MAMech::loadSkinIni` | `0x000f4b90 MAMech::LoadSkinIni` | verified | listing: the model's directory (Path::Split) + "skins.ini"; in [skins] the first `skin` line whose name is the skin (_stricmp): the path is directory + the node's name + the suffix + its extension when it exists (model path, +0x9b8 the suffix, +0x9c4 the part); any other outcome: [global]'s default after the directory. The file read through the World's file manager (IniFile::Load) |
| `MAMech::applySkinToLimb` | `0x000f5f30` (named maybe__STL__template_fn_f5f30; in no unit, ported here) | verified | decomp: in the limb's model path the last "\part\" becomes "\part" + suffix + "\" (the search resumes at each match's closing '\') |
| `MAMech::update` | `0x000f3990 MAMech::Update` | verified | gameobj.md 6.1's order: up: the brain (slot 6) and the pending weapon-group notice, else the notice pending; jets, terrain zone, heat, resource zone; the torso's aim and step; MAMover::Update; the animation state; the getup; the death wait (a local player's pad rumble stopped; on expiry single player respawns the player, a network host sends 0xc7330 with a team spawn point and the vehicle template, the type-22 template without respawn); the post-fall destruction (no destroyed template: flag 4 off, the brain off, the weapon classes' effects off; the free velocity stopped but a fall; the kept destroyed message to MACorporal's handler; a player's death wait 5 s by default); the sun shadow (0x34c338 = 1); the foot effects run out; the hit box. OpenMA: without a body only MAMover's update runs |
| `MAMech::updateJumpJets` | `0x000f3490 MAMech::UpdateJumpJets` | verified | listing: the recharge byte before the airborne test; fuel float(fuel - dt) with the unrounded test < 0, or float(dt * rate + fuel) capped when the unrounded sum is above the duration; gravity (0, +0x554, 0); while thrusting vy = float(input * force * float(dt) + free y), capped at 30 unless the unrounded sum is below its float (the listing's first compare); the limiter above 1 m on the rounded height; the air control; > 5 m above the ground marks the jump; the landing (rumble 2, 0.5, 300 ms for a local player with vibration), the free velocity cleared, the drive on; the three inputs cleared |
| `MAMech::computeAirControl` | `0x000f0a80 MAMech::ComputeAirControl` | verified | x87 review (transc), listing read: lat and fwd = float(max * zone * input) each; heading + torso heading (unrounded) * deg-to-rad rounded as the argument; SinCos (both rounded); x = float(fwd*s + c*lat), z = float(fwd*c - s*lat), y 0. ulp-level: FSINCOS through core::math |
| `MAMech::setJumpJets` | `0x000f0d60 MAMech::SetJumpJets` | fixed | listing: thrusting when up and asked with fuel > 0; the jets' effects (class 3, modes 0 / 2) above 0.25 s; from 0.25 s (ordered `fuel >= 0.25`, TEST AH,1; review fix: the port had `!(fuel < 0.25)`, true for NaN) the thrust input 1 and a lift-off from the ground takes the drive's velocity when the free one's squared length ((x² + y²) + z²) is below 0.0002, marks the jump and stops the drive |
| `MAMech::setGroundThrottle` | `0x000f0ec0 MAMech::SetThrottle` (slot 49) | fixed | ftol: listing: with a body not steering to an angle, not remote, on the ground: the air forward cleared; pct = fraction * 100 (backwards * AnimationBackPercentage), running = pct >= 70 (ordered, TEST AH,1: NaN is not running; review fix: the port had `!(pct < 70)`), SetThrottlePercent(ftol(pct), 1) |
| `MAMech::setJumpThrottle` | `0x000f0f60 MAMech::SetJumpThrottle` (slot 50) | verified | throttle 0, both yaw rates 0, the air forward kept |
| `MAMech::setBodyTurn` | `0x000f06d0 MAMech::SetBodyTurn` (slot 53) | verified | with a torso: steering off, its maximum the torso rate or the base rate, both yaw rates float(max * rate) |
| `MAMech::setTorsoAim` | `0x000f0fb0 MAMech::SetTorsoAim` (slot 54) | verified | with a body not steering to an angle and a torso: the rate, the previous target, Wrap180(heading), pending |
| `MAMech::applyControlInputs` | `0x000f2da0 MAMech::ApplyControlInputs` | verified | fastlen3: steering to an angle or remote: the move byte from FastLength3(lateral, 0, forward) (the network's +0x584 when remote); slot 55; with the jump input slots 50 and 52 |
| `MAMech::updateTorso` | `0x000f37c0 MAMech::UpdateTorso` | verified | listing: see the comment; the stored temporaries (wrapped heading, the difference, the four limits) and the unrounded products and quotients as listed; the legs' rate float(\|float(diff / (2t + rate))\| * float(2t) / dt + rate) on the body with maximum 1440 + base |
| `MAMech::computeTorsoLimits` | `0x000f2e60` (named maybe_MAMech__ComputeTorsoLimits) | verified | listing: a copy of the body (MA 0x000f1010, 0x000ef1b0: MAPhysicsBody's and MoePhysicsBody's copy constructors) steps one frame; the torso's rates float(yaw rate * -1.0f + rate) (both); the torso steps; Wrap180 of both headings; the torso's state and previous state restored |
| `MAMech::updateHeat` | `0x000f0b70 MAMech::UpdateHeat` | verified | listing: heat float(heat - dt * cool); on the ground in a channel 3-7 its Cooling (MAEnvironment +0x218.., pending G18); the steam rate float((heat * 200) / (1.2 * max)) when the heat before was above 0, the cooling above 0 and max * 0.1 below the heat; heat float(heat - dt * cooling); not above 0 gives 0; both steams' rate; SetHeat |
| `MAMech::setHeat` | `0x000ef050 MAMech::SetHeat` | verified | ftol: listing: heat on (0x34c339): heat below 1.2 * max kept, else the cap (unrounded, NaN too) stored; percent ftol(value / max * 100) of the unrounded value (0 for max 0); above 0.75 the cloak's floor float((p * 0.01 - 0.75) * 1.0). mech.md's "pct = round(heat)" is wrong |
| `MAMech::updateTerrainZone` | `0x000f1290 MAMech::UpdateTerrainZone` | fixed | ftol: listing: the first channel 3-7 (else 0); on the ground the zone's Damage (env + 0x230 + 4z) and float(Speed * 0.01); anywhere float(Jump * 0.01); positive damage accumulates float(dt * rate + acc) and from 1 (unrounded, ordered `acc >= 1`, TEST AH,1; review fix: the port had `!(acc < 1)`, true for NaN) sends a damage message to itself (impact from the body, lever arm and normal 0, other = the mech, amount the accumulator, not direct) and keeps float(acc - ftol(acc)); the speed cap float(max speed * zone speed) |
| `MAMech::computeJumpReference` | `0x000f1110` (named maybe_MAMech__ComputeJumpReference) | fixed | ftol: listing: steps = ftol(fuel * 20); speed and height stay on the x87 stack; the fuel left rounded each step; thrust from 0.25 (on the rounded fuel, ordered `left >= 0.25`, TEST AH,1; review fix: the port had `!(left < 0.25)`, true for NaN), cap 30, the limiter above 1 m, gravity once off the ground (else a negative speed is 0), h += 0.05 * v; the best stored as a float with its step's time float(i * 0.05) |
| `MAMech::computeStompDamage` | `0x000f1540 MAMech::ComputeStompDamage` | fixed | listing: a mover (not a tank with +0x8a5, pending G10) under a jumping or landing mech whose vertical speed is not above -5 (`!(vy > -5)`, TEST AH,0x41: NaN stomps; review fix: the port had `vy <= -5`, false for NaN): float mass * 10 (unrounded); constants 0x2fd538 -5.0, 0x2e8548 10.0 |
| `MAMech::stomp` | `0x000f15d0 MAMech::Stomp` | verified | listing: unless lastStomp + 1.0 > game time; a non-zero damage (NaN too) stamps the time and sends the damage (impact from the body, lever arm and normal 0, other = the mech, amount the float) |
| `MAMech::bodyCheckBuilding` | `0x000f0780 MAMech::BodyCheckBuilding` | verified | listing: cap * 0.9 at or below the speed on the ground, falling, or jumping on the jets with more than 1 s left faster (Vector3::Length) than the larger air maximum: a building with a node takes a damage message whose impact (the caller's) gets the lever arm (x, float(r * 0.5 + y), z) and float(r * 0.8), float(r + r), 0 (r the shield radius +0x1cc) |
| `MAMech::syncModelToBody` | `0x000ef960` (slot 21) | verified | listing: the torso node's rotation from the torso body (each angle float(a * deg-to-rad)); an ankle twisted beyond 1 degree keeps its pitch and roll (GetEuler) with the twist as yaw; unless the static-model flag: the position when it moved (NearlyEqual 0.0002 with the previous state; in a network game also against the node) and the body's rotation; a zone-allowed position kept, its y when on the ground |
| `MAMech::updateSunShadow` | `0x000ef730` (named maybe_MAMech__DebugDraw) | verified | listing: shadows on and a sun light; every tenth frame (a function static) a 100 m pick from the node's bound centre against the light's direction (MADirectionalLight +0xa0, pending G19); an effect, a projectile or a corporal not casting shadows in the way leaves everything (the counter not reset); the scale fades by 0.1 to 0.5 in shadow and back to 1 (then the scale bit cleared) out of it. Name corrected: no debug drawing |
| `MAMech::updateAfterStep` | `0x000f4870` (slot 30) | verified | outside the editor, up and alive: UpdateAnimState, the ankles, the footfalls; a new state plays its animation (slot 3) at its natural speed, the handle kept at +0xb0. OpenMA: nothing without a body |
| `MAMech::wantedAnimation` | `0x000f01e0` | fixed | listing: the ratio of the drive's target speed (the body's +0x8c state; review fix: the port read the current state's speed) to the maximum speed, a float local; not \|ratio\| > 0.01 (NaN too): stand or turn (\|yaw rate\| >= 1, ordered; review fix: NaN polarity of both compares); walk / run by the running flag; back; but for type 22 the gimp set, jump, landing, getup |
| `MAMech::updateAnimState` | `0x000f22f0` (named maybe_MAMech__UpdateAnimPlaybackRate) | fixed | listing: the links of the same leg set by direction; the type-22 fallback along link 3; the landings and getups back to the leg set's stand (landings clear the just-landed byte); the stand's synch point 0.5 (turn progress <= 0.5, the double 0x2ecec0; review fix: the port had < 0.5) / 0 / -1 (switch table 0xf25d4/0xf25e4 read), the walk-stand and back-stand sides by the progress past 0.5. Name corrected: it picks the next state |
| `MAMech::updateAnimationState` | `0x000f0030` (named maybe_MAMech__UpdateAnimationState) | verified | the getup byte; no turning while getting up, landing in place, or just landed without move input |
| `MAMech::applyAnimSpeed` | `0x000f25f0 MAMech::ApplyAnimSpeed` | verified | listing: the turns zero the vector (each * 0) and go to 0xf02f0; the percent of the max speed clamped to the band (unrounded), v = float(pct * 0.01 * max); the vector normalized (MA 0x00037c50) and scaled; natural = float(table * 0.01), times float(\|float(max / own)\|) when the 'Mech's own is not 0; rate float(\|float(v / natural)\|); the 'Mech's own when the table's is 0; slot 10 |
| `MAMech::updateTurnAnimSpeed` | `0x000f02f0` | verified | listing: the yaw rate's percent of the maximum rotation speed (stored), its sign as an integer, \|p\| raised to the band's minimum, capped at its maximum; speed float(sign * p * 0.01 * max rotation); no fallback to the 'Mech's natural speed |
| `MAMech::updateAnkleTwist` | `0x000f04a0` | verified | listing: each twist float(StepAngleTowardAtRate(twist, 0, 180, dt ms)) or float(planted heading - body heading); a turn animation's first half (progress < 0.5) plants the left foot (not in the left gimp turn), the second the right (not in the right gimp turn) |
| `MAMech::fall` | `0x000efff0` | verified | unless falling or getting up: the direction, StartFall(false) |
| `MAMech::startFall` | `0x000efbf0 MAMech::StartFall` | verified | listing: see the comment; the cases left (-90, left limits, turn -100), right (+90, right limits, +100), forward, back (+180, back limits, -100), any other direction does nothing more; the push's Euler takes the pitch and roll in degrees unconverted (as listed); dir * 25 with the free y kept when not upward; the getup at float(game time + 2.75) but never for types 21 and 22 |
| `MAMech::endFall` | `0x000f00e0` | verified | listing: drive on, throttle 0, the free x and z 0, the body's saved limits and the torso's settings; a frozen mech or a network player's stops steering to an angle (body and torso) |
| `MAMech::tryGetUp` | `0x000f21b0 MAMech::TryGetUp` | verified | ftol: listing: before the getup time the throttle ftol(target speed / cap * 95) and the free x, z float(* 0.95); after: a death fall without hit points starts the post-fall delay float(float(ms) * 0.001 + game time); another fall with a getup animation gets up (+0.1 s) |
| `MAMech::chooseFallDirection` | `0x000f2050` (named maybe_MAMech__ChooseFallDirection) | fixed | listing: the direction through the transposed rotation of the body's angles; sideways unless \|x\| < \|z\| (the rounded \|z\|), right only for x > 0, forward only for z > 0 (review fix: NaN polarity of the three compares, a NaN direction falls left); forward always after a right fall (+0x8c0 == 1) and for type 14 |
| `MAMech::playHitReaction` | `0x000eecf0 MAMech::PlayHitReaction` | verified | listing: two function statics (0x387eb8, 0x387eb4, guard 0x387ebc) set on the function's first call, light or not: weight * 0.5, speed + speed; "hitright", "hitleft", "hitfront", "hitback" played (slot 3) for the sides hit |
| `MAMech::rayHitsSelf` | `0x000f2cc0` | verified | decomp: picks of 100 every 0.25 along the ray (Ray::PointAt, Ray::Set) up to 20; true when the hit node or an ancestor is the mech's node |
| `MAMech::onProjectileHit` | `0x000f3050 MAMech::OnProjectileHit` (slot 48) | verified | listing: see the comment; the knockdown roll on the game RNG (RandFloatRange(0, 100) <= chance, ordered), never for a remote mech in a network game; the hit sides from the velocity in the body's frame (front/back) and the cross product's y in the torso's frame (right/left; MA 0x00048f60, only y read); a mech without a torso node has the torso body's state overwritten by the body's (as listed); light below 120 |
| `MAMech::updateFootfallSounds` | `0x000f44e0 MAMech::UpdateFootfallSounds` | verified | listing: the left lift stored as a float, the right compared unrounded; the ground and terrain clearances stored; a foot down within 0.5 of the ground: the footprint and the effect within 0.5 of the terrain, the rumble (1, 0.35, 60 ms) with quiet music and under 3 s of moving, the footstep at volume 1 or 0.6352 (moving over 3 s), * 0.6352 under music; the moving time. OpenMA: nothing without both ankles |
| `MAMech::updateFootEffect` | `0x000f27d0` | verified | decomp: leaves (0x400, rate 25) after a tree collision, dust (-1, rate 5), or the water splash (channel 3, rate 10); 300 / 600 / 1000 ms |
| `MAMech::onTreeCollide` | `0x000f0610 MAMech::OnTreeCollide` | verified | listing: the running effect detached and destroyed; the leaf scatter or the channel's effect (MATerrainInfo 0x13ba00, pending G17) on the ankle, the leaves 5 above it; started |
| `MAMech::findFootprintSurface` | `0x000f41e0` | verified | decomp: every hit of a downward query 30 long (the scene's 0x4b7d0) skipping the model: the first road, corporal or terrain owner |
| `MAMech::stampFootprint` | `0x000f4460 MAMech::StampFootprint` | verified | with the material and a surface: DecalMgr::StampManaged (pending G09) |
| `MAMech::saveProperties` | `0x000f6b60 MAMech::SaveProperties` | verified | decomp: the keys in Load's order (objects.md Appendix B), the bytes as int32 0/1, the armour through its getters, the 26 natural speeds under the table's keys; MAMover's |
| `MAMech::loadProperties` | `0x000f8f20 MAMech::LoadProperties` | verified | decomp: the keys in order, each with its current value as the default but MechSkin's (""); types 21 and 22 lose their knockdown chance; the torso body takes the torso's rotation limits as they load; MAMover's; with a body the base turn rate from it |
| `asMech` | — | openma | the entity as an MAMech |
| `MAMech::animModel`, `findPlayingAnim`, `clearTorsoTurn`, `isDown` and the field accessors | — | openma | the model as an AnimNode (the original reads its +0x160 interface directly), the inlined search, accessors for other units |
| `registerG05` | `0x00235420 StaticInit_Register_MAMech` | verified | the factory; the class registration is the registry's (slot 154) |
| `MoePhysicsBody(const MoePhysicsBody&)` (E16's header), `MAPhysicsBody(const MAPhysicsBody&)` (G07's) | `0x000ef1b0`, `0x000f1010` | verified | the copy constructors emitted with MAMech: every field after the vtable |
| `MADestroyedMsg::operator=` (G07's, defaulted) | `0x000f0730` | verified | the message's fields after the vtable (OnDestroyedMsg) |

## Not ported

| MA | Why |
| --- | --- |
| `0x000eefe0 MAMech::AddMechTypeChoices`, `0x000fb700 MAMech::DefineSkinSchema` | editor only: their one caller is MA 0x000fba20 DeclareAttributes (the plan's NP:editor); +0x9d0 (the skin choices) is not kept |
| `0x000f4910`, `0x000f69a0`, `0x000fb6b0` | STLport helpers of the editor's skin list (destroy a range of strings, copy strings, vector::erase) |
| `0x000f5230` (FUN_000f5230) | not a function: Ghidra decoded the middle of MAMech::Activate's instructions (0xf522f `call`) as `int 1`; Activate is ported whole |
| `0x000f06c3` (FUN_000f06c3, no Ghidra function) | NOP padding after OnTreeCollide's `ret 0xc` (bytes 0x90) |

## Calls into other units (pending stubs, `src/game/mech/G05Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x00189220 MAMechAIBrain::MAMechAIBrain`, `0x001891b0` (its destructor, filed with G21), slot 5 `0x001894e0`, slot 6 `0x0018bc90 MAAIBrain::Update`, +0x84 (`0x0018a230`) | G11 | the constructor, Activate, Update, slots 34/35, the post-fall | null brain, true (activation goes on), nothing |
| MAModSubObjectState +0xe0 (`0x0015d530`) | G25 | FindTorsoNodeCallback | 0 (no torso node) |
| profile bytes 0x38637d / 0x384b0d | G33 | IsVibrationEnabled | false |
| `0x000cedf0`, `0x000cf3b0`, MAPowerUp +0x1b8 (`0x000cfa50`) | G21 | PostDamage | false, nothing, false |
| `0x000c66a0 MAWeaponLoadout::SetClassEffects` | G08 | SetJumpJets, StartFall, Update | nothing |
| MAProjectile +0x218, +0x2b4 (`0x00128ee0`), `0x00182be0 DecalMgr::StampManaged` (with `0x000cc060 DecalMgr::Get`) | G09 | OnProjectileHit, StampFootprint | 0, false, nothing |
| MATank +0x8a5 (`0x001399e0`) | G10 | ComputeStompDamage | false |
| MADirectionalLight +0xa0 (`0x00133300`) | G19 | the sun shadow | straight down |
| `0x0013b9f0 MATerrainInfo::Get`, `0x0013baa0 IsInZone`, `0x0013ba00` (a channel's effect), `0x000de590 MATerrain::GetHeight` | G17 | heat, the zones, the foot effects, the footfalls | null, false, "", 0 |
| `0x000d4ee0 MAEnvironment::Get`, its zone tables (`0x000d6e60`) | G18 | heat, the zones | null, 0 |

Called directly: MAMover, MechArmor, MAPhysicsBody, MADamageMsg and
MADestroyedMsg (G07); MACorporal and MAEntity (G04); the World, the Game,
MAGameState, MADifficulty::GetScale and GameRandom (G02); MAPlayer, the
player list and GameOptions (G03); MAModSubObject::GetNode (G22); the
resource cache (G27); ChatterBox and the music controller (G30);
MPGameType::HasRespawn (G27's); the E-units' physics bodies, scene nodes,
AnimNode, mgFX scene nodes, the scene manager's picks and queries, the
renderer's material lookup; core's math, Transform, Matrix, Obb and Ray; the
input layer's rumble; the file manager and fmt's IniFile and scanner.

Edits outside the unit's directory (each a small accessor or signature the
port needed): `MoeMsg::setSender` (E15, the folded 0x71670); MoePhysicsBody's
and MAPhysicsBody's copy constructors defaulted (E16/G07, 0xef1b0/0xf1010);
`SceneMgr::rayPick` answers whether it hit (E07/E08, 0x4b890 returns it);
`OBBVolume::setLocal` (E18, the hit box); `MACorporal::setModelPath` and
`MAEntity::byte81` (G04); `MAPlayer::skinIndex` and `player_access::skinIndex`
(G03, +0xd8); `World::netSlot9` and the net hook's slot 9 take the mech and
the power-up (G02; no implementer yet).

## Stubs of other units replaced by this unit

G01 (the skin and the network skin name), G02 (slot 58, the armour, the leg
bytes of PlayYouAreIt's restore), G03 (slots 49-58, 0xf0b40 and the fields
MechController, MAPlayer and the Betty read), G04 (0xef620, +0x500,
+0x8ac-+0x8ae, the type), G07 (0xef5c0, 0xef5f0, 0xeeef0, ApplyAnimSpeed,
Stomp, the limbs, the type, slot 57, 0xf5f30), G22 (0xef020, the heat
percent, the armour), G27 (SetResourceZoneFlag, SetHeat, the heat and jet
fields, the armour; its pending file is gone), G28 (+0x8ec and the armour;
its pending file is gone), G29 (the heat, SetHeat, slot 47), G34 (the
armour, the jets' and the heat's fields). G03 and G07 had named the
embedded body at +0x23c "the legs"; it is the torso's (mech.md 5.1).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the brain | no MAMechAIBrain: AI mechs do not think, and `brain()` is null | unit G11 |
| the terrain and zones | no terrain info or environment: no zones, no cooling, the foot effects' channels | units G17, G18 |
| the models | the resource cache makes no models in the tests' harness yet, so the retail mechs stop activating at MACorporal::LoadModel (the body exists, the node does not) | the model loading path (units G27, E07) |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/mech/test_mech.cpp`: the constructor's values (type, heat, jets,
turn rate, natural speeds, armour, group flag, collision type, the torso
body's limits and frozen step), the factory, the animation table, the
properties (keys, the armour, MechSkin's default, the torso's limits, the
round trip, the type-22 knockdown), CopyFromTemplate with and without
keepIdentity, SetHeat (the cap, the percent, the cloak's floor),
UpdateHeat's cooling without terrain, ComputeAirControl at heading 0,
SetJumpJets and slot 47, ComputeJumpReference (none without fuel, a climb),
the ground throttle's running flag (and slot 45's dispatch), the lost leg
(speed cap 75 %, the gimp set, a destroyed torso), the network skin names,
the type-22 defense, the player helpers without a player, the terrain zone
without terrain info. `test_retail_mech.cpp` (retail): every 'Mech template
of the global library loads its attributes in range; Mission01 through
App::LoadLevel runs a second of game frames with its mechs' state finite.

## Review

An independent review re-read these against the listing (REA
`procedure_assembly`; Activate in the carved listing): ComputeAirControl
(the x87 review item), Update, Activate, UpdateJumpJets, SetJumpJets,
UpdateTorso, ComputeTorsoLimits, SetHeat, UpdateHeat, UpdateTerrainZone,
ComputeJumpReference, SetThrottle (slot 49), SyncModelToBody,
UpdateSunShadow, BodyCheckBuilding, TryGetUp, StartFall (with its jump
table 0xeffdc), ApplyAnimSpeed, UpdateTurnAnimSpeed, UpdateAnkleTwist,
OnProjectileHit (with the cross product 0x48f60), HandleMessage,
PostDamage, ComputeStompDamage, Stomp, UpdateFootfallSounds,
UpdateLegDamageSpeed, WantedAnimation, UpdateAnimState (with its switch
tables), ChooseFallDirection, UpdateAnimationState, PlayHitReaction,
OnDestroyedMsg, OnRemove and the constructor's initial values; the primary
and secondary vtables (0x2fda38-0x2fdb3b, slots 0-58) and the animation
table's numbers (0x34bf28) against the header and the code. WantedAnimation
read the current speed where the original reads the drive's target speed,
UpdateAnimState's turn midpoint excluded 0.5, and ten comparisons in seven
functions had the wrong NaN polarity (the rows marked fixed); the rest
matched.

## Summary

86 rows (covering the 104 functions of the unit but the seven not ported,
plus 0xf5f30 and 0xf6150 from no unit and the copies 0xef1b0, 0xf1010 and
0xf0730): verified 74, fixed 8, deviation 2, inferred 0, open 0, openma 2;
not ported 7 (editor 2, STLport 3, the bogus 0xf5230, the padding
0xf06c3); missing 4.
