#include "game/ai/MAAttack.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x001254f0 (the constructor)
MAAttack::MAAttack() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001256c0 MAAttack::Create
std::unique_ptr<MoeEntity> MAAttack::create() {
    return std::make_unique<MAAttack>();
}

// MA 0x00125540 MAAttack::ScalarDeletingDtor, MA 0x00125360
MAAttack::~MAAttack() = default;

// MA 0x00125380
const char* MAAttack::typeName() const {
    return "AI Behavior - Attack";
}

// MA 0x00124620 (named MAEntityShared_Activate_124620)
bool MAAttack::activate() {
    return activateWithTarget(m_attackUid);
}

// MA 0x00125490 MAAttack::CopyFrom. OpenMA: the fields are read only from
// another MAAttack (the original's kind test is an assertion whose answer
// is dropped).
void MAAttack::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAAttack"))) {
        const auto& a = static_cast<const MAAttack&>(src);
        m_attackUid = a.m_attackUid;
        m_attackSet = a.m_attackSet;
        m_attackPlayer = a.m_attackPlayer;
        m_attackTimeout = a.m_attackTimeout;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00125350 MAAttack::GetClassInfo
const moe::ClassInfo* MAAttack::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAAttack");
    return info;
}

// MA 0x001257b0 MAAttack::SaveProperties
bool MAAttack::saveProperties(moe::PropertyBag& bag) {
    bag.set("AttackUID", Variant::makeUInt32(m_attackUid));
    bag.set("AttackSet", Variant::makeUInt32(m_attackSet));
    bag.set("AttackTimeout", Variant::makeFloat(m_attackTimeout));
    bag.set("AttackPlayer", Variant::makeUInt32(m_attackPlayer));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00125a50 MAAttack::LoadProperties: AsFloat's x87 result stored as a
// float.
bool MAAttack::loadProperties(const moe::PropertyBag& bag) {
    m_attackUid = bag.get("AttackUID", Variant::makeUInt32(m_attackUid)).asUInt32();
    m_attackSet = bag.get("AttackSet", Variant::makeUInt32(m_attackSet)).asUInt32();
    m_attackTimeout = bag.get("AttackTimeout", Variant::makeFloat(m_attackTimeout)).asFloat();
    m_attackPlayer = bag.get("AttackPlayer", Variant::makeUInt32(m_attackPlayer)).asUInt32();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

} // namespace ma::game
