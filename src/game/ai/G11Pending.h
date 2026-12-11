#pragma once

// Unit G11's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.
// The objects of classes not ported yet are entities (engine::MoeEntity) or
// opaque pointers.

#include "core/Math.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeAIState;
class MoeEntity;
class MoePathNode;
} // namespace ma::engine

namespace ma::game {

class MAAIBrain;
// Unit G12: the steering helper every brain embeds at +0x2c (0x58 bytes,
// MA 0x0019e450 constructs it): the move mode (+0x00), the target point and
// the previous one (+0x10, +0x1c), the unit's half extents (+0x38, +0x3c),
// the kind flags (+0x40..+0x45) and the brain, body and unit (+0x48..+0x50).
class MAAISteering;

// The steering parameters the brains' MoveTo builds on the stack for MA
// 0x0019fbf0 (12 bytes): a float the flyers fill (0 elsewhere), the
// throttle percent, the face flag and the jump flag.
struct AISteerParams {
    float field0 = 0.0f;          // +0x00 (the flyers' climb throttle; meaning inferred)
    float throttlePercent = 0.0f; // +0x04
    bool face = false;            // +0x08
    bool jump = false;            // +0x09
};

// What MAWpnGrp::SelectTarget (MA 0x00115300) answers for a probe: the
// entity hit (null for the ground), the point, the flags (bit 3: the
// terrain was hit) and the distance along the probe.
struct AIProbeHit {
    engine::MoeEntity* entity = nullptr; // +0x00
    Vec3 point;                          // +0x04
    std::uint8_t flags = 0;              // +0x1c
    float distance = 0.0f;               // +0x20
};

namespace g11_pending {

// --- G05: MAMech --------------------------------------------------------------------------------
// MAMech +0x4bc (constructor MA 0x000f3cd0): the mech's state (0x13, 0x14
// the evasive states, 0x16 destroyed); 0 while pending.
std::int32_t MAMech_state(const engine::MoeEntity* mech);
// MAMech +0x50c: the jump jets' fuel, seconds; 0 while pending.
float MAMech_jumpFuel(const engine::MoeEntity* mech);
// MAMech +0x520: the jump jets' horizontal speed; 0 while pending.
float MAMech_jumpSpeed(const engine::MoeEntity* mech);
// MAMech +0x524: the jump's climb rate (read by MAMechAIBrain::Attach,
// written by its MoveTo); 0 while pending.
float MAMech_jumpClimb(const engine::MoeEntity* mech);
void MAMech_setJumpClimb(engine::MoeEntity* mech, float value);
// MAMech +0x568: the highest obstacle the jump jets clear; 0 while pending.
float MAMech_maxJumpHeight(const engine::MoeEntity* mech);
// MAMech +0x588: Min Weapon Change Time, seconds; 0 while pending.
float MAMech_minWeaponChangeTime(const engine::MoeEntity* mech);
// MAMech +0x35c: the torso's turn rate added to the body's; 0 while pending.
float MAMech_torsoTurnRate(const engine::MoeEntity* mech);
// MAMech +0x7c8: the walk percentage (the throttle of a plain walk); 0
// while pending.
float MAMech_walkPercent(const engine::MoeEntity* mech);
// MA 0x000eeef0 (unnamed; MAMech::GetAnimationIndex): 0 while pending.
std::int32_t MAMech_animationIndex(const engine::MoeEntity* mech);
// MA 0x000f09f0 MAMech::GetTorsoTwist: 0 while pending.
X87 MAMech_torsoTwist(const engine::MoeEntity* mech);
// MA 0x000f1110 MAMech::ComputeJumpReference(a, b): 0 while pending.
X87 MAMech_computeJumpReference(engine::MoeEntity* mech, float a, std::int32_t b);
// MA 0x000ef110 (unnamed; the jump jets' control)(on, forward, side).
void MAMech_jumpJetControl(engine::MoeEntity* mech, bool on, float forward, float side);
// MA 0x000eecd0 (unnamed; the run flag)(running).
void MAMech_setRunning(engine::MoeEntity* mech, bool running);

// --- G10: the other units ------------------------------------------------------------------------
// MAPerson +0x3f0 (constructor MA 0x00110640): Is Soldier; false while pending.
bool MAPerson_isSoldier(const engine::MoeEntity* person);
// MAFlyer +0x3ac, +0x3cc, +0x3cd, +0x445, +0x447 (constructor MA 0x001115f0):
// the kind and state bytes the flyer brain reads (+0x3ac Is Plane, +0x3cc
// Is DropShip, +0x3cd Is Helicopter; +0x445 and +0x447 meaning not known);
// false while pending.
bool MAFlyer_byte(const engine::MoeEntity* flyer, std::uint32_t offset);
// MATurret +0x888 (constructor MA 0x001381b0): the spotlight; false while
// pending.
bool MATurret_hasSpotlight(const engine::MoeEntity* turret);

// --- G08: the weapon loadout ---------------------------------------------------------------------
// MAWeaponLoadout +0x98 (MACorporal +0xbc's child): the selected weapon
// group; null while pending.
engine::MoeEntity* MAWeaponLoadout_selectedGroup(const engine::MoeEntity* loadout);
// MA 0x000c5120: whether the loadout has weapon groups; 0 while pending.
std::int32_t MAWeaponLoadout_groupCount(engine::MoeEntity* loadout);
// MA 0x000c51d0: the first weapon group; null while pending.
engine::MoeEntity* MAWeaponLoadout_firstGroup(engine::MoeEntity* loadout);
// MA 0x000c5200: the group after `group`; null while pending.
engine::MoeEntity* MAWeaponLoadout_nextGroup(engine::MoeEntity* loadout, engine::MoeEntity* group);
// MA 0x000c5150: `group` selected.
void MAWeaponLoadout_selectGroup(engine::MoeEntity* loadout, engine::MoeEntity* group);
// MA 0x000c6440: a group chosen when none is selected; null while pending.
engine::MoeEntity* MAWeaponLoadout_defaultGroup(engine::MoeEntity* loadout);
// MA 0x000c5f40(arg).
void MAWeaponLoadout_c5f40(engine::MoeEntity* loadout, std::int32_t arg);
// MA 0x000c65a0 MAWeaponLoadout::FireClass(aim, weaponClass, chargeState,
// target, direction, scale, flag): whether a shot left; false while pending.
bool MAWeaponLoadout_fireClass(engine::MoeEntity* loadout, const Vec3& aim, std::int32_t weaponClass,
                               std::int32_t chargeState, engine::MoeEntity* target, const Vec3& direction,
                               float scale, std::int32_t flag);
// MA 0x0010a330(a, b) on a group's barrel; false while pending.
bool MABarrel_10a330(engine::MoeEntity* barrel, std::int32_t a, std::int32_t b);

// --- G43: weapon groups and their helpers -------------------------------------------------------
// MA 0x00113630 (unnamed; MAWpnGrp's barrel, +0x10): null while pending.
engine::MoeEntity* MAWpnGrp_barrel(engine::MoeEntity* group);
// MA 0x00113770 (unnamed) on a group: null while pending.
engine::MoeEntity* MAWpnGrp_113770(engine::MoeEntity* group);
// MAWpnGrp +0xa8 (the weapon class), +0xb8 and +0xb9 (fire flags: direct,
// air miss); 0 and false while pending.
std::int32_t MAWpnGrp_weaponClass(const engine::MoeEntity* group);
bool MAWpnGrp_byte(const engine::MoeEntity* group, std::uint32_t offset);
// MABarrel fields (MA 0x00113630's answer): +0x140 the refire time (ms,
// unsigned), +0x9d and +0xbe the charge kinds, +0xa8 the charge (int),
// +0xa0 (int), +0xc8 and +0xcc (floats), +0xf8 the range, +0x114 (int);
// 0 and false while pending.
std::uint32_t MABarrel_refireMs(const engine::MoeEntity* barrel);
bool MABarrel_byte(const engine::MoeEntity* barrel, std::uint32_t offset);
std::int32_t MABarrel_int(const engine::MoeEntity* barrel, std::uint32_t offset);
float MABarrel_float(const engine::MoeEntity* barrel, std::uint32_t offset);
// MA 0x00114070 (unnamed; the signed difference between two headings,
// degrees): 0 while pending.
X87 angleDifference(float a, float b);
// MA 0x00114120 (unnamed; whether b lies within `radius` of a): false while
// pending.
bool withinDistance(const Vec3& a, const Vec3& b, float radius);
// MA 0x00114160 (unnamed; the linked road node that leads most nearly along
// `direction`, not back to `previous`, and the cosine in *dot): null while
// pending.
engine::MoePathNode* nextNodeAlong(engine::MoePathNode* node, const Vec3& direction, float* dot,
                                   engine::MoePathNode* previous);
// MA 0x00114310 (unnamed; whether `target` lies inside `unit`'s radius):
// false while pending.
bool isInsideRadius(engine::MoeEntity* target, engine::MoeEntity* unit, float radius, std::int32_t flag);
// MA 0x00114c40 MAWpnGrp::AimAtEntity(out, shooter, from, target, group,
// lead, flag): the aim direction; (0, 0, 0) while pending.
Vec3 MAWpnGrp_aimAtEntity(engine::MoeEntity* shooter, const Vec3& from, engine::MoeEntity* target,
                          engine::MoeEntity* group, float lead, std::int32_t flag);
// MA 0x00114f90 MAWpnGrp::AimAtPoint(out, shooter, from, point, group, lead,
// flag): (0, 0, 0) while pending.
Vec3 MAWpnGrp_aimAtPoint(engine::MoeEntity* shooter, const Vec3& from, const Vec3& point,
                         engine::MoeEntity* group, float lead, std::int32_t flag);
// MA 0x00114b40 MAWpnGrp::HasLineOfFire(from, to, shooter, a, b): false
// while pending.
bool MAWpnGrp_hasLineOfFire(const Vec3& from, const Vec3& to, engine::MoeEntity* shooter, std::int32_t a,
                            std::int32_t b);
// MA 0x00115300 MAWpnGrp::SelectTarget(unit, probe, hit, radius, flag):
// whether the probe from the unit met something; false while pending.
bool MAWpnGrp_selectTarget(engine::MoeEntity* unit, const Vec3& probe, AIProbeHit& hit, float radius,
                           std::int32_t flag);

// --- G12 and G42: the AI states and the steering helper -----------------------------------------
// MA 0x0019e450 (the helper's constructor): null while pending (the brains
// then steer nothing).
MAAISteering* AISteering_create();
void AISteering_destroy(MAAISteering* steering);
// MA 0x0019e440 (the helper's move mode).
void AISteering_setMode(MAAISteering* steering, std::int32_t mode);
// MA 0x0019eb20 (the helper bound to its brain): true while pending, so
// that the brain still attaches.
bool AISteering_attach(MAAISteering* steering, MAAIBrain* brain);
// MA 0x0019e3c0 (the helper's target point).
void AISteering_setTarget(MAAISteering* steering, const Vec3& point);
// MA 0x0019fbf0 (the helper steers the body): `out` unchanged while pending.
void AISteering_steer(MAAISteering* steering, Vec3& out, const AISteerParams& params);
// The helper's +0x38 and +0x3c (brain +0x64, +0x68): the unit's half length
// and half width; 0 while pending.
float AISteering_halfLength(const MAAISteering* steering);
float AISteering_halfWidth(const MAAISteering* steering);
// The helper's +0x54 (brain +0x80): the entity it steers around (the flyer
// climbs over it); null while pending.
engine::MoeEntity* AISteering_obstacle(const MAAISteering* steering);

// The states' constructors (each 0x34 bytes from the "Moe\AIState" heap in
// the original): null while pending, and the brains add no state then.
std::unique_ptr<engine::MoeAIState> MAMechPatrolState_create();            // MA 0x0019c0b0
std::unique_ptr<engine::MoeAIState> MAMechDefendState_create();            // MA 0x0019bfd0
std::unique_ptr<engine::MoeAIState> MAMechFollowState_create();            // MA 0x0019c070
std::unique_ptr<engine::MoeAIState> MAMechAttackState_create();            // MA 0x0019c130
std::unique_ptr<engine::MoeAIState> MAPersonWalkingState_create();         // MA 0x0019fd00
std::unique_ptr<engine::MoeAIState> MAPersonFleeState_create();            // MA 0x0019fd80
std::unique_ptr<engine::MoeAIState> MAPersonPatrolState_create();          // MA 0x0019fdd0
std::unique_ptr<engine::MoeAIState> MAPersonDefendState_create();          // MA 0x0019fe70
std::unique_ptr<engine::MoeAIState> MAPersonFollowState_create();          // MA 0x0019ff00
std::unique_ptr<engine::MoeAIState> MAPersonAttackState_create();          // MA 0x001a02d0
std::unique_ptr<engine::MoeAIState> MAPersonBuildingAttackState_create();  // MA 0x001a0ad0
std::unique_ptr<engine::MoeAIState> MAFlyerPatrolState_create();           // MA 0x001a13a0
std::unique_ptr<engine::MoeAIState> MAFlyerDefendState_create();           // MA 0x001a1480
std::unique_ptr<engine::MoeAIState> MAFlyerFollowState_create();           // MA 0x001a15c0
std::unique_ptr<engine::MoeAIState> MAFlyerDropshipLandingState_create();  // MA 0x001a1640
std::unique_ptr<engine::MoeAIState> MAFlyerAttackState_create();           // MA 0x001a1710
std::unique_ptr<engine::MoeAIState> MATurretPatrolState_create();          // MA 0x001a4fe0
std::unique_ptr<engine::MoeAIState> MATurretSpotlightPatrolState_create(); // MA 0x001a5240
std::unique_ptr<engine::MoeAIState> MATurretAttackState_create();          // MA 0x001a52f0
std::unique_ptr<engine::MoeAIState> MATurretSpotlightState_create();       // MA 0x001a5ac0
std::unique_ptr<engine::MoeAIState> MATankPatrolState_create();            // MA 0x001a60b0
std::unique_ptr<engine::MoeAIState> MATankDefendState_create();            // MA 0x001a6170
std::unique_ptr<engine::MoeAIState> MATankFollowState_create();            // MA 0x001a62e0
std::unique_ptr<engine::MoeAIState> MATankAttackState_create();            // MA 0x001a6490
std::unique_ptr<engine::MoeAIState> MAVehicleDrivingState_create();        // MA 0x001a80c0
std::unique_ptr<engine::MoeAIState> MAVehicleFollowState_create();         // MA 0x001a80f0

// --- G13: the AI groups, behaviours and waypoints -----------------------------------------------
// MAAIGroup +0x98 (the active event), +0x9c (its behaviour), +0xa0 (the
// behaviour changed) (constructor of unit G13); null and false while
// pending.
engine::MoeEntity* MAAIGroup_event(const engine::MoeEntity* group);
engine::MoeEntity* MAAIGroup_behaviour(const engine::MoeEntity* group);
bool MAAIGroup_changed(const engine::MoeEntity* group);
void MAAIGroup_setChanged(engine::MoeEntity* group, bool changed);
// MAAttack +0x98 (Attack Entity UID), +0x9c (Attack Set UID), +0xa0 (Player
// Timeout, seconds), +0xa4 (Player Priority); 0 while pending.
std::uint32_t MAAttack_entityUid(const engine::MoeEntity* attack);
std::uint32_t MAAttack_setUid(const engine::MoeEntity* attack);
void MAAttack_setSetUid(engine::MoeEntity* attack, std::uint32_t uid);
float MAAttack_playerTimeout(const engine::MoeEntity* attack);
std::int32_t MAAttack_playerPriority(const engine::MoeEntity* attack);
// MAWaypointGroup +0xa0 (running) and +0xa4 (the current waypoint); false
// and null while pending.
bool MAWaypointGroup_running(const engine::MoeEntity* group);
void MAWaypointGroup_setRunning(engine::MoeEntity* group, bool running);
engine::MoeEntity* MAWaypointGroup_current(const engine::MoeEntity* group);
// MA 0x00177110 (unnamed; the group's next waypoint): false while pending.
bool MAWaypointGroup_advance(engine::MoeEntity* group);
// MAWaypoint +0xb0 (its node's position), +0xd8 (Pause Time), +0xdc
// (Speed), +0xe0 (Jump); slot 24 (+0x60) the point to steer to. Zero while
// pending.
Vec3 MAWaypoint_position(const engine::MoeEntity* waypoint);
Vec3 MAWaypoint_steerPoint(engine::MoeEntity* waypoint);
float MAWaypoint_pauseTime(const engine::MoeEntity* waypoint);
float MAWaypoint_speed(const engine::MoeEntity* waypoint);
bool MAWaypoint_jump(const engine::MoeEntity* waypoint);

// --- G09: projectiles -----------------------------------------------------------------------------
// MAProjectile +0x1e4 (a guided shot), +0x218 (the damage, unsigned), +0x228
// (the attacker's UID); 0 while pending.
bool MAProjectile_guided(const engine::MoeEntity* projectile);
std::uint32_t MAProjectile_damage(const engine::MoeEntity* projectile);
std::uint32_t MAProjectile_attackerUid(const engine::MoeEntity* projectile);

// --- G17: the terrain -------------------------------------------------------------------------------
// MA 0x000de970 MATerrain::GetHeightXZ(x, z): 0 while pending.
X87 MATerrain_heightXZ(float x, float z);

} // namespace g11_pending
} // namespace ma::game
