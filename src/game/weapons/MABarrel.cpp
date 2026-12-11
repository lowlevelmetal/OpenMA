#include "game/weapons/MABarrel.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/audio/ChatterBox.h"
#include "game/mission/PropertyHelpers.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x0010bde0 MABarrel::MABarrel: MAEntity's, the members as declared (the
// fire sound empty), flag 0x8 set, and the burst cleared (MA 0x00109bb0).
// +0x184 is not set by the original constructor (0 here).
MABarrel::MABarrel() {
    m_flags |= engine::moe_flag::Group;
    clearBurst();
}

// MA 0x0010c0a0 MABarrel::Create
std::unique_ptr<MoeEntity> MABarrel::create() {
    return std::make_unique<MABarrel>();
}

// MA 0x0010c150 (scalar deleting), MA 0x0010c010 (the destructor)
MABarrel::~MABarrel() = default;

// MA 0x0010c170: MAEntity's checks, then a fire sound the ChatterBox HAS is
// reported as "Sound event not available '<name>'" (the test is inverted in
// the original; nothing in retail calls the slot, see the G08 record).
bool MABarrel::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    if (m_fireSound.empty())
        return true;
    if (!ChatterBox::get()->hasEvent(m_fireSound.c_str())) // MA 0x000d2220, 0x000d1670
        return true;
    error = "Sound event not available '";
    error += m_fireSound;
    error += "'";
    return false;
}

// MA 0x00108b70
bool MABarrel::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(class_ids::MAGroup());
}

// MA 0x00108b60
const char* MABarrel::typeName() const {
    return "Weapon Barrel";
}

// MA 0x0010c080
void MABarrel::update(std::uint32_t dtMs) {
    MAEntity::update(dtMs); // MA 0x00103310
    updateBurst();          // MA 0x0010bc70
}

// MA 0x00109500: MAEntity's activation; then the first MACorporal at or
// above the barrel is its owner (its UID kept), a mech flagged as such.
bool MABarrel::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    for (MoeEntity* e = this; e != nullptr; e = e->parent()) {
        if (!e->isKindOf(class_ids::MACorporal()))
            continue;
        m_ownerUid = e->uid();
        if (e->isExactly(class_ids::MAMech()))
            m_ownerIsMech = true;
        break;
    }
    return true;
}

// MA 0x0010a1e0: the fire, charge, partial-charge fire and fizzle effects and
// the partial-charge projectile are each made from their template (scene
// nodes and loadouts, not activated), pre-activated and destroyed again, so
// their resources are loaded; a template that does not instantiate fails the
// barrel. Then MoeEntity's (MA 0x00011690, true).
bool MABarrel::preActivate() {
    World& world = World::get(); // MA 0x000cb000
    bool ok = true;
    const auto preload = [&](std::uint32_t templateUid) {
        if (templateUid == 0)
            return;
        MoeEntity* e = world.spawnTemplate(m_library, templateUid, true, true, false); // MA 0x000cb450
        if (e == nullptr) {
            ok = false;
            return;
        }
        const bool loaded = m_library->preActivateTree(*e); // MA 0x0006be30
        ok = ok && loaded;
        m_library->destroyEntityTree(*e); // MA 0x0006c840
    };
    preload(m_fireEffect);
    preload(m_chargeEffect);
    preload(m_partialChargeFire);
    preload(m_fizzleEffect);
    preload(m_partialChargeProjectile);
    return MAEntity::preActivate() && ok;
}

// MA 0x0010c8d0 MABarrel::CopyFromTemplate, in the original's order; then
// MAEntity's (MA 0x00103380). The original asks IsKindOf(MABarrel) of the
// source and ignores the answer; OpenMA copies the fields from an MABarrel
// only.
void MABarrel::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(class_ids::MABarrel())) {
        const auto& s = static_cast<const MABarrel&>(src);
        m_chargeable = s.m_chargeable;
        m_chargeRate = s.m_chargeRate;
        m_range = s.m_range;
        m_engageArc = s.m_engageArc;
        m_engageCylinder = s.m_engageCylinder;
        m_engagesMultipleTargets = s.m_engagesMultipleTargets;
        m_fireRate = s.m_fireRate;
        m_damage = s.m_damage;
        m_splashDamage = s.m_splashDamage;
        m_fusedAmmo = s.m_fusedAmmo;
        m_fuseRate = s.m_fuseRate;
        m_fuseMinTime = s.m_fuseMinTime;
        m_fuseMaxTime = s.m_fuseMaxTime;
        m_fuseTime = s.m_fuseTime;
        m_fusedDirectDamage = s.m_fusedDirectDamage;
        m_burstShots = s.m_burstShots;
        m_burstFireRate = s.m_burstFireRate;
        // +0x150..+0x187 (14 dwords): the burst state.
        m_burstRemaining = s.m_burstRemaining;
        m_burstProjectile = s.m_burstProjectile;
        m_burstAimLocal = s.m_burstAimLocal;
        m_burstTargetUid = s.m_burstTargetUid;
        m_burstOffset = s.m_burstOffset;
        m_burstFuseTime = s.m_burstFuseTime;
        m_burstCharge = s.m_burstCharge;
        m_burstLocked = s.m_burstLocked;
        m_burstTriggerToggle = s.m_burstTriggerToggle;
        m_burstTriggerHeld = s.m_burstTriggerHeld;
        m_burstActive = s.m_burstActive;
        m_releasedAfterHold = s.m_releasedAfterHold;
        m_burstSpeed = s.m_burstSpeed;
        m_timeToLock = s.m_timeToLock;
        m_loseLockRate = s.m_loseLockRate;
        m_minInaccuracyArc = s.m_minInaccuracyArc;
        m_maxInaccuracyArc = s.m_maxInaccuracyArc;
        m_yawArc = s.m_yawArc;
        m_pitchArc = s.m_pitchArc;
        m_splashRadius = s.m_splashRadius;
        m_holeSize = s.m_holeSize;
        m_maxAmmo = s.m_maxAmmo;
        m_curAmmo = s.m_curAmmo;
        m_heatUnits = s.m_heatUnits;
        m_fireEffect = s.m_fireEffect;
        m_chargeEffect = s.m_chargeEffect;
        m_damaged = s.m_damaged;
        m_resetFireEffect = s.m_resetFireEffect;
        m_minChargeDamage = s.m_minChargeDamage;
        m_inaccuracyRadius = s.m_inaccuracyRadius;
        m_dropHeight = s.m_dropHeight;
        if (&s != this)
            m_fireSound = s.m_fireSound;
        m_chargeHeatRate = s.m_chargeHeatRate;
        m_minChargeHeat = s.m_minChargeHeat;
        m_barrelClass = s.m_barrelClass;
        m_barrelClassName = s.m_barrelClassName;
        m_antiMissile = s.m_antiMissile;
        m_amsDuration = s.m_amsDuration;
        m_fizzleEffect = s.m_fizzleEffect;
        m_partialChargeProjectile = s.m_partialChargeProjectile;
        m_partialChargeFire = s.m_partialChargeFire;
    }
    MAEntity::copyFrom(src, keepIdentity);
}

// MA 0x00108b50 MABarrel::GetClassInfo
const moe::ClassInfo* MABarrel::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MABarrel");
    return info;
}

// --- properties ------------------------------------------------------------------------------

namespace {

Variant flag(bool on) {
    return Variant::makeInt32(on ? 1 : 0);
}

// The class name a class implies (BarrelClassName's default in
// LoadProperties); other classes keep the current name.
std::int32_t defaultClassName(std::int32_t barrelClass, std::int32_t current) {
    switch (barrelClass) {
    case 1:
        return 5;
    case 2:
    case 3:
        return 0;
    case 4:
    case 5:
    case 6:
        return 4;
    case 7:
    case 8:
    case 9:
        return 2;
    case 10:
    case 11:
    case 12:
        return 6;
    case 13:
        return 1;
    case 14:
        return 3;
    case 15:
        return 7;
    default:
        return current;
    }
}

} // namespace

// MA 0x0010cb50 MABarrel::SaveProperties: the keys in the original's order
// (the flags as int32 0 or 1), then MAEntity's (MA 0x00103ae0).
bool MABarrel::saveProperties(moe::PropertyBag& bag) {
    bag.set("BarrelCharge", flag(m_chargeable));
    bag.set("BarrelChargeRate", Variant::makeUInt32(m_chargeRate));
    bag.set("BarrelRange", Variant::makeFloat(m_range));
    bag.set("BarrelEngageArc", Variant::makeFloat(m_engageArc));
    bag.set("BarrelEngageCylinderRadius", Variant::makeFloat(m_engageCylinder));
    bag.set("BarrelEngagesMultipleTargets", flag(m_engagesMultipleTargets));
    bag.set("BarrelDamage", Variant::makeUInt32(m_damage));
    bag.set("BarrelSplashDamage", Variant::makeUInt32(m_splashDamage));
    bag.set("BarrelFusedAmmo", flag(m_fusedAmmo));
    bag.set("BarrelFusedTimeUserRate", Variant::makeFloat(m_fuseRate));
    bag.set("BarrelFusedMinTime", Variant::makeFloat(m_fuseMinTime));
    bag.set("BarrelFusedMaxTime", Variant::makeFloat(m_fuseMaxTime));
    bag.set("BarrelFusedCurTime", Variant::makeFloat(m_fuseTime));
    bag.set("BarrelFusedDirectDamage", Variant::makeUInt32(m_fusedDirectDamage));
    bag.set("TimeToLock", Variant::makeFloat(m_timeToLock));
    bag.set("PercentRateToLoseLock", Variant::makeFloat(m_loseLockRate));
    bag.set("BarrelFireRate", Variant::makeUInt32(m_fireRate));
    bag.set("BarrelBurstShots", Variant::makeUInt32(m_burstShots));
    bag.set("BarrelBurstFireRate", Variant::makeUInt32(m_burstFireRate));
    bag.set("BarrelMaxAmmo", Variant::makeInt32(m_maxAmmo));
    bag.set("BarrelCurAmmo", Variant::makeInt32(m_curAmmo));
    bag.set("BarrelHeats2", Variant::makeFloat(m_heatUnits));
    bag.set("BarrelFireEffectID", Variant::makeUInt32(m_fireEffect));
    bag.set("BarrelChargeEffectID", Variant::makeUInt32(m_chargeEffect));
    bag.set("BarrelDamaged", flag(m_damaged));
    bag.set("BarrelResetEffect", flag(m_resetFireEffect));
    bag.set("BarrelMinChargeDamage", Variant::makeUInt32(m_minChargeDamage));
    bag.set("BarrelInaccuracyRadius", Variant::makeFloat(m_inaccuracyRadius));
    bag.set("BarrelMinInaccuracyRadiusArc", Variant::makeFloat(m_minInaccuracyArc));
    bag.set("BarrelMaxInaccuracyRadiusArc", Variant::makeFloat(m_maxInaccuracyArc));
    bag.set("BarrelDropHeight", Variant::makeFloat(m_dropHeight));
    bag.set("BarrelClass", Variant::makeInt32(m_barrelClass));
    bag.set("BarrelClassName", Variant::makeInt32(m_barrelClassName));
    bag.set("BarrelChargeHeatRate", Variant::makeUInt32(m_chargeHeatRate));
    bag.set("BarrelMinChargeHeat", Variant::makeUInt32(m_minChargeHeat));
    bag.set("BarrelFireSound", Variant::makeString(m_fireSound));
    bag.set("ProjectileSplashDamageRadius", Variant::makeFloat(m_splashRadius));
    bag.set("ProjectileBuildingHoleSize", Variant::makeFloat(m_holeSize));
    bag.set("PartialChargeProjectile", Variant::makeUInt32(m_partialChargeProjectile));
    bag.set("FizzleEffect", Variant::makeUInt32(m_fizzleEffect));
    bag.set("PartialChargeFire", Variant::makeUInt32(m_partialChargeFire));
    bag.set("AMS", flag(m_antiMissile));
    bag.set("AMSDuration", Variant::makeFloat(m_amsDuration));
    return MAEntity::saveProperties(bag);
}

// MA 0x0010e500 MABarrel::LoadProperties: each key with the current value as
// its default, in the original's order; with BarrelEngagesMultipleTargets set
// MultiEngageArc and BarrelMultiEngageCylinderRadius override the engage
// arc and cylinder; BarrelClass sets BarrelClassName's default. Then
// MAEntity's (MA 0x00103ff0).
bool MABarrel::loadProperties(const moe::PropertyBag& bag) {
    const auto readFlag = [&](const char* key, bool current) {
        return bag.get(key, flag(current)).asInt32() != 0;
    };
    const auto readU32 = [&](const char* key, std::uint32_t current) {
        return bag.get(key, Variant::makeUInt32(current)).asUInt32();
    };
    const auto readI32 = [&](const char* key, std::int32_t current) {
        return bag.get(key, Variant::makeInt32(current)).asInt32();
    };
    const auto readFloat = [&](const char* key, float current) {
        return bag.get(key, Variant::makeFloat(current)).asFloat();
    };
    m_chargeable = readFlag("BarrelCharge", m_chargeable);
    m_damaged = readFlag("BarrelDamaged", m_damaged);
    m_resetFireEffect = readFlag("BarrelResetEffect", m_resetFireEffect);
    m_chargeRate = readU32("BarrelChargeRate", m_chargeRate);
    m_range = readFloat("BarrelRange", m_range);
    m_engagesMultipleTargets =
        bag.get("BarrelEngagesMultipleTargets", flag(m_engagesMultipleTargets)).asBool();
    m_engageArc = readFloat("BarrelEngageArc", m_engageArc);
    m_engageCylinder = readFloat("BarrelEngageCylinderRadius", m_engageCylinder);
    if (m_engagesMultipleTargets) {
        m_engageArc = readFloat("MultiEngageArc", m_engageArc);
        m_engageCylinder = readFloat("BarrelMultiEngageCylinderRadius", m_engageCylinder);
    }
    m_damage = readU32("BarrelDamage", m_damage);
    m_splashDamage = readU32("BarrelSplashDamage", m_splashDamage);
    m_fusedAmmo = readFlag("BarrelFusedAmmo", m_fusedAmmo);
    m_fuseRate = readFloat("BarrelFusedTimeUserRate", m_fuseRate);
    m_fuseMinTime = readFloat("BarrelFusedMinTime", m_fuseMinTime);
    m_fuseMaxTime = readFloat("BarrelFusedMaxTime", m_fuseMaxTime);
    m_fuseTime = readFloat("BarrelFusedCurTime", m_fuseTime);
    m_fusedDirectDamage = readU32("BarrelFusedDirectDamage", m_fusedDirectDamage);
    m_timeToLock = readFloat("TimeToLock", m_timeToLock);
    m_loseLockRate = readFloat("PercentRateToLoseLock", m_loseLockRate);
    m_fireRate = readU32("BarrelFireRate", m_fireRate);
    m_burstShots = readU32("BarrelBurstShots", m_burstShots);
    m_burstFireRate = readU32("BarrelBurstFireRate", m_burstFireRate);
    m_maxAmmo = readI32("BarrelMaxAmmo", m_maxAmmo);
    m_curAmmo = readI32("BarrelCurAmmo", m_curAmmo);
    m_barrelClass = readI32("BarrelClass", m_barrelClass);
    m_barrelClassName = defaultClassName(m_barrelClass, m_barrelClassName);
    m_barrelClassName = readI32("BarrelClassName", m_barrelClassName);
    m_heatUnits = readFloat("BarrelHeats2", m_heatUnits);
    m_fireEffect = readU32("BarrelFireEffectID", m_fireEffect);
    m_chargeEffect = readU32("BarrelChargeEffectID", m_chargeEffect);
    m_minChargeDamage = readU32("BarrelMinChargeDamage", m_minChargeDamage);
    m_inaccuracyRadius = readFloat("BarrelInaccuracyRadius", m_inaccuracyRadius);
    m_minInaccuracyArc = readFloat("BarrelMinInaccuracyRadiusArc", m_minInaccuracyArc);
    m_maxInaccuracyArc = readFloat("BarrelMaxInaccuracyRadiusArc", m_maxInaccuracyArc);
    m_dropHeight = readFloat("BarrelDropHeight", m_dropHeight);
    // The string up to its first NUL (Variant::AsString, assign(first, first + strlen)).
    m_fireSound = mission_detail::cString(bag.get("BarrelFireSound", Variant::makeString(m_fireSound)));
    m_chargeHeatRate = readU32("BarrelChargeHeatRate", m_chargeHeatRate);
    m_minChargeHeat = readU32("BarrelMinChargeHeat", m_minChargeHeat);
    m_splashRadius = readFloat("ProjectileSplashDamageRadius", m_splashRadius);
    m_holeSize = readFloat("ProjectileBuildingHoleSize", m_holeSize);
    m_partialChargeProjectile = readU32("PartialChargeProjectile", m_partialChargeProjectile);
    m_fizzleEffect = readU32("FizzleEffect", m_fizzleEffect);
    m_partialChargeFire = readU32("PartialChargeFire", m_partialChargeFire);
    m_antiMissile = bag.get("AMS", flag(m_antiMissile)).asBool();
    m_amsDuration = readFloat("AMSDuration", m_amsDuration);
    return MAEntity::loadProperties(bag);
}

MABarrel* asBarrel(MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(class_ids::MABarrel()) ? static_cast<MABarrel*>(entity)
                                                                        : nullptr;
}

} // namespace ma::game
