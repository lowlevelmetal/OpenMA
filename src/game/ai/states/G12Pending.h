#pragma once

// Unit G12's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor and the offset, so that the
// owner finds them the same way: the AI brains (MAAIBrain MA 0x0018a230,
// MAMechAIBrain MA 0x00189220, MAPersonAIBrain MA 0x0018c4e0, unit G11), the
// 'Mech (MAMech MA 0x000f3cd0, unit G05), the other units (unit G10), the
// weapons (unit G08) and the weapon groups' AI helpers (unit G43).
//
// The states receive their brain as the state machine's MoeAIBrainRoot (unit
// E17); the brain is always an MAAIBrain, whose class unit G11 ports. Until
// it lands no brain exists that would run these states.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeAIBrainRoot;
class MoeAIState;
class MoeAIStateMachine;
class MoeEntity;
class MoePath;
class MoePathGraph;
class MoePathNode;
class MoePhysicsBody;
class SceneNode;
} // namespace ma::engine

namespace ma::game::g12_pending {

// The 0x24-byte result of the weapon groups' sweep (MA 0x00115300) and of
// their target check (MA 0x00114730), as the steering reads it (unit G43
// owns the type).
struct SweepHit {
    engine::MoeEntity* entity = nullptr; // +0x00 what the sweep hit
    Vec3 point;                          // +0x04
    Vec3 normal;                         // +0x10
    std::uint8_t flags = 0;              // +0x1c (bits 1, 4, 8, 0x10 as the steering tests them)
    float distance = 0.0f;               // +0x20
};

// The parameters of the free-space search (MA 0x00115ac0, unit G43) as the
// 'Mech attack state fills them (0x34 bytes). OpenMA zeroes what a caller
// leaves unset; the original leaves those bytes uninitialised.
struct FreeSpaceProbe {
    engine::MoeEntity* owner = nullptr; // +0x00
    Vec3 direction;                     // +0x04
    Vec3 flipDirection;                 // +0x10 (set only when the strafe side flips)
    float minDistance = 0.0f;           // +0x1c
    float maxDistance = 0.0f;           // +0x20
    float minAngle = 0.0f;              // +0x24
    float maxAngle = 0.0f;              // +0x28
    float unknown2c = 0.0f;             // +0x2c (never set by the callers)
    bool flag30 = false;                // +0x30
    bool flag31 = false;                // +0x31
    bool flag32 = false;                // +0x32
    bool flagFlipped = false;           // +0x33
};

// --- G11: MAAIBrain's members (constructor MA 0x0018a230) --------------------------------------
// +0x24: the owner's physics body; null while pending.
engine::MoePhysicsBody* MAAIBrain_body(engine::MoeAIBrainRoot* brain);
// +0x88: the current target; null while pending.
engine::MoeEntity* MAAIBrain_target(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setTarget(engine::MoeAIBrainRoot* brain, engine::MoeEntity* target);
// +0x94: where the target (or the followed entity) was last seen.
Vec3 MAAIBrain_lastSeen(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setLastSeen(engine::MoeAIBrainRoot* brain, const Vec3& p);
// +0xa0: defending (a Defend behaviour's leash is on); +0xa4 the defended
// entity's UID; +0xa8 the leash radius.
bool MAAIBrain_defending(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setDefending(engine::MoeAIBrainRoot* brain, bool on);
std::uint32_t MAAIBrain_defendUid(engine::MoeAIBrainRoot* brain);
float MAAIBrain_defendRadius(engine::MoeAIBrainRoot* brain);
// +0xac: the 'Mech attack's last strafe-side flip (game seconds).
float MAAIBrain_strafeFlipTime(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setStrafeFlipTime(engine::MoeAIBrainRoot* brain, float t);
// +0xb0: the attack's retreat clock (0: never retreated).
float MAAIBrain_retreatTime(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setRetreatTime(engine::MoeAIBrainRoot* brain, float t);
// +0xb4: when the defensive device may next be used.
float MAAIBrain_nextDefenseTime(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setNextDefenseTime(engine::MoeAIBrainRoot* brain, float t);
// +0xb8: since when the unit has been slow enough to fire ("Slow To Fire").
float MAAIBrain_slowSinceTime(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setSlowSinceTime(engine::MoeAIBrainRoot* brain, float t);
// +0xbc: it was slow enough last frame.
bool MAAIBrain_wasSlow(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setWasSlow(engine::MoeAIBrainRoot* brain, bool on);
// +0xd0: the time of the last attack noted (MAAIBrain::NotifyAttacker).
float MAAIBrain_attackedTime(engine::MoeAIBrainRoot* brain);
// +0xdc, +0xe0: the last projectile hit's time and damage.
float MAAIBrain_lastHitTime(engine::MoeAIBrainRoot* brain);
float MAAIBrain_lastHitDamage(engine::MoeAIBrainRoot* brain);
// +0xf4: the byte the attack hands the barrel's fire check.
bool MAAIBrain_fireCheckFlag(engine::MoeAIBrainRoot* brain);
// +0xf8, +0xfc: the first-shot reaction time and whether it has passed.
float MAAIBrain_reactionTime(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setReactionTime(engine::MoeAIBrainRoot* brain, float t);
bool MAAIBrain_reactionDone(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setReactionDone(engine::MoeAIBrainRoot* brain, bool on);
// +0x100: the move mode (MAAIBrain::SetMoveMode); 0 while pending.
std::int32_t MAAIBrain_moveMode(engine::MoeAIBrainRoot* brain);
// +0x104: the movement goal.
Vec3 MAAIBrain_moveGoal(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setMoveGoal(engine::MoeAIBrainRoot* brain, const Vec3& p);
// +0x110: following (a Follow behaviour); +0x114 the followed entity's UID;
// +0x118 the follow radius.
bool MAAIBrain_following(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setFollowing(engine::MoeAIBrainRoot* brain, bool on);
std::uint32_t MAAIBrain_followUid(engine::MoeAIBrainRoot* brain);
float MAAIBrain_followRadius(engine::MoeAIBrainRoot* brain);
// +0x11c: the level's path database (MAPathDB, the g_pathDB the brain caches).
engine::MoeEntity* MAAIBrain_pathDB(engine::MoeAIBrainRoot* brain);
// +0x120: the brain's path (an embedded MoePath); null while pending.
engine::MoePath* MAAIBrain_path(engine::MoeAIBrainRoot* brain);
// +0x13c: the graph the path was computed on.
void MAAIBrain_setPathGraph(engine::MoeAIBrainRoot* brain, engine::MoePathGraph* graph);
// +0x14c, +0x150: the road node a person heads for, and its copy.
engine::MoePathNode* MAAIBrain_roadNode(engine::MoeAIBrainRoot* brain);
void MAAIBrain_setRoadNode(engine::MoeAIBrainRoot* brain, engine::MoePathNode* node);
void MAAIBrain_setRoadNode150(engine::MoeAIBrainRoot* brain, engine::MoePathNode* node);
// +0x158: the path came to its end.
bool MAAIBrain_pathDone(engine::MoeAIBrainRoot* brain);
// +0x174: the unit's MAAIGroup (unit G13).
engine::MoeEntity* MAAIBrain_group(engine::MoeAIBrainRoot* brain);
// +0x180: the infantry's firing pose (2 firing, 0 done).
void MAAIBrain_setFireState(engine::MoeAIBrainRoot* brain, std::int32_t state);

// --- G11: MAAIBrain's functions -----------------------------------------------------------------
// MA 0x0018bab0 MAAIBrain::SetMoveMode(mode, arg): false while pending.
bool MAAIBrain_setMoveMode(engine::MoeAIBrainRoot* brain, std::int32_t mode, std::int32_t arg);
// MA 0x0018bba0 MAAIBrain::ApplyLocomotion(run, face, speed)
void MAAIBrain_applyLocomotion(engine::MoeAIBrainRoot* brain, bool run, bool face, float speed);
// MA 0x0018b610 MAAIBrain::FireAtTarget(from, aim, weapon group, target)
bool MAAIBrain_fireAtTarget(engine::MoeAIBrainRoot* brain, const Vec3& from, const Vec3& aim,
                            engine::MoeEntity* group, engine::MoeEntity* target);
// MA 0x0018b990 MAAIBrain::GetScriptedAttackTarget: null while pending.
engine::MoeEntity* MAAIBrain_getScriptedAttackTarget(engine::MoeAIBrainRoot* brain);
// MAAIBrain slot 8 (+0x20) MA 0x0018a000: when the owner has a weapon
// loadout (+0xbc) holding any MAWpnGrp, the first one is made the selected
// group (MAWeaponLoadout +0x98); returns the selected group, null without a
// loadout; null while pending.
engine::MoeEntity* MAAIBrain_selectFirstWeaponGroup(engine::MoeAIBrainRoot* brain);

// --- G11: MAMechAIBrain (constructor MA 0x00189220) ----------------------------------------------
// +0x1a9: the strafe side.
bool MAMechAIBrain_strafeSide(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setStrafeSide(engine::MoeAIBrainRoot* brain, bool on);
// +0x1b0: the last time the approach found its path finished.
float MAMechAIBrain_pathEndTime(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setPathEndTime(engine::MoeAIBrainRoot* brain, float t);
// +0x1b4: the attack's tactical mode (6 after construction).
std::int32_t MAMechAIBrain_attackMode(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setAttackMode(engine::MoeAIBrainRoot* brain, std::int32_t mode);
// +0x1c8: when the steering's jump may end.
void MAMechAIBrain_setJumpSteerTime(engine::MoeAIBrainRoot* brain, float t);
// +0x1dc, +0x1e0: the last jump-jet dodge and its retry time.
float MAMechAIBrain_lastDodgeTime(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setLastDodgeTime(engine::MoeAIBrainRoot* brain, float t);
float MAMechAIBrain_dodgeRetryTime(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setDodgeRetryTime(engine::MoeAIBrainRoot* brain, float t);
// +0x1e4, +0x1e8: the last jump over the target and its retry time.
float MAMechAIBrain_lastJumpOverTime(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setLastJumpOverTime(engine::MoeAIBrainRoot* brain, float t);
float MAMechAIBrain_jumpOverRetryTime(engine::MoeAIBrainRoot* brain);
void MAMechAIBrain_setJumpOverRetryTime(engine::MoeAIBrainRoot* brain, float t);
// +0x1ec: the jump over's first StartJumpJet argument.
float MAMechAIBrain_jumpOverArg(engine::MoeAIBrainRoot* brain);
// MA 0x001898c0 MAMechAIBrain::StartJumpJet(direction, a, b, c)
void MAMechAIBrain_startJumpJet(engine::MoeAIBrainRoot* brain, const Vec3& direction, float a, float b, float c);
// MA 0x00189b80 MAMechAIBrain::CanJumpOver(target): false while pending.
bool MAMechAIBrain_canJumpOver(engine::MoeAIBrainRoot* brain, engine::MoeEntity* target);

// --- G11: MAPersonAIBrain (constructor MA 0x0018c4e0) --------------------------------------------
// +0x194: a shot was fired this attack.
void MAPersonAIBrain_setFired(engine::MoeAIBrainRoot* brain, bool on);
// +0x198: the point to flee from.
Vec3 MAPersonAIBrain_fleeFrom(engine::MoeAIBrainRoot* brain);
void MAPersonAIBrain_setFleeFrom(engine::MoeAIBrainRoot* brain, const Vec3& p);
// +0x1a4: the threat to flee from (an entity).
engine::MoeEntity* MAPersonAIBrain_threat(engine::MoeAIBrainRoot* brain);
// +0x1a8: flee until this game time (ms).
std::uint32_t MAPersonAIBrain_fleeUntilMs(engine::MoeAIBrainRoot* brain);
void MAPersonAIBrain_setFleeUntilMs(engine::MoeAIBrainRoot* brain, std::uint32_t ms);
// +0x1ac: the next shot's earliest time.
float MAPersonAIBrain_nextShotTime(engine::MoeAIBrainRoot* brain);
void MAPersonAIBrain_setNextShotTime(engine::MoeAIBrainRoot* brain, float t);
// +0x1b0: the aim spread (shots of scatter left).
std::int32_t MAPersonAIBrain_spread(engine::MoeAIBrainRoot* brain);
void MAPersonAIBrain_setSpread(engine::MoeAIBrainRoot* brain, std::int32_t n);
// +0x1b4: the heading the building attack started from.
float MAPersonAIBrain_startHeading(engine::MoeAIBrainRoot* brain);
void MAPersonAIBrain_setStartHeading(engine::MoeAIBrainRoot* brain, float heading);

// --- G11: MAPathDB --------------------------------------------------------------------------------
// MA 0x00132be0 MAPathDB::GetGraph(index): 0 the 'Mech map, 1 the road map;
// null while pending.
engine::MoePathGraph* MAPathDB_getGraph(engine::MoeEntity* pathDB, std::int32_t index);

// --- G13: MAAIGroup -----------------------------------------------------------------------------
// MAAIGroup +0x9c: the active event's behaviour; null while pending.
engine::MoeEntity* MAAIGroup_activeBehavior(engine::MoeEntity* group);

// --- G05: MAMech (constructor MA 0x000f3cd0) -----------------------------------------------------
// +0x23c: the embedded torso physics body; null while pending.
engine::MoePhysicsBody* MAMech_torsoBody(engine::MoeEntity* mech);
// +0x4b0: the torso node; null while pending.
engine::SceneNode* MAMech_torsoNode(engine::MoeEntity* mech);
// +0x4bc: the 'Mech state (0x13 and 0x14 restrict the defensive device).
std::int32_t MAMech_state(engine::MoeEntity* mech);
// +0x50c: the jump fuel; +0x514 its maximum; +0x524 (cleared by the jump
// steering).
float MAMech_jumpFuel(engine::MoeEntity* mech);
void MAMech_refillJumpFuel(engine::MoeEntity* mech);
void MAMech_clear524(engine::MoeEntity* mech);
// +0x570 JumpJet Evade Chance, +0x574 Min JumpJet Wait, +0x578 Min JumpJet
// Damage, +0x57c JumpJet Over Chance, +0x580 Min JumpJet Over Wait.
float MAMech_jumpEvadeChance(engine::MoeEntity* mech);
float MAMech_minJumpWait(engine::MoeEntity* mech);
float MAMech_minJumpDamage(engine::MoeEntity* mech);
float MAMech_jumpOverChance(engine::MoeEntity* mech);
float MAMech_minJumpOverWait(engine::MoeEntity* mech);
// +0x790 Slow To Fire, +0x794 Max Fire Speed (percent of the maximum
// speed), +0x798 Min Time At Fire Speed, +0x79c Evasion Arc, +0x7a0 Evade
// Only When Shot, +0x7a1 Walk While Evading.
bool MAMech_slowToFire(engine::MoeEntity* mech);
float MAMech_maxFireSpeed(engine::MoeEntity* mech);
float MAMech_minTimeAtFireSpeed(engine::MoeEntity* mech);
float MAMech_evasionArc(engine::MoeEntity* mech);
bool MAMech_evadeOnlyWhenShot(engine::MoeEntity* mech);
bool MAMech_walkWhileEvading(engine::MoeEntity* mech);
// MAMech slot 57 (+0xe4) and slot 58 (+0xe8): the air/jump queries
// (local/re/maps/vtables.md 5.2); false while pending.
bool MAMech_slot57(engine::MoeEntity* mech);
bool MAMech_slot58(engine::MoeEntity* mech);

// --- G10: MAFlyer, MAPerson -----------------------------------------------------------------------
// MAFlyer +0x3ac Is Helicopter, +0x3cd Is Plane.
bool MAFlyer_isHelicopter(engine::MoeEntity* flyer);
bool MAFlyer_isPlane(engine::MoeEntity* flyer);
// MA 0x00110cd0 (unnamed; OpenMA: MAPerson::AnimationProgress)(index): the
// progress of the person's animation `index`; 0 while pending.
X87 MAPerson_animationProgress(engine::MoeEntity* person, std::int32_t index);
// MAPerson +0x3f8 Engagement Arc, +0x3fc Pitch Limit (Building AI).
float MAPerson_engageArc(engine::MoeEntity* person);
float MAPerson_pitchLimit(engine::MoeEntity* person);

// --- G17: the terrain -------------------------------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(pos): 0 while pending.
X87 MATerrain_getHeight(const Vec3& pos);

// --- G08: the weapons ----------------------------------------------------------------------------
// MAWeaponLoadout +0x98: the selected weapon group; null while pending.
engine::MoeEntity* MAWeaponLoadout_selectedGroup(engine::MoeEntity* loadout);
// MA 0x000c65a0 MAWeaponLoadout::FireClass(aim, cls, a, target, b, scale, c)
void MAWeaponLoadout_fireClass(engine::MoeEntity* loadout, const Vec3& aim, std::int32_t cls, std::int32_t a,
                               engine::MoeEntity* target, std::int32_t b, float scale, bool c);
// MA 0x0010a330 (unnamed; OpenMA: MABarrel::CanFire)(a, b): false while
// pending.
bool MABarrel_canFire(engine::MoeEntity* barrel, bool a, bool b);
// MABarrel +0xf8: the range; 0 while pending.
float MABarrel_range(engine::MoeEntity* barrel);

// --- G43: the weapon groups and the AI's geometric helpers -------------------------------------
// MA 0x00113630 (unnamed; OpenMA: MAWpnGrp::GetBarrel): +0x10; null while
// pending.
engine::MoeEntity* MAWpnGrp_getBarrel(engine::MoeEntity* group);
// MA 0x00113770 (unnamed; OpenMA: MAWpnGrp::GetMuzzleNode): null while
// pending.
engine::SceneNode* MAWpnGrp_getMuzzleNode(engine::MoeEntity* group);
// MAWpnGrp +0xa8: the class the infantry fires it as.
std::int32_t MAWpnGrp_fireClass(engine::MoeEntity* group);
// MA 0x00114070 (unnamed; OpenMA: AngleDifference)(a, b): wrapped a - b in
// degrees; 0 while pending.
X87 AI_angleDifference(float a, float b);
// MA 0x00114100 (unnamed; OpenMA: HeadingOf)(dir): atan2(x, z); 0 while
// pending.
X87 AI_headingOf(const Vec3& dir);
// MA 0x00114310 (unnamed; OpenMA: WithinRange)(a, b, radius, flat): b's body
// within `radius` of a's; false while pending.
bool AI_withinRange(engine::MoeEntity* a, engine::MoeEntity* b, float radius, bool flat);
// MA 0x001144d0, 0x00114600 (unnamed; OpenMA: CanEvadeMech, CanEvadeTank)
// (unit, target, arc): false while pending.
bool AI_canEvadeMech(engine::MoeEntity* unit, engine::MoeEntity* target, float arc);
bool AI_canEvadeTank(engine::MoeEntity* unit, engine::MoeEntity* target, float arc);
// MA 0x00114730 MAWpnGrp::EvaluateTarget(owner, dir, out): false while pending.
bool MAWpnGrp_evaluateTarget(engine::MoeEntity* owner, Vec3 dir, SweepHit& out);
// MA 0x00114b40 MAWpnGrp::HasLineOfFire(from, to, owner, target, mode):
// false while pending.
bool MAWpnGrp_hasLineOfFire(const Vec3& from, const Vec3& to, engine::MoeEntity* owner,
                            engine::MoeEntity* target, std::int32_t mode);
// MA 0x00115200 MAWpnGrp::IsTargetCloaked(owner, target, engaged): false
// while pending.
bool MAWpnGrp_isTargetCloaked(engine::MoeEntity* owner, engine::MoeEntity* target, bool engaged);
// MA 0x00115270 (unnamed; OpenMA: ToNodeFrame)(dir, node): dir rotated into
// the node's frame (its world matrix inverted); dir unchanged while pending.
Vec3 AI_toNodeFrame(const Vec3& dir, engine::SceneNode* node);
// MA 0x00115300 MAWpnGrp::SelectTarget (the steering's sweep)(owner, probe,
// out, radius, flag): false (nothing in the way) while pending.
bool MAWpnGrp_selectTarget(engine::MoeEntity* owner, Vec3 probe, SweepHit& out, float radius, bool flag);
// MA 0x00115ac0 MAWpnGrp::ApplyInaccuracy (the free-space search)(brain,
// probe, dir, out): false while pending.
bool MAWpnGrp_applyInaccuracy(engine::MoeAIBrainRoot* brain, FreeSpaceProbe& probe, Vec3& dir, SweepHit& out);

// --- G42: the shared state slots ------------------------------------------------------------------
// The bodies several states' vtables share (the 'Mech, person, flyer and
// tank Patrol, Defend and Follow states). False from the CanRun slots while
// pending.
// MA 0x001a1460 MAPatrolStateCommon::CanRun (slot 9)
bool MAPatrolStateCommon_canRun(engine::MoeAIState* state, engine::MoeAIBrainRoot* brain);
// MA 0x001a61a0 MADefendStateCommon::OnEnter (slot 5)
void MADefendStateCommon_onEnter(engine::MoeAIState* state, engine::MoeAIStateMachine* machine,
                                 engine::MoeAIBrainRoot* brain);
// MA 0x001a6290 MADefendStateCommon::CanRun (slot 9)
bool MADefendStateCommon_canRun(engine::MoeAIState* state, engine::MoeAIBrainRoot* brain);
// MA 0x001a6310 MAFollowStateCommon::OnEnter (slot 5)
void MAFollowStateCommon_onEnter(engine::MoeAIState* state, engine::MoeAIStateMachine* machine,
                                 engine::MoeAIBrainRoot* brain);
// MA 0x001a15f0 MAFollowStateCommon::OnExit (slot 7)
void MAFollowStateCommon_onExit(engine::MoeAIState* state, engine::MoeAIStateMachine* machine,
                                engine::MoeAIBrainRoot* brain);
// MA 0x001a63a0 MAFollowStateCommon::CanRun (slot 9)
bool MAFollowStateCommon_canRun(engine::MoeAIState* state, engine::MoeAIBrainRoot* brain);

} // namespace ma::game::g12_pending
