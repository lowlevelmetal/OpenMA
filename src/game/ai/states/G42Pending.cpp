#include "game/ai/states/G42Pending.h"

#include "core/Pending.h"

#include <map>
#include <memory>

namespace ma::game::g42_pending {

using engine::MoeAIBrainRoot;
using engine::MoeEntity;

namespace {

std::map<const MoeAIBrainRoot*, std::unique_ptr<MAAIBrainFields>>& brainFields() {
    static std::map<const MoeAIBrainRoot*, std::unique_ptr<MAAIBrainFields>> fields;
    return fields;
}

} // namespace

// --- G11: the brain's fields -----------------------------------------------------------------

MAAIBrainFields& MAAIBrain_fields(MoeAIBrainRoot* brain) {
    MA_PENDING(0x0018a230, "MAAIBrain fields (+0x24..+0x1b0)");
    std::unique_ptr<MAAIBrainFields>& fields = brainFields()[brain];
    if (fields == nullptr)
        fields = std::make_unique<MAAIBrainFields>();
    return *fields;
}

void forgetBrainFields() {
    brainFields().clear();
}

// --- G11: the brain's functions ----------------------------------------------------------------

bool MAAIBrain_setMoveMode(MoeAIBrainRoot* /*brain*/, std::int32_t /*mode*/, std::int32_t /*arg*/) {
    MA_PENDING(0x0018bab0, "MAAIBrain::SetMoveMode");
    return false;
}

void MAAIBrain_applyLocomotion(MoeAIBrainRoot* /*brain*/, std::int32_t /*a*/, std::int32_t /*b*/,
                               float /*speed*/) {
    MA_PENDING(0x0018bba0, "MAAIBrain::ApplyLocomotion");
}

void MAFlyerAIBrain_setAltitude(MoeAIBrainRoot* /*brain*/, float /*height*/, bool /*a*/, bool /*b*/) {
    MA_PENDING(0x0018ce00, "FUN_0018ce00 (MAFlyerAIBrain::SetAltitude)");
}

MoeEntity* MAAIBrain_weaponGroup(MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a000, "FUN_0018a000 (MAAIBrain slot 8, the weapon group)");
    return nullptr;
}

MACorporal* MAAIBrain_getScriptedAttackTarget(MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018b990, "MAAIBrain::GetScriptedAttackTarget");
    return nullptr;
}

void MAAIBrain_fireAtTarget(MoeAIBrainRoot* /*brain*/, const Vec3& /*muzzle*/, const Vec3& /*aim*/,
                            MoeEntity* /*weaponGroup*/, MACorporal* /*target*/) {
    MA_PENDING(0x0018b610, "MAAIBrain::FireAtTarget");
}

void MAAIBrain_fireFrom(MoeAIBrainRoot* /*brain*/, const Vec3& /*from*/, const Vec3& /*aim*/,
                        MoeEntity* /*weaponGroup*/, MACorporal* /*target*/) {
    MA_PENDING(0x0018b7f0, "FUN_0018b7f0 (MAAIBrain::FireFrom)");
}

engine::MoePathGraph* MAPathDB_getGraph(MoeEntity* /*pathDb*/, std::int32_t /*index*/) {
    MA_PENDING(0x00132be0, "MAPathDB::GetGraph");
    return nullptr;
}

// --- G13 ---------------------------------------------------------------------------------------

MoeEntity* MAAIGroup_behavior(MoeEntity* /*group*/) {
    MA_PENDING(0x00126980, "MAAIGroup +0x9c (the active behaviour)");
    return nullptr;
}

std::uint32_t MABehavior_entityUid(MoeEntity* /*behavior*/) {
    MA_PENDING(0x00124dc0, "MADefend/MAFollow +0x98 (the entity's UID)");
    return 0;
}

float MABehavior_radius(MoeEntity* /*behavior*/) {
    MA_PENDING(0x00124dc0, "MADefend/MAFollow +0x9c (the radius)");
    return 0.0f;
}

// --- G43 ---------------------------------------------------------------------------------------

bool isWithinRange(MACorporal* /*target*/, MACorporal* /*shooter*/, float /*radius*/, bool /*flat*/) {
    MA_PENDING(0x00114310, "FUN_00114310 (IsWithinRange)");
    return false;
}

bool isWithinArc(MACorporal* /*target*/, MACorporal* /*shooter*/, float /*degrees*/) {
    MA_PENDING(0x001143b0, "FUN_001143b0 (IsWithinArc)");
    return false;
}

X87 headingOf(const Vec3& /*v*/) {
    MA_PENDING(0x00114100, "FUN_00114100 (HeadingOf)");
    return 0.0;
}

X87 angleBetween(float /*a*/, float /*b*/) {
    MA_PENDING(0x00114070, "FUN_00114070 (AngleBetween)");
    return 0.0;
}

Vec3 toNodeFrame(const Vec3& dir, engine::SceneNode* /*node*/) {
    MA_PENDING(0x00115270, "FUN_00115270 (ToNodeFrame)");
    return dir;
}

bool MAWpnGrp_hasLineOfFire(const Vec3& /*from*/, const Vec3& /*to*/, MACorporal* /*shooter*/,
                            MACorporal* /*target*/, std::int32_t /*flags*/) {
    MA_PENDING(0x00114b40, "MAWpnGrp::HasLineOfFire");
    return false;
}

bool MAWpnGrp_isTargetCloaked(MACorporal* /*shooter*/, MACorporal* /*target*/, bool /*attacking*/) {
    MA_PENDING(0x00115200, "MAWpnGrp::IsTargetCloaked");
    return false;
}

bool isWithinEvasionArc(MACorporal* /*unit*/, MACorporal* /*target*/, float /*degrees*/) {
    MA_PENDING(0x001144d0, "FUN_001144d0 (IsWithinEvasionArc)");
    return false;
}

bool MAWpnGrp_selectTarget(MACorporal* /*unit*/, const Vec3& /*probe*/, float /*a*/, std::int32_t /*b*/,
                           float* /*hitDistance*/) {
    MA_PENDING(0x00115300, "MAWpnGrp::SelectTarget");
    return false;
}

bool MAWpnGrp_firesFromBody(MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xb9");
    return false;
}

bool MAWpnGrp_evaluateTarget(MACorporal* /*shooter*/, const Vec3& /*toTarget*/) {
    MA_PENDING(0x00114730, "MAWpnGrp::EvaluateTarget");
    return false;
}

MoeEntity* MAWpnGrp_barrel(MoeEntity* /*group*/) {
    MA_PENDING(0x00113630, "FUN_00113630 (MAWpnGrp::GetBarrel)");
    return nullptr;
}

engine::SceneNode* MAWpnGrp_updateBarrel(MoeEntity* /*group*/) {
    MA_PENDING(0x00113770, "FUN_00113770 (MAWpnGrp::UpdateBarrel)");
    return nullptr;
}

std::int32_t MAWpnGrp_index(MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8 (the group index)");
    return 0;
}

// --- G08 ---------------------------------------------------------------------------------------

MoeEntity* MAWeaponLoadout_currentGroup(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c50b0, "MAWeaponLoadout +0x98 (the current weapon group)");
    return nullptr;
}

float MABarrel_range(MoeEntity* /*barrel*/) {
    MA_PENDING(0x0010bde0, "MABarrel +0xf8 (its range)");
    return 0.0f;
}

void MAWeaponLoadout_fireClass(MoeEntity* /*loadout*/, const Vec3& /*aim*/, std::int32_t /*cls*/,
                               std::int32_t /*a*/, MACorporal* /*target*/, std::int32_t /*b*/,
                               float /*scale*/, bool /*c*/) {
    MA_PENDING(0x000c65a0, "MAWeaponLoadout::FireClass");
}

void MAWeaponLoadout_setClassEffects(MoeEntity* /*loadout*/, std::int32_t /*group*/, std::int32_t /*mode*/,
                                     bool /*firing*/, float /*scale*/) {
    MA_PENDING(0x000c66a0, "MAWeaponLoadout::SetClassEffects");
}

// --- G10 ---------------------------------------------------------------------------------------

float MAFlyer_defaultHeight(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3c8 (Default Height)");
    return 0.0f;
}

bool MAFlyer_isDropShip(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3cc (Is DropShip)");
    return false;
}

bool MAFlyer_slowToFire(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3ce (Slow To Fire)");
    return false;
}

float MAFlyer_maxFireSpeed(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3d0 (Max Fire Speed)");
    return 0.0f;
}

float MAFlyer_minTimeAtFireSpeed(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3d4 (Min Time At Fire Speed)");
    return 0.0f;
}

bool MAFlyer_field445(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x445");
    return false;
}

bool MAFlyer_field446(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x446");
    return false;
}

bool MAFlyer_field447(MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x447");
    return false;
}

engine::MoePhysicsBody* MATurret_turretBody(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x398 (the turret's body)");
    return nullptr;
}

engine::SceneNode* MATurret_turretNode(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x60c (the turret's node)");
    return nullptr;
}

engine::MoePhysicsBody* MATurret_barrelBody(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x610 (the barrel's body)");
    return nullptr;
}

engine::SceneNode* MATurret_barrelNode(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x884 (the barrel's node)");
    return nullptr;
}

float MATurret_turretArc(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x88c (Turret Arc)");
    return 0.0f;
}

float MATurret_engagementRadius(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x890 (Engagement Radius)");
    return 0.0f;
}

float MATurret_targetingArc(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x894 (Targeting Arc)");
    return 0.0f;
}

float MATurret_barrelArc(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x898 (Barrel Arc)");
    return 0.0f;
}

std::uint32_t MATurret_targetingTimeMs(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x89c (Targeting Time)");
    return 0;
}

std::uint32_t MATurret_disengageTimeMs(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x8a0 (Disengage Time)");
    return 0;
}

float MATurret_maxPitch(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x8a4 (Max Pitch)");
    return 0.0f;
}

float MATurret_minPitch(MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x8a8 (Min Pitch)");
    return 0.0f;
}

engine::MoePhysicsBody* MATank_turretBody(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x3b0 (the turret's body)");
    return nullptr;
}

engine::SceneNode* MATank_turretNode(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x624 (the turret's node)");
    return nullptr;
}

float MATank_turretArc(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x628 (Turret Arc)");
    return 0.0f;
}

engine::MoePhysicsBody* MATank_barrelBody(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x62c (the barrel's body)");
    return nullptr;
}

engine::SceneNode* MATank_barrelNode(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x8a0 (the barrel's node)");
    return nullptr;
}

float MATank_firingArc(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x398 (Firing Arc)");
    return 0.0f;
}

bool MATank_slowToFire(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x39c (Slow To Fire)");
    return false;
}

float MATank_maxFireSpeed(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x3a0 (Max Fire Speed)");
    return 0.0f;
}

float MATank_minTimeAtFireSpeed(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x3a4 (Min Time At Fire Speed)");
    return 0.0f;
}

float MATank_evasionArc(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x3a8 (Evasion Arc)");
    return 0.0f;
}

bool MATank_evadeOnlyWhenShot(MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x3ac (Evade Only When Shot)");
    return false;
}

// --- G05 ---------------------------------------------------------------------------------------

std::int32_t MAMech_field4b0(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0");
    return 0;
}

float MAMech_field2b0(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x2b0");
    return 0.0f;
}

// --- G08: the barrel and the loadout's effects -------------------------------------------------

bool MABarrel_canFire(MoeEntity* /*barrel*/, bool /*a*/, bool /*b*/) {
    MA_PENDING(0x0010a330, "FUN_0010a330 (MABarrel::CanFire)");
    return false;
}

void MAWeaponLoadout_fireEffectOnly(MoeEntity* /*loadout*/, MoeEntity* /*group*/, std::int32_t /*a*/,
                                    std::int32_t /*mode*/, float /*scale*/) {
    MA_PENDING(0x000c5060, "FUN_000c5060 (MAWeaponLoadout::FireEffectOnly)");
}

} // namespace ma::game::g42_pending
