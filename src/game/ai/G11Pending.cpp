#include "game/ai/G11Pending.h"

#include "core/Pending.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/moe/MoeEntity.h"

namespace ma::game::g11_pending {

using engine::MoeAIState;
using engine::MoeEntity;

// --- G05 -----------------------------------------------------------------------------------------

std::int32_t MAMech_state(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (state)");
    return 0;
}

float MAMech_jumpFuel(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (jump fuel)");
    return 0.0f;
}

float MAMech_jumpSpeed(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x520 (jump speed)");
    return 0.0f;
}

float MAMech_jumpClimb(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x524 (jump climb)");
    return 0.0f;
}

void MAMech_setJumpClimb(MoeEntity* /*mech*/, float /*value*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x524 (jump climb), written");
}

float MAMech_maxJumpHeight(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x568 (jump height)");
    return 0.0f;
}

float MAMech_minWeaponChangeTime(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x588 (Min Weapon Change Time)");
    return 0.0f;
}

float MAMech_torsoTurnRate(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x35c (torso turn rate)");
    return 0.0f;
}

float MAMech_walkPercent(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x7c8 (walk percentage)");
    return 0.0f;
}

std::int32_t MAMech_animationIndex(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000eeef0, "MAMech::GetAnimationIndex");
    return 0;
}

X87 MAMech_torsoTwist(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f09f0, "MAMech::GetTorsoTwist");
    return 0.0;
}

X87 MAMech_computeJumpReference(MoeEntity* /*mech*/, float /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x000f1110, "MAMech::ComputeJumpReference");
    return 0.0;
}

void MAMech_jumpJetControl(MoeEntity* /*mech*/, bool /*on*/, float /*forward*/, float /*side*/) {
    MA_PENDING(0x000ef110, "MAMech jump jet control");
}

void MAMech_setRunning(MoeEntity* /*mech*/, bool /*running*/) {
    MA_PENDING(0x000eecd0, "MAMech run flag");
}

// --- G10 -----------------------------------------------------------------------------------------

bool MAPerson_isSoldier(const MoeEntity* /*person*/) {
    MA_PENDING(0x00110640, "MAPerson +0x3f0 (Is Soldier)");
    return false;
}

bool MAFlyer_byte(const MoeEntity* /*flyer*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x001115f0, "MAFlyer kind and state bytes");
    return false;
}

bool MATurret_hasSpotlight(const MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x888 (spotlight)");
    return false;
}

// --- G08 -----------------------------------------------------------------------------------------

MoeEntity* MAWeaponLoadout_selectedGroup(const MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c5150, "MAWeaponLoadout +0x98 (selected group)");
    return nullptr;
}

std::int32_t MAWeaponLoadout_groupCount(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c5120, "MAWeaponLoadout group count");
    return 0;
}

MoeEntity* MAWeaponLoadout_firstGroup(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c51d0, "MAWeaponLoadout first group");
    return nullptr;
}

MoeEntity* MAWeaponLoadout_nextGroup(MoeEntity* /*loadout*/, MoeEntity* /*group*/) {
    MA_PENDING(0x000c5200, "MAWeaponLoadout next group");
    return nullptr;
}

void MAWeaponLoadout_selectGroup(MoeEntity* /*loadout*/, MoeEntity* /*group*/) {
    MA_PENDING(0x000c5150, "MAWeaponLoadout select group");
}

MoeEntity* MAWeaponLoadout_defaultGroup(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c6440, "MAWeaponLoadout default group");
    return nullptr;
}

void MAWeaponLoadout_c5f40(MoeEntity* /*loadout*/, std::int32_t /*arg*/) {
    MA_PENDING(0x000c5f40, "MAWeaponLoadout 0x000c5f40");
}

bool MAWeaponLoadout_fireClass(MoeEntity* /*loadout*/, const Vec3& /*aim*/, std::int32_t /*weaponClass*/,
                               std::int32_t /*chargeState*/, MoeEntity* /*target*/, const Vec3& /*direction*/,
                               float /*scale*/, std::int32_t /*flag*/) {
    MA_PENDING(0x000c65a0, "MAWeaponLoadout::FireClass");
    return false;
}

bool MABarrel_10a330(MoeEntity* /*barrel*/, std::int32_t /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x0010a330, "MABarrel 0x0010a330");
    return false;
}

// --- G43 -----------------------------------------------------------------------------------------

MoeEntity* MAWpnGrp_barrel(MoeEntity* /*group*/) {
    MA_PENDING(0x00113630, "MAWpnGrp barrel (+0x10)");
    return nullptr;
}

MoeEntity* MAWpnGrp_113770(MoeEntity* /*group*/) {
    MA_PENDING(0x00113770, "MAWpnGrp 0x00113770");
    return nullptr;
}

std::int32_t MAWpnGrp_weaponClass(const MoeEntity* /*group*/) {
    MA_PENDING(0x00113630, "MAWpnGrp +0xa8 (weapon class)");
    return 0;
}

bool MAWpnGrp_byte(const MoeEntity* /*group*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x00113630, "MAWpnGrp +0xb8/+0xb9 (fire flags)");
    return false;
}

std::uint32_t MABarrel_refireMs(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x00113630, "MABarrel +0x140 (refire ms)");
    return 0;
}

bool MABarrel_byte(const MoeEntity* /*barrel*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x00113630, "MABarrel charge kind bytes");
    return false;
}

std::int32_t MABarrel_int(const MoeEntity* /*barrel*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x00113630, "MABarrel int fields");
    return 0;
}

float MABarrel_float(const MoeEntity* /*barrel*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x00113630, "MABarrel float fields");
    return 0.0f;
}

X87 angleDifference(float /*a*/, float /*b*/) {
    MA_PENDING(0x00114070, "heading difference");
    return 0.0;
}

bool withinDistance(const Vec3& /*a*/, const Vec3& /*b*/, float /*radius*/) {
    MA_PENDING(0x00114120, "within distance");
    return false;
}

engine::MoePathNode* nextNodeAlong(engine::MoePathNode* /*node*/, const Vec3& /*direction*/, float* /*dot*/,
                                   engine::MoePathNode* /*previous*/) {
    MA_PENDING(0x00114160, "next road node along a direction");
    return nullptr;
}

bool isInsideRadius(MoeEntity* /*target*/, MoeEntity* /*unit*/, float /*radius*/, std::int32_t /*flag*/) {
    MA_PENDING(0x00114310, "inside the unit's radius");
    return false;
}

Vec3 MAWpnGrp_aimAtEntity(MoeEntity* /*shooter*/, const Vec3& /*from*/, MoeEntity* /*target*/,
                          MoeEntity* /*group*/, float /*lead*/, std::int32_t /*flag*/) {
    MA_PENDING(0x00114c40, "MAWpnGrp::AimAtEntity");
    return {};
}

Vec3 MAWpnGrp_aimAtPoint(MoeEntity* /*shooter*/, const Vec3& /*from*/, const Vec3& /*point*/,
                         MoeEntity* /*group*/, float /*lead*/, std::int32_t /*flag*/) {
    MA_PENDING(0x00114f90, "MAWpnGrp::AimAtPoint");
    return {};
}

bool MAWpnGrp_hasLineOfFire(const Vec3& /*from*/, const Vec3& /*to*/, MoeEntity* /*shooter*/,
                            std::int32_t /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x00114b40, "MAWpnGrp::HasLineOfFire");
    return false;
}

bool MAWpnGrp_selectTarget(MoeEntity* /*unit*/, const Vec3& /*probe*/, AIProbeHit& /*hit*/, float /*radius*/,
                           std::int32_t /*flag*/) {
    MA_PENDING(0x00115300, "MAWpnGrp::SelectTarget");
    return false;
}

// --- G12 and G42 ---------------------------------------------------------------------------------

MAAISteering* AISteering_create() {
    MA_PENDING(0x0019e450, "AI steering helper (constructor)");
    return nullptr;
}

void AISteering_destroy(MAAISteering* /*steering*/) {}

void AISteering_setMode(MAAISteering* /*steering*/, std::int32_t /*mode*/) {
    MA_PENDING(0x0019e440, "AI steering helper: move mode");
}

bool AISteering_attach(MAAISteering* /*steering*/, MAAIBrain* /*brain*/) {
    MA_PENDING(0x0019eb20, "AI steering helper: attach");
    return true;
}

void AISteering_setTarget(MAAISteering* /*steering*/, const Vec3& /*point*/) {
    MA_PENDING(0x0019e3c0, "AI steering helper: target point");
}

void AISteering_steer(MAAISteering* /*steering*/, Vec3& /*out*/, const AISteerParams& /*params*/) {
    MA_PENDING(0x0019fbf0, "AI steering helper: steer");
}

float AISteering_halfLength(const MAAISteering* /*steering*/) {
    MA_PENDING(0x0019eb20, "AI steering helper +0x38 (half length)");
    return 0.0f;
}

float AISteering_halfWidth(const MAAISteering* /*steering*/) {
    MA_PENDING(0x0019eb20, "AI steering helper +0x3c (half width)");
    return 0.0f;
}

MoeEntity* AISteering_obstacle(const MAAISteering* /*steering*/) {
    MA_PENDING(0x0019e450, "AI steering helper +0x54 (obstacle)");
    return nullptr;
}

#define MA_G11_STATE_STUB(name, address)                                                                     \
    std::unique_ptr<MoeAIState> name##_create() {                                                            \
        MA_PENDING(address, #name "::" #name);                                                               \
        return nullptr;                                                                                      \
    }

MA_G11_STATE_STUB(MAMechPatrolState, 0x0019c0b0)
MA_G11_STATE_STUB(MAMechDefendState, 0x0019bfd0)
MA_G11_STATE_STUB(MAMechFollowState, 0x0019c070)
MA_G11_STATE_STUB(MAMechAttackState, 0x0019c130)
MA_G11_STATE_STUB(MAPersonWalkingState, 0x0019fd00)
MA_G11_STATE_STUB(MAPersonFleeState, 0x0019fd80)
MA_G11_STATE_STUB(MAPersonPatrolState, 0x0019fdd0)
MA_G11_STATE_STUB(MAPersonDefendState, 0x0019fe70)
MA_G11_STATE_STUB(MAPersonFollowState, 0x0019ff00)
MA_G11_STATE_STUB(MAPersonAttackState, 0x001a02d0)
MA_G11_STATE_STUB(MAPersonBuildingAttackState, 0x001a0ad0)
MA_G11_STATE_STUB(MAFlyerPatrolState, 0x001a13a0)
MA_G11_STATE_STUB(MAFlyerDefendState, 0x001a1480)
MA_G11_STATE_STUB(MAFlyerFollowState, 0x001a15c0)
MA_G11_STATE_STUB(MAFlyerDropshipLandingState, 0x001a1640)
MA_G11_STATE_STUB(MAFlyerAttackState, 0x001a1710)
MA_G11_STATE_STUB(MATurretPatrolState, 0x001a4fe0)
MA_G11_STATE_STUB(MATurretSpotlightPatrolState, 0x001a5240)
MA_G11_STATE_STUB(MATurretAttackState, 0x001a52f0)
MA_G11_STATE_STUB(MATurretSpotlightState, 0x001a5ac0)
MA_G11_STATE_STUB(MATankPatrolState, 0x001a60b0)
MA_G11_STATE_STUB(MATankDefendState, 0x001a6170)
MA_G11_STATE_STUB(MATankFollowState, 0x001a62e0)
MA_G11_STATE_STUB(MATankAttackState, 0x001a6490)
MA_G11_STATE_STUB(MAVehicleDrivingState, 0x001a80c0)
MA_G11_STATE_STUB(MAVehicleFollowState, 0x001a80f0)

#undef MA_G11_STATE_STUB

// --- G13 -----------------------------------------------------------------------------------------

MoeEntity* MAAIGroup_event(const MoeEntity* /*group*/) {
    MA_PENDING(0x00126a40, "MAAIGroup +0x98 (active event)");
    return nullptr;
}

MoeEntity* MAAIGroup_behaviour(const MoeEntity* /*group*/) {
    MA_PENDING(0x00126a40, "MAAIGroup +0x9c (behaviour)");
    return nullptr;
}

bool MAAIGroup_changed(const MoeEntity* /*group*/) {
    MA_PENDING(0x00126a40, "MAAIGroup +0xa0 (behaviour changed)");
    return false;
}

void MAAIGroup_setChanged(MoeEntity* /*group*/, bool /*changed*/) {
    MA_PENDING(0x00126a40, "MAAIGroup +0xa0 (behaviour changed), written");
}

std::uint32_t MAAttack_entityUid(const MoeEntity* /*attack*/) {
    MA_PENDING(0x00235810, "MAAttack +0x98 (Attack Entity)");
    return 0;
}

std::uint32_t MAAttack_setUid(const MoeEntity* /*attack*/) {
    MA_PENDING(0x00235810, "MAAttack +0x9c (Attack Set)");
    return 0;
}

void MAAttack_setSetUid(MoeEntity* /*attack*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00235810, "MAAttack +0x9c (Attack Set), written");
}

float MAAttack_playerTimeout(const MoeEntity* /*attack*/) {
    MA_PENDING(0x00235810, "MAAttack +0xa0 (Player Timeout)");
    return 0.0f;
}

std::int32_t MAAttack_playerPriority(const MoeEntity* /*attack*/) {
    MA_PENDING(0x00235810, "MAAttack +0xa4 (Player Priority)");
    return 0;
}

bool MAWaypointGroup_running(const MoeEntity* /*group*/) {
    MA_PENDING(0x00236370, "MAWaypointGroup +0xa0 (running)");
    return false;
}

void MAWaypointGroup_setRunning(MoeEntity* /*group*/, bool /*running*/) {
    MA_PENDING(0x00236370, "MAWaypointGroup +0xa0 (running), written");
}

MoeEntity* MAWaypointGroup_current(const MoeEntity* /*group*/) {
    MA_PENDING(0x00236370, "MAWaypointGroup +0xa4 (current waypoint)");
    return nullptr;
}

bool MAWaypointGroup_advance(MoeEntity* /*group*/) {
    MA_PENDING(0x00177110, "MAWaypointGroup next waypoint");
    return false;
}

Vec3 MAWaypoint_position(const MoeEntity* /*waypoint*/) {
    MA_PENDING(0x00236350, "MAWaypoint +0xb0 (position)");
    return {};
}

Vec3 MAWaypoint_steerPoint(MoeEntity* /*waypoint*/) {
    MA_PENDING(0x00236350, "MAWaypoint slot 24 (steer point)");
    return {};
}

float MAWaypoint_pauseTime(const MoeEntity* /*waypoint*/) {
    MA_PENDING(0x00236350, "MAWaypoint +0xd8 (Pause Time)");
    return 0.0f;
}

float MAWaypoint_speed(const MoeEntity* /*waypoint*/) {
    MA_PENDING(0x00236350, "MAWaypoint +0xdc (Speed)");
    return 0.0f;
}

bool MAWaypoint_jump(const MoeEntity* /*waypoint*/) {
    MA_PENDING(0x00236350, "MAWaypoint +0xe0 (Jump)");
    return false;
}

// --- G09 -----------------------------------------------------------------------------------------

bool MAProjectile_guided(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128e40, "MAProjectile +0x1e4");
    return false;
}

std::uint32_t MAProjectile_damage(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128e40, "MAProjectile +0x218 (damage)");
    return 0;
}

std::uint32_t MAProjectile_attackerUid(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128e40, "MAProjectile +0x228 (attacker)");
    return 0;
}

// --- G17 -----------------------------------------------------------------------------------------

X87 MATerrain_heightXZ(float /*x*/, float /*z*/) {
    MA_PENDING(0x000de970, "MATerrain::GetHeightXZ");
    return 0.0;
}

} // namespace ma::game::g11_pending
