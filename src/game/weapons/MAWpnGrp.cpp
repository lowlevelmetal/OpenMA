#include "game/weapons/MAWpnGrp.h"

#include "core/Scalar.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/entity/MACorporal.h"
#include "game/subobj/MAModSubObject.h"
#include "game/subobj/MAModSubObjectState.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAProjectile.h"
#include "game/weapons/WeaponClassIds.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;
namespace {

// MA 0x00388b90: the state FindBayStateCallback found.
MoeEntity* g_foundBayState = nullptr;

} // namespace

MAWpnGrp* asWpnGrp(MoeEntity* entity) {
    if (entity == nullptr || entity->standInFor() != 0 || !entity->isKindOf(weapon_ids::MAWpnGrp()))
        return nullptr;
    return static_cast<MAWpnGrp*>(entity);
}

const MAWpnGrp* asWpnGrp(const MoeEntity* entity) {
    return asWpnGrp(const_cast<MoeEntity*>(entity));
}

// MA 0x001132f0 MAWpnGrp::MAWpnGrp
MAWpnGrp::MAWpnGrp() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001136c0 MAWpnGrp::Create
std::unique_ptr<MoeEntity> MAWpnGrp::create() {
    return std::make_unique<MAWpnGrp>();
}

// MA 0x00113370 (scalar deleting), MA 0x00113170 (the destructor)
MAWpnGrp::~MAWpnGrp() = default;

// MA 0x00113bd0 (unnamed; OpenMA: MAWpnGrp::Validate). The templates are
// looked up in the entity's own library (MoeEntityLibrary::FindTemplate) and
// their classes tested by name (MA 0x0006ddb0).
bool MAWpnGrp::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    if (m_barrelTemplate == 0) {
        error = "Weapon Group is not associated with a valid barrel template";
        return false;
    }
    if (m_projectileTemplate == 0) {
        error = "Weapon Group is not associated with a valid projectile template";
        return false;
    }
    engine::MoeEntityLibrary* lib = library();
    MoeEntity* barrel = lib != nullptr ? lib->findTemplate(m_barrelTemplate) : nullptr; // MA 0x0006c280
    if (barrel == nullptr) {
        error = "Barrel template does not exist in the global library";
        return false;
    }
    if (!weapon_ids::isKindOfClass(*barrel, weapon_ids::MABarrel())) {
        error = "Barrel template does not point to a valid barrel class";
        return false;
    }
    MoeEntity* projectile = lib->findTemplate(m_projectileTemplate);
    if (projectile == nullptr) {
        error = "Projectile template does not exist in the global library";
        return false;
    }
    if (!weapon_ids::isKindOfClass(*projectile, weapon_ids::MAProjectile())) {
        error = "Projectile template does not point to a valid projectile class";
        return false;
    }
    return true;
}

// MA 0x00113890 (unnamed; OpenMA: MAWpnGrp::IsValidParent)
bool MAWpnGrp::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return weapon_ids::isKindOfClass(*parent, weapon_ids::MAGroup());
}

// MA 0x00113190
const char* MAWpnGrp::typeName() const {
    return "Weapon Group";
}

// MA 0x00113390 MAWpnGrp::Activate. The class tests of the spawned templates
// (MAProjectile, MABarrel) are made and ignored. OpenMA: a projectile without
// a body (a stand-in of the class, not ported yet) gives 0 for its body's
// values.
bool MAWpnGrp::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    World& world = World::get(); // MA 0x000cb000
    if (m_projectileTemplate != 0) {
        MoeEntity* projectile = world.spawnTemplate(m_library, m_projectileTemplate, false, false, true);
        if (projectile != nullptr) {
            MACorporal* corporal = asCorporal(projectile);
            const engine::MoePhysicsBody* body =
                corporal != nullptr ? corporal->physicsBody() : nullptr; // MA 0x000e5e30
            m_seeker = asProjectile(projectile)->seeker();
            m_swarmer = asProjectile(projectile)->swarmer();
            m_projectileSpeed = body != nullptr ? body->maxSpeed() : 0.0f; // body +0x114
            m_swarmDistance = asProjectile(projectile)->swarmDistance();
            m_swarmSpeed = asProjectile(projectile)->swarmSpeed();
            if (m_swarmSpeed == 0.0f) // MA 0x002e83ac
                m_swarmSpeed = m_projectileSpeed;
            if (asProjectile(projectile)->projectileType() == 2) {
                m_ballistic = true;
                m_projectileAccel = static_cast<float>(math::abs(body != nullptr ? body->gravity().y : 0.0f));
            } else {
                m_projectileAccel = body != nullptr ? body->maxAccel() : 0.0f; // body +0x11c
            }
            m_library->destroyEntityTree(*projectile); // MA 0x0006c840
        }
    }
    if (m_barrelTemplate != 0) {
        MoeEntity* barrel = world.spawnTemplate(m_library, m_barrelTemplate, false, false, true);
        if (barrel != nullptr) {
            m_barrelClass = asBarrel(barrel)->barrelClass();
            m_barrelClassName = asBarrel(barrel)->barrelClassName();
            m_library->destroyEntityTree(*barrel);
        }
    }
    return true;
}

// MA 0x00113650 (unnamed; OpenMA: MAWpnGrp::PreActivate)
bool MAWpnGrp::preActivate() {
    bool ok = true;
    World& world = World::get(); // MA 0x000cb000
    if (m_projectileTemplate != 0) {
        MoeEntity* projectile = world.spawnTemplate(m_library, m_projectileTemplate, true, true, false);
        if (projectile == nullptr) {
            ok = false;
        } else {
            ok = m_library->preActivateTree(*projectile); // MA 0x0006be30
            m_library->destroyEntityTree(*projectile);
        }
    }
    const bool base = MAEntity::preActivate(); // MA 0x00011690
    return base && ok;
}

// MA 0x00113280 (unnamed; OpenMA: MAWpnGrp::CopyFrom). The original asks
// IsKindOf(MAWpnGrp) of src, ignores the answer and copies whatever lies
// there. OpenMA: copied from an MAWpnGrp only.
void MAWpnGrp::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(weapon_ids::MAWpnGrp()) && src.standInFor() == 0) {
        const auto& g = static_cast<const MAWpnGrp&>(src);
        m_barrelTemplate = g.m_barrelTemplate;
        m_projectileTemplate = g.m_projectileTemplate;
        if (!keepIdentity) {
            m_weaponBay = g.m_weaponBay;
            m_fireClass = g.m_fireClass;
            m_upgradeLevel = g.m_upgradeLevel;
        }
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00113160 MAWpnGrp::GetClassInfo
const moe::ClassInfo* MAWpnGrp::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAWpnGrp");
    return info;
}

// MA 0x00113920 MAWpnGrp::SaveProperties
bool MAWpnGrp::saveProperties(moe::PropertyBag& bag) {
    bag.set("BarrelTemplate", Variant::makeUInt32(m_barrelTemplate));
    bag.set("ProjectileTemplate", Variant::makeUInt32(m_projectileTemplate));
    bag.set("WeaponFireClass", Variant::makeInt32(m_fireClass));
    bag.set("WpnUpgradeLevel", Variant::makeInt32(m_upgradeLevel));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00113d90 MAWpnGrp::LoadProperties
bool MAWpnGrp::loadProperties(const moe::PropertyBag& bag) {
    m_barrelTemplate = bag.get("BarrelTemplate", Variant::makeUInt32(m_barrelTemplate)).asUInt32();
    m_projectileTemplate =
        bag.get("ProjectileTemplate", Variant::makeUInt32(m_projectileTemplate)).asUInt32();
    m_fireClass = bag.get("WeaponFireClass", Variant::makeInt32(m_fireClass)).asInt32();
    m_upgradeLevel = bag.get("WpnUpgradeLevel", Variant::makeInt32(m_upgradeLevel)).asInt32();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x00113240 MAWpnGrp::FindBayStateCallback
bool MAWpnGrp::findBayStateCallback(MoeEntity& entity, std::uint32_t bay) {
    if (!entity.isKindOf(weapon_ids::MAModSubObjectState()))
        return true;
    const std::uint32_t flags = static_cast<const MAModSubObjectState*>(&entity)->subObjState(); // +0xe0
    if ((flags & MAModSubObjectState::weaponBayBit(bay)) == 0) // MA 0x0015d870
        return true;
    g_foundBayState = &entity;
    return false;
}

// MA 0x001135b0 (named MAWpnGrp::GetBarrel; OpenMA: FindBayNode). The class
// test of the state found is made and ignored.
engine::SceneNode* MAWpnGrp::findBayNode(MoeEntity* entity, std::uint32_t bay) {
    while (entity != nullptr && !entity->isKindOf(weapon_ids::MACorporal()))
        entity = entity->parent();
    MACorporal* corporal = asCorporal(entity);
    if (corporal == nullptr || corporal->modifierTree() == nullptr)
        return nullptr;
    g_foundBayState = nullptr;
    engine::traversePostOrder(*corporal->modifierTree(), // MA 0x0006d900
                              [bay](MoeEntity& e) { return findBayStateCallback(e, bay); });
    if (g_foundBayState == nullptr)
        return nullptr;
    // An MAModSubObjectState is an MAModSubObject: its slot 29.
    return static_cast<MAModSubObject*>(g_foundBayState)->node();
}

// MA 0x00113630 (unnamed; OpenMA: MAWpnGrp::GetBarrel). The class test is
// made and ignored.
MoeEntity* MAWpnGrp::barrel() const {
    return child();
}

// MA 0x00113770 (unnamed; OpenMA: MAWpnGrp::UpdateBayNode)
engine::SceneNode* MAWpnGrp::updateBayNode() {
    m_bayNode = findBayNode(this, m_weaponBay);
    return m_bayNode;
}

// MA 0x00113790 MAWpnGrp::Fire
bool MAWpnGrp::fire(const Vec3* aim, bool overheated, std::uint32_t trigger, MoeEntity* target,
                    const Vec3* lead, float value, bool locked) {
    m_bayNode = findBayNode(this, m_weaponBay);
    if (m_bayNode == nullptr)
        return false;
    MABarrel* b = asBarrel(barrel());
    if (b == nullptr) // OpenMA: the original asserts the class
        return false;
    return b->fire(m_projectileTemplate, m_bayNode, overheated, trigger, aim, target, lead, value, locked,
                   false, 0.0f, false); // MA 0x0010b510
}

// MA 0x00113810 MAWpnGrp::FireEffectOnly
bool MAWpnGrp::fireEffectOnly(bool overheated, std::uint32_t trigger, float value) {
    m_bayNode = findBayNode(this, m_weaponBay);
    if (m_bayNode == nullptr)
        return false;
    MABarrel* b = asBarrel(barrel());
    if (b == nullptr) // OpenMA: the original asserts the class
        return false;
    return b->fire(m_projectileTemplate, m_bayNode, overheated, trigger, nullptr, nullptr, nullptr, value,
                   true, false, 0.0f, false); // MA 0x0010b510
}

} // namespace ma::game
