#include "game/weapons/MAWpnGrpRef.h"

#include "engine/moe/MoeEntityLibrary.h"
#include "game/weapons/WeaponClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

MAWpnGrpRef* asWpnGrpRef(MoeEntity* entity) {
    if (entity == nullptr || entity->standInFor() != 0 || !entity->isKindOf(weapon_ids::MAWpnGrpRef()))
        return nullptr;
    return static_cast<MAWpnGrpRef*>(entity);
}

// MA 0x00127c60 (unnamed; OpenMA: MAWpnGrpRef::MAWpnGrpRef)
MAWpnGrpRef::MAWpnGrpRef() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00127e10 MAWpnGrpRef::Create
std::unique_ptr<MoeEntity> MAWpnGrpRef::create() {
    return std::make_unique<MAWpnGrpRef>();
}

// MA 0x00127ca0 (scalar deleting), MA 0x00127a70 (the destructor)
MAWpnGrpRef::~MAWpnGrpRef() = default;

// MA 0x00128230 (unnamed; OpenMA: MAWpnGrpRef::Validate): MoeEntity's
// template check (MA 0x0006e300); then the library's template library must
// exist (the original falls back to the global 0x00368628, which nothing
// writes), the group template must be found there (FindByUID through the UID
// map) and be of class MAWpnGrp (by name, MA 0x0006ddb0). The error texts are
// the original's, its misspelling included.
bool MAWpnGrpRef::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error))
        return false;
    engine::MoeEntityLibrary* templates = m_library != nullptr ? m_library->templateLibrary() : nullptr;
    if (templates == nullptr) {
        error = "No template database defined for object";
        return false;
    }
    MoeEntity* group = templates->findByUid(m_groupTemplate, true); // MA 0x0006bf50
    if (group == nullptr) {
        error = "Weapon Group not found in template database";
        return false;
    }
    if (!weapon_ids::isKindOfClass(*group, weapon_ids::MAWpnGrp())) {
        error = "Refeference is not a valid Weapon Group class";
        return false;
    }
    return true;
}

// MA 0x00127f00 (unnamed; OpenMA: MAWpnGrpRef::IsValidParent): the class by
// name (MA 0x0006ddb0).
bool MAWpnGrpRef::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return weapon_ids::isKindOfClass(*parent, weapon_ids::MAWeaponLoadout());
}

// MA 0x00127a90
const char* MAWpnGrpRef::typeName() const {
    return "Weapon Group Reference";
}

// MA 0x00127c10 (unnamed; OpenMA: MAWpnGrpRef::CopyFrom). The original asks
// IsKindOf(MAWpnGrpRef) of src, ignores the answer and copies whatever lies
// there. OpenMA: copied from an MAWpnGrpRef only.
void MAWpnGrpRef::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(weapon_ids::MAWpnGrpRef()) && src.standInFor() == 0) {
        const auto& r = static_cast<const MAWpnGrpRef&>(src);
        m_groupTemplate = r.m_groupTemplate;
        m_weaponBay = r.m_weaponBay;
        m_fireClass = r.m_fireClass;
        m_upgradeLevel = r.m_upgradeLevel;
    }
    MoeEntity::copyFrom(src, keepIdentity); // MA 0x0006e430
}

// MA 0x00127a60 MAWpnGrpRef::GetClassInfo
const moe::ClassInfo* MAWpnGrpRef::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAWpnGrpRef");
    return info;
}

// MA 0x00127f90 MAWpnGrpRef::SaveProperties
bool MAWpnGrpRef::saveProperties(moe::PropertyBag& bag) {
    bag.set("WeaponGroupRef", Variant::makeUInt32(m_groupTemplate));
    bag.set("WeaponBay", Variant::makeUInt32(m_weaponBay));
    bag.set("WeaponFireClass", Variant::makeInt32(m_fireClass));
    bag.set("WeaponUpgradeLevel", Variant::makeInt32(m_upgradeLevel));
    return MoeEntity::saveProperties(bag); // MA 0x00071750
}

// MA 0x001283a0 MAWpnGrpRef::LoadProperties
bool MAWpnGrpRef::loadProperties(const moe::PropertyBag& bag) {
    m_groupTemplate = bag.get("WeaponGroupRef", Variant::makeUInt32(m_groupTemplate)).asUInt32();
    m_weaponBay = bag.get("WeaponBay", Variant::makeUInt32(m_weaponBay)).asUInt32();
    m_fireClass = bag.get("WeaponFireClass", Variant::makeInt32(m_fireClass)).asInt32();
    m_upgradeLevel = bag.get("WeaponUpgradeLevel", Variant::makeInt32(m_upgradeLevel)).asInt32();
    return MoeEntity::loadProperties(bag); // MA 0x00071750
}

} // namespace ma::game
