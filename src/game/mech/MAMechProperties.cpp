// MAMech (unit G05): the property interface's save and load (the keys of
// local/re/maps/objects.md Appendix B, in the order the original writes and
// reads them; each load takes the current value as its default but
// MechSkin's, which defaults to "").
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using moe::Variant;

namespace {

// The armour's keys, location by location (0 front torso .. 5 right arm),
// the maximum before the current hit points.
struct ArmorKeys {
    const char* max;
    const char* cur;
};
constexpr ArmorKeys kArmorKeys[6] = {
    {"FrontTorsoMaxHP", "FrontTorsoCurHP"}, {"BackTorsoMaxHP", "BackTorsoCurHP"},
    {"LeftLegMaxHP", "LeftLegCurHP"},       {"RightLegMaxHP", "RightLegCurHP"},
    {"LeftArmMaxHP", "LeftArmCurHP"},       {"RightArmMaxHP", "RightArmCurHP"},
};

float getFloat(const moe::PropertyBag& bag, const char* key, float current) {
    return bag.get(key, Variant::makeFloat(current)).asFloat();
}

std::int32_t getInt(const moe::PropertyBag& bag, const char* key, std::int32_t current) {
    return bag.get(key, Variant::makeInt32(current)).asInt32();
}

std::uint32_t getUInt(const moe::PropertyBag& bag, const char* key, std::uint32_t current) {
    return bag.get(key, Variant::makeUInt32(current)).asUInt32();
}

bool getBool(const moe::PropertyBag& bag, const char* key, bool current) {
    return bag.get(key, Variant::makeInt32(current ? 1 : 0)).asInt32() != 0;
}

std::string getString(const moe::PropertyBag& bag, const char* key, const std::string& fallback) {
    return bag.get(key, Variant::makeString(fallback)).asString();
}

} // namespace

// MA 0x000f6b60 MAMech::SaveProperties (no runtime caller found; the
// editor's export writes templates through it): the keys in Load's order,
// then MAMover's.
bool MAMech::saveProperties(moe::PropertyBag& bag) {
    bag.set("MechOrdinalType", Variant::makeInt32(m_mechType));
    bag.set("MechFootprintDecal", Variant::makeString(m_footprintMaterial));
    bag.set("MechFootprintSound", Variant::makeString(m_footprintSound));
    bag.set("MechFootprintRadius", Variant::makeFloat(m_footprintRadius));
    bag.set("MechSkin", Variant::makeString(m_skin));
    bag.set("HeatMax", Variant::makeFloat(m_heatMax));
    bag.set("HeatCoolRate", Variant::makeFloat(m_heatCoolRate));
    bag.set("HeatCurrent", Variant::makeFloat(m_heat));
    bag.set("PostFallDestructionDelay", Variant::makeInt32(m_postFallDelay));
    bag.set("PostFallDestructionEffect", Variant::makeUInt32(m_postFallEffect));
    bag.set("MechLeftArmLimb", Variant::makeUInt32(m_leftArmLimb));
    bag.set("MechRightArmLimb", Variant::makeUInt32(m_rightArmLimb));
    bag.set("MechDeathWait", Variant::makeFloat(m_deathWait));
    for (int i = 0; i < 6; ++i) {
        bag.set(kArmorKeys[i].max, Variant::makeInt32(m_armor->maxHitPoints(i))); // MA 0x00104e70
        bag.set(kArmorKeys[i].cur, Variant::makeInt32(m_armor->hitPoints(i)));    // MA 0x00104eb0
    }
    bag.set("AnimationStandPercentage", Variant::makeFloat(m_animStandPercent));
    bag.set("AnimationWalkPercentage", Variant::makeFloat(m_animWalkPercent));
    bag.set("AnimationTurnPercentage", Variant::makeFloat(m_animTurnPercent));
    bag.set("AnimationBackPercentage", Variant::makeFloat(m_animBackPercent));
    bag.set("RotateDuringFall", Variant::makeInt32(m_rotateDuringFall ? 1 : 0));
    bag.set("FallRotateAccelRight", Variant::makeFloat(m_fallRotateAccelRight));
    bag.set("FallRotateAccelLeft", Variant::makeFloat(m_fallRotateAccelLeft));
    bag.set("FallRotateAccelBack", Variant::makeFloat(m_fallRotateAccelBack));
    bag.set("FallRotateSpeedRight", Variant::makeFloat(m_fallRotateSpeedRight));
    bag.set("FallRotateSpeedLeft", Variant::makeFloat(m_fallRotateSpeedLeft));
    bag.set("FallRotateSpeedBack", Variant::makeFloat(m_fallRotateSpeedBack));
    bag.set("KnockdownChance", Variant::makeFloat(m_knockdownChance));
    bag.set("CollisionMult", Variant::makeFloat(m_collisionMult));
    bag.set("MaxSpeedTorsoRotation", Variant::makeFloat(m_torsoMaxSpeed));
    bag.set("MaxAccelTorsoRotation", Variant::makeFloat(m_torsoMaxAccel));
    bag.set("JumpjetDuration", Variant::makeFloat(m_jumpDuration));
    bag.set("JumpjetChargeRate", Variant::makeFloat(m_jumpChargeRate));
    bag.set("JumpjetForce", Variant::makeFloat(m_jumpForce));
    bag.set("JumpjetMaxLeftRightSpeed", Variant::makeFloat(m_jumpMaxLateral));
    bag.set("JumpjetMaxForwardBackSpeed", Variant::makeFloat(m_jumpMaxForward));
    bag.set("JumpjetLimiter", Variant::makeFloat(m_jumpLimiter));
    bag.set("SlowToFire", Variant::makeInt32(m_aiSlowToFire ? 1 : 0));
    bag.set("MaxFireSpeed", Variant::makeFloat(m_aiMaxFireSpeed));
    bag.set("AtSpeedTime", Variant::makeFloat(m_aiAtSpeedTime));
    bag.set("EvasionArc", Variant::makeFloat(m_aiEvasionArc));
    bag.set("EvasionShot", Variant::makeInt32(m_aiEvasionShot ? 1 : 0));
    bag.set("EvasionRun", Variant::makeInt32(m_aiEvasionRun ? 1 : 0));
    bag.set("JumpJetEvade", Variant::makeFloat(m_aiJumpJetEvade));
    bag.set("JumpJetPause", Variant::makeFloat(m_aiJumpJetPause));
    bag.set("JumpJetOver", Variant::makeFloat(m_aiJumpJetOver));
    bag.set("JumpJetOverPause", Variant::makeFloat(m_aiJumpJetOverPause));
    bag.set("JumpJetDamage", Variant::makeFloat(m_aiJumpJetDamage));
    bag.set("AIWeaponChange", Variant::makeFloat(m_aiWeaponChange));
    // The natural speed of each animation under the table's key (MA
    // 0x0034bf2c, every 40 bytes).
    for (int i = 0; i < kMechAnimCount; ++i)
        bag.set(mechAnimTable()[static_cast<std::size_t>(i)].key,
                Variant::makeFloat(m_animNaturalSpeed[static_cast<std::size_t>(i)]));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x000f8f20 MAMech::LoadProperties: the keys in the order above (the
// armour through MechArmor's setters; a type 21 or 22 mech never falls;
// the torso body takes its rotation limits as they load); then MAMover's,
// after which a mech with a body takes its maximum rotation speed as the
// base turn rate.
bool MAMech::loadProperties(const moe::PropertyBag& bag) {
    m_mechType = getInt(bag, "MechOrdinalType", m_mechType);
    m_footprintMaterial = getString(bag, "MechFootprintDecal", m_footprintMaterial);
    m_footprintSound = getString(bag, "MechFootprintSound", m_footprintSound);
    m_footprintRadius = getFloat(bag, "MechFootprintRadius", m_footprintRadius);
    m_skin = getString(bag, "MechSkin", std::string()); // MA 0x002e8393 ""
    m_heatMax = getFloat(bag, "HeatMax", m_heatMax);
    m_heatCoolRate = getFloat(bag, "HeatCoolRate", m_heatCoolRate);
    m_heat = getFloat(bag, "HeatCurrent", m_heat);
    m_postFallDelay = getInt(bag, "PostFallDestructionDelay", m_postFallDelay);
    m_postFallEffect = getUInt(bag, "PostFallDestructionEffect", m_postFallEffect);
    m_leftArmLimb = getUInt(bag, "MechLeftArmLimb", m_leftArmLimb);
    m_rightArmLimb = getUInt(bag, "MechRightArmLimb", m_rightArmLimb);
    m_deathWait = getFloat(bag, "MechDeathWait", m_deathWait);
    for (int i = 0; i < 6; ++i) {
        m_armor->setMaxHitPoints(i,
                                 getInt(bag, kArmorKeys[i].max, m_armor->maxHitPoints(i))); // MA 0x00104e00
        m_armor->setHitPoints(i, getInt(bag, kArmorKeys[i].cur, m_armor->hitPoints(i)));    // MA 0x00104e30
    }
    m_animStandPercent = getFloat(bag, "AnimationStandPercentage", m_animStandPercent);
    m_animWalkPercent = getFloat(bag, "AnimationWalkPercentage", m_animWalkPercent);
    m_animTurnPercent = getFloat(bag, "AnimationTurnPercentage", m_animTurnPercent);
    m_animBackPercent = getFloat(bag, "AnimationBackPercentage", m_animBackPercent);
    m_rotateDuringFall = getBool(bag, "RotateDuringFall", m_rotateDuringFall);
    m_fallRotateAccelRight = getFloat(bag, "FallRotateAccelRight", m_fallRotateAccelRight);
    m_fallRotateAccelLeft = getFloat(bag, "FallRotateAccelLeft", m_fallRotateAccelLeft);
    m_fallRotateAccelBack = getFloat(bag, "FallRotateAccelBack", m_fallRotateAccelBack);
    m_fallRotateSpeedRight = getFloat(bag, "FallRotateSpeedRight", m_fallRotateSpeedRight);
    m_fallRotateSpeedLeft = getFloat(bag, "FallRotateSpeedLeft", m_fallRotateSpeedLeft);
    m_fallRotateSpeedBack = getFloat(bag, "FallRotateSpeedBack", m_fallRotateSpeedBack);
    m_knockdownChance = getFloat(bag, "KnockdownChance", m_knockdownChance);
    if (m_mechType == mech_type::NoKnockdown21 || m_mechType == mech_type::Special22)
        m_knockdownChance = 0.0f;
    m_collisionMult = getFloat(bag, "CollisionMult", m_collisionMult);
    m_torsoMaxSpeed = getFloat(bag, "MaxSpeedTorsoRotation", m_torsoMaxSpeed);
    m_torsoBody.setMaxRotationSpeed(m_torsoMaxSpeed); // MA 0x00216f90
    m_torsoMaxAccel = getFloat(bag, "MaxAccelTorsoRotation", m_torsoMaxAccel);
    m_torsoBody.setMaxRotationAccel(m_torsoMaxAccel); // MA 0x00216fb0
    m_jumpDuration = getFloat(bag, "JumpjetDuration", m_jumpDuration);
    m_jumpChargeRate = getFloat(bag, "JumpjetChargeRate", m_jumpChargeRate);
    m_jumpForce = getFloat(bag, "JumpjetForce", m_jumpForce);
    m_jumpMaxLateral = getFloat(bag, "JumpjetMaxLeftRightSpeed", m_jumpMaxLateral);
    m_jumpMaxForward = getFloat(bag, "JumpjetMaxForwardBackSpeed", m_jumpMaxForward);
    m_jumpLimiter = getFloat(bag, "JumpjetLimiter", m_jumpLimiter);
    m_aiSlowToFire = getBool(bag, "SlowToFire", m_aiSlowToFire);
    m_aiMaxFireSpeed = getFloat(bag, "MaxFireSpeed", m_aiMaxFireSpeed);
    m_aiAtSpeedTime = getFloat(bag, "AtSpeedTime", m_aiAtSpeedTime);
    m_aiEvasionArc = getFloat(bag, "EvasionArc", m_aiEvasionArc);
    m_aiEvasionShot = getBool(bag, "EvasionShot", m_aiEvasionShot);
    m_aiEvasionRun = getBool(bag, "EvasionRun", m_aiEvasionRun);
    m_aiJumpJetEvade = getFloat(bag, "JumpJetEvade", m_aiJumpJetEvade);
    m_aiJumpJetPause = getFloat(bag, "JumpJetPause", m_aiJumpJetPause);
    m_aiJumpJetOver = getFloat(bag, "JumpJetOver", m_aiJumpJetOver);
    m_aiJumpJetOverPause = getFloat(bag, "JumpJetOverPause", m_aiJumpJetOverPause);
    m_aiJumpJetDamage = getFloat(bag, "JumpJetDamage", m_aiJumpJetDamage);
    m_aiWeaponChange = getFloat(bag, "AIWeaponChange", m_aiWeaponChange);
    for (int i = 0; i < kMechAnimCount; ++i) {
        float& natural = m_animNaturalSpeed[static_cast<std::size_t>(i)];
        natural = getFloat(bag, mechAnimTable()[static_cast<std::size_t>(i)].key, natural);
    }
    const bool ok = MAMover::loadProperties(bag); // MA 0x00107fe0
    if (m_body != nullptr)
        m_baseTurnRate = m_body->maxRotationSpeed(); // +0x228 = body +0x120
    return ok;
}

} // namespace ma::game
