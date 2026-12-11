#pragma once

// Unit G42's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor and the offset, so that the
// owner finds them the same way.
//
// The brain (MAAIBrain and its subclasses, unit G11) is the exception: the
// states read and write a few dozen of its fields, so they are gathered in
// MAAIBrainFields, one record per brain kept here until G11 lands. Its
// members carry the original offsets; G11 replaces MAAIBrain_fields(brain)
// with the brain itself. Until then the record starts as the constructors
// leave the fields (zero) and keeps what the states write, so that tests can
// script a brain.

#include "core/Math.h"
#include "engine/ai/MoePath.h"

#include <cstdint>

namespace ma::engine {
class MoeAIBrainRoot;
class MoeEntity;
class MoePathGraph;
class MoePhysicsBody;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MACorporal;
class MADummyObj;
} // namespace ma::game

namespace ma::game::g42_pending {

// --- G11: the brain's fields -----------------------------------------------------------------
// MAAIBrain (constructor MA 0x0018a230) and, after +0x190, the fields of its
// subclasses the states use: MAFlyerAIBrain (constructor MA 0x0018ca70),
// MATurretAIBrain (MA 0x00190650), MAVehicleAIBrain (MA 0x00190e90). A brain
// is of one class only, so the subclasses' fields, which overlap in the
// original, are kept apart here.
struct MAAIBrainFields {
    engine::MoePhysicsBody* body = nullptr;    // +0x24 the unit's body
    std::uint32_t timeMs = 0;                  // +0x28 the game time of the brain's update, ms
    std::uint32_t unknown80 = 0;               // +0x80 (nonzero: the flyer keeps its altitude)
    MACorporal* target = nullptr;              // +0x88 the current target
    Vec3 lastSeen;                             // +0x94 where the followed unit or target was last seen
    bool defending = false;                    // +0xa0 a Defend behaviour applies
    std::uint32_t defendUid = 0;               // +0xa4 the entity defended
    float defendRadius = 0.0f;                 // +0xa8 the leash around it
    float nextDefense = 0.0f;                  // +0xb4 when the defensive device may next be used, s
    float slowSince = 0.0f;                    // +0xb8 when the unit last came down to firing speed, s
    bool slow = false;                         // +0xbc at or below firing speed
    float attackedAt = 0.0f;                   // +0xd0 when an attacker last hit the unit, s
    float hitAt = 0.0f;                        // +0xdc when a projectile last hit the unit, s
    float reactionTime = 0.0f;                 // +0xf8 the first shot's earliest time, s (0: not set)
    bool reacted = false;                      // +0xfc the first-shot delay is over
    std::int32_t moveMode = 0;                 // +0x100 SetMoveMode's mode
    Vec3 moveGoal;                             // +0x104 where the locomotion steers
    bool following = false;                    // +0x110 a Follow behaviour applies
    std::uint32_t followUid = 0;               // +0x114 the entity followed
    float followRadius = 0.0f;                 // +0x118
    engine::MoeEntity* pathDb = nullptr;       // +0x11c the level's MAPathDB
    engine::MoePath path;                      // +0x120
    engine::MoePathGraph* pathGraph = nullptr; // +0x13c (the path's +0x1c) the graph `path` was computed in
    MADummyObj* waypoint = nullptr;            // +0x140 the current MAWaypoint
    bool unknown158 = false;                   // +0x158
    std::uint32_t unknown170 = 0;              // +0x170
    engine::MoeEntity* group = nullptr;        // +0x174 the unit's MAAIGroup

    // MAFlyerAIBrain
    Vec3 passStart;              // +0x194 where an attack pass started
    Vec3 passTarget;             // +0x1a0 the target's position then (the heading while circling)
    float altitude = 0.0f;       // +0x1ac the altitude SetAltitude keeps
    std::int32_t attackMode = 0; // +0x1b4 MAFlyerAttackState's manoeuvre (0-5)
    bool unknown1b8 = false;     // +0x1b8
    float modeTime = 0.0f;       // +0x1bc when the manoeuvre (or the landing) began, s
    bool circleLeft = false;     // +0x1c0 the circling side
    bool circleTurning = false;  // +0x1c2 the circle's turn has begun
    bool thrustersOn = false;    // +0x1c3 the dropship's thruster effects

    // MATurretAIBrain
    bool aiming = false;            // +0x194 the target has been in range for the Targeting Time
    bool locked = false;            // +0x195 the turret faces the target
    bool engaged = false;           // +0x196 the attack goes on
    bool inRange = false;           // +0x197 the target was in range last update
    Vec3 lockedDir;                 // +0x198 the direction to the target when it locked
    std::uint32_t lostAtMs = 0;     // +0x1a4 when the target was last in range
    std::uint32_t acquiredAtMs = 0; // +0x1a8 when the target came (back) in range
    bool restPitchUnset = false;    // +0x1ac the barrel's rest pitch is still to be read
    float restPitch = 0.0f;         // +0x1b0 the barrel's rest pitch, degrees

    // MATankAIBrain
    std::int32_t tankMode = 0; // +0x194 MATankAttackState's manoeuvre (0-4)
    float evadeTime = 0.0f;    // +0x1a8 when the last evasion began, s

    // MAVehicleAIBrain
    engine::MoeEntity* vehicle = nullptr; // +0x194 the vehicle driven (the unit itself)
    Vec3 fleeFrom;                        // +0x198 the point the vehicle drives away from
    std::uint32_t fleeUntilMs = 0;        // +0x1a4 driving is suspended until then (game ms)
};

// The brain's fields; the record is made on first use.
MAAIBrainFields& MAAIBrain_fields(engine::MoeAIBrainRoot* brain);
// OpenMA (tests): every record forgotten.
void forgetBrainFields();

// --- G11: the brain's functions ----------------------------------------------------------------
// MA 0x0018bab0 MAAIBrain::SetMoveMode(mode, arg): true when the mode is (or
// stays) set.
bool MAAIBrain_setMoveMode(engine::MoeAIBrainRoot* brain, std::int32_t mode, std::int32_t arg);
// MA 0x0018bba0 MAAIBrain::ApplyLocomotion(a, b, speed)
void MAAIBrain_applyLocomotion(engine::MoeAIBrainRoot* brain, std::int32_t a, std::int32_t b, float speed);
// MA 0x0018ce00 (unnamed; OpenMA: MAFlyerAIBrain::SetAltitude)(height, a, b):
// the flyer's altitude (+0x1ac) from `height` and the ground.
void MAFlyerAIBrain_setAltitude(engine::MoeAIBrainRoot* brain, float height, bool a, bool b);
// MA 0x0018a000 (unnamed; slot 8): the unit's current weapon group (its
// loadout's +0x98, after the loadout's selection is refreshed); null without
// a loadout.
engine::MoeEntity* MAAIBrain_weaponGroup(engine::MoeAIBrainRoot* brain);
// MA 0x0018b990 MAAIBrain::GetScriptedAttackTarget
MACorporal* MAAIBrain_getScriptedAttackTarget(engine::MoeAIBrainRoot* brain);
// MA 0x0018b610 MAAIBrain::FireAtTarget(muzzle, aim, weaponGroup, target)
void MAAIBrain_fireAtTarget(engine::MoeAIBrainRoot* brain, const Vec3& muzzle, const Vec3& aim,
                            engine::MoeEntity* weaponGroup, MACorporal* target);
// MA 0x0018b7f0 (unnamed; OpenMA: MAAIBrain::FireFrom)(from, aim, weaponGroup,
// target)
void MAAIBrain_fireFrom(engine::MoeAIBrainRoot* brain, const Vec3& from, const Vec3& aim,
                        engine::MoeEntity* weaponGroup, MACorporal* target);
// MA 0x00132be0 MAPathDB::GetGraph(index): 0 the mech map, 1 the road map.
engine::MoePathGraph* MAPathDB_getGraph(engine::MoeEntity* pathDb, std::int32_t index);

// --- G13: the squad's orders -------------------------------------------------------------------
// MAAIGroup (constructor MA 0x00126980, unit G13) +0x9c: the active event's
// behaviour.
engine::MoeEntity* MAAIGroup_behavior(engine::MoeEntity* group);
// MADefend and MAFollow (constructors MA 0x00124dc0, 0x00124780, unit G13)
// +0x98 and +0x9c: the entity defended or followed and the radius.
std::uint32_t MABehavior_entityUid(engine::MoeEntity* behavior);
float MABehavior_radius(engine::MoeEntity* behavior);

// --- G43: the weapon groups' aiming helpers ----------------------------------------------------
// MA 0x00114310 (unnamed; OpenMA: IsWithinRange)(target, shooter, radius,
// flat): the bodies' distance at most `radius` (`flat`: horizontally); false
// without bodies.
bool isWithinRange(MACorporal* target, MACorporal* shooter, float radius, bool flat);
// MA 0x001143b0 (unnamed; OpenMA: IsWithinArc)(target, shooter, degrees)
bool isWithinArc(MACorporal* target, MACorporal* shooter, float degrees);
// MA 0x00114100 (unnamed; OpenMA: HeadingOf)(v): Math::Atan2(v.x, v.z).
X87 headingOf(const Vec3& v);
// MA 0x00114070 (unnamed; OpenMA: AngleBetween)(a, b): the difference of two
// headings wrapped to [-180, 180].
X87 angleBetween(float a, float b);
// MA 0x00115270 (unnamed; OpenMA: ToNodeFrame)(dir, node): `dir` in the
// node's frame (the inverse of its world rotation). Neutral: `dir`.
Vec3 toNodeFrame(const Vec3& dir, engine::SceneNode* node);
// MA 0x00114b40 MAWpnGrp::HasLineOfFire(from, to, shooter, target, flags)
bool MAWpnGrp_hasLineOfFire(const Vec3& from, const Vec3& to, MACorporal* shooter, MACorporal* target,
                            std::int32_t flags);
// MA 0x00115200 MAWpnGrp::IsTargetCloaked(shooter, target, attacking)
bool MAWpnGrp_isTargetCloaked(MACorporal* shooter, MACorporal* target, bool attacking);
// MA 0x001144d0 (unnamed; OpenMA: IsWithinEvasionArc)(unit, target, degrees)
bool isWithinEvasionArc(MACorporal* unit, MACorporal* target, float degrees);
// MA 0x00115300 MAWpnGrp::SelectTarget (a low confidence name; here a probe
// of the space along `probe`). The original's arguments are (unit, probe by
// value, out record, a = 1.0f, b = 0) in that order (MA 0x001a77d5-0x001a7821);
// OpenMA passes the record's +0x20 as `hitDistance` last. True when it hits
// something.
bool MAWpnGrp_selectTarget(MACorporal* unit, const Vec3& probe, float a, std::int32_t b, float* hitDistance);
// MAWpnGrp (constructor MA 0x001132f0) +0xb9: the group fires from the
// unit's body.
bool MAWpnGrp_firesFromBody(engine::MoeEntity* group);
// MA 0x00114730 MAWpnGrp::EvaluateTarget(shooter, toTarget, out): true when
// the way is blocked (OpenMA reading; the result record is not used here).
bool MAWpnGrp_evaluateTarget(MACorporal* shooter, const Vec3& toTarget);
// MA 0x00113630 (unnamed; OpenMA: MAWpnGrp::GetBarrel): the group's MABarrel
// (+0x10; it asks IsKindOf(MABarrel) and drops the answer).
engine::MoeEntity* MAWpnGrp_barrel(engine::MoeEntity* group);
// MA 0x00113770 (unnamed; OpenMA: MAWpnGrp::UpdateBarrel): the group's barrel
// node, kept at +0xb4.
engine::SceneNode* MAWpnGrp_updateBarrel(engine::MoeEntity* group);
// MAWpnGrp (constructor MA 0x001132f0, unit G43) +0xa8: the group's index in
// the loadout.
std::int32_t MAWpnGrp_index(engine::MoeEntity* group);

// --- G08: weapons -----------------------------------------------------------------------------
// MAWeaponLoadout (constructor MA 0x000c50b0, unit G08) +0x98: the current
// weapon group.
engine::MoeEntity* MAWeaponLoadout_currentGroup(engine::MoeEntity* loadout);
// MABarrel (constructor MA 0x0010bde0, unit G08) +0xf8: its range.
float MABarrel_range(engine::MoeEntity* barrel);
// MA 0x000c65a0 MAWeaponLoadout::FireClass(aim, cls, a, target, b, scale, c)
void MAWeaponLoadout_fireClass(engine::MoeEntity* loadout, const Vec3& aim, std::int32_t cls, std::int32_t a,
                               MACorporal* target, std::int32_t b, float scale, bool c);
// MA 0x000c66a0 MAWeaponLoadout::SetClassEffects(group, mode, firing, scale)
void MAWeaponLoadout_setClassEffects(engine::MoeEntity* loadout, std::int32_t group, std::int32_t mode,
                                     bool firing, float scale);

// --- G10: the units' fields --------------------------------------------------------------------
// MAFlyer (constructor MA 0x001115f0). The attribute names are those of its
// schema (MA 0x00111400, "Flyer AI"); their offsets follow the schema's order
// and their use (inferred until unit G10 lands).
float MAFlyer_defaultHeight(engine::MoeEntity* flyer);      // +0x3c8 Default Height
bool MAFlyer_isDropShip(engine::MoeEntity* flyer);          // +0x3cc Is DropShip
bool MAFlyer_slowToFire(engine::MoeEntity* flyer);          // +0x3ce Slow To Fire
float MAFlyer_maxFireSpeed(engine::MoeEntity* flyer);       // +0x3d0 Max Fire Speed (percent)
float MAFlyer_minTimeAtFireSpeed(engine::MoeEntity* flyer); // +0x3d4 Min Time At Fire Speed
bool MAFlyer_field445(engine::MoeEntity* flyer);            // +0x445
bool MAFlyer_field446(engine::MoeEntity* flyer);            // +0x446
bool MAFlyer_field447(engine::MoeEntity* flyer);            // +0x447

// MATurret (constructor MA 0x001381b0): its two embedded bodies, the
// turret's (yaw) and the barrel's (pitch), their nodes and its attributes
// (names from MATurret::GetAttribute, MA 0x00138620).
engine::MoePhysicsBody* MATurret_turretBody(engine::MoeEntity* turret); // +0x398
engine::SceneNode* MATurret_turretNode(engine::MoeEntity* turret);      // +0x60c
engine::MoePhysicsBody* MATurret_barrelBody(engine::MoeEntity* turret); // +0x610
engine::SceneNode* MATurret_barrelNode(engine::MoeEntity* turret);      // +0x884
float MATurret_turretArc(engine::MoeEntity* turret);                    // +0x88c Turret Arc (Firing Arc)
float MATurret_engagementRadius(engine::MoeEntity* turret);             // +0x890 Engagement Radius
float MATurret_targetingArc(engine::MoeEntity* turret);                 // +0x894 Targeting Arc
float MATurret_barrelArc(engine::MoeEntity* turret);                    // +0x898 Barrel Arc
std::uint32_t MATurret_targetingTimeMs(engine::MoeEntity* turret);      // +0x89c Targeting Time
std::uint32_t MATurret_disengageTimeMs(engine::MoeEntity* turret);      // +0x8a0 Disengage Time
float MATurret_maxPitch(engine::MoeEntity* turret);                     // +0x8a4 Max Pitch
float MATurret_minPitch(engine::MoeEntity* turret);                     // +0x8a8 Min Pitch

// MATank (constructor MA 0x001399e0): its turret's and barrel's bodies and
// nodes and its attributes (names from its GetAttribute, MA 0x00139bd0).
engine::MoePhysicsBody* MATank_turretBody(engine::MoeEntity* tank); // +0x3b0
engine::SceneNode* MATank_turretNode(engine::MoeEntity* tank);      // +0x624
float MATank_turretArc(engine::MoeEntity* tank);                    // +0x628 Turret Arc
engine::MoePhysicsBody* MATank_barrelBody(engine::MoeEntity* tank); // +0x62c
engine::SceneNode* MATank_barrelNode(engine::MoeEntity* tank);      // +0x8a0
float MATank_firingArc(engine::MoeEntity* tank);                    // +0x398 Firing Arc
bool MATank_slowToFire(engine::MoeEntity* tank);                    // +0x39c Slow To Fire
float MATank_maxFireSpeed(engine::MoeEntity* tank);                 // +0x3a0 Max Fire Speed (percent)
float MATank_minTimeAtFireSpeed(engine::MoeEntity* tank);           // +0x3a4 Min Time At Fire Speed
float MATank_evasionArc(engine::MoeEntity* tank);                   // +0x3a8 Evasion Arc
bool MATank_evadeOnlyWhenShot(engine::MoeEntity* tank);             // +0x3ac Evade Only When Shot

// --- G05: the target mech ---------------------------------------------------------------------
// MAMech (constructor MA 0x000f3cd0) +0x4b0 and +0x2b0: when the first is
// set, the second is added to the mech's heading (its torso's turn, by its
// use).
std::int32_t MAMech_field4b0(engine::MoeEntity* mech);
float MAMech_field2b0(engine::MoeEntity* mech);

// --- G08: the barrel and the loadout's effects -------------------------------------------------
// MA 0x0010a330 (unnamed; OpenMA: MABarrel::CanFire)(a, b)
bool MABarrel_canFire(engine::MoeEntity* barrel, bool a, bool b);
// MA 0x000c5060 (unnamed; OpenMA: MAWeaponLoadout::FireEffectOnly)(group, a,
// mode, scale): MAWpnGrp::FireEffectOnly(a, mode, scale) on `group`.
void MAWeaponLoadout_fireEffectOnly(engine::MoeEntity* loadout, engine::MoeEntity* group, std::int32_t a,
                                    std::int32_t mode, float scale);

} // namespace ma::game::g42_pending
