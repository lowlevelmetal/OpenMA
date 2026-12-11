#include "game/ai/MAFollow.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x00124780 (the constructor)
MAFollow::MAFollow() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001248b0 MAFollow::Create
std::unique_ptr<MoeEntity> MAFollow::create() {
    return std::make_unique<MAFollow>();
}

// MA 0x001247c0 MAFollow::ScalarDeletingDtor, MA 0x00124600
MAFollow::~MAFollow() = default;

// MA 0x00124680
const char* MAFollow::typeName() const {
    return "AI Behavior - Follow";
}

// MA 0x00124620 (named MAEntityShared_Activate_124620)
bool MAFollow::activate() {
    return activateWithTarget(m_followUid);
}

// MA 0x00124730 MAFollow::CopyFrom. OpenMA: the fields are read only from
// another MAFollow (the original's kind test is an assertion whose answer
// is dropped).
void MAFollow::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAFollow"))) {
        const auto& f = static_cast<const MAFollow&>(src);
        m_followUid = f.m_followUid;
        m_followRadius = f.m_followRadius;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x001245f0 MAFollow::GetClassInfo
const moe::ClassInfo* MAFollow::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAFollow");
    return info;
}

// MA 0x00124990 MAFollow::SaveProperties
bool MAFollow::saveProperties(moe::PropertyBag& bag) {
    bag.set("FollowUID", Variant::makeUInt32(m_followUid));
    bag.set("FollowRadius", Variant::makeFloat(m_followRadius));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00124b10 MAFollow::LoadProperties: AsFloat's x87 result stored as a
// float.
bool MAFollow::loadProperties(const moe::PropertyBag& bag) {
    m_followUid = bag.get("FollowUID", Variant::makeUInt32(m_followUid)).asUInt32();
    m_followRadius = bag.get("FollowRadius", Variant::makeFloat(m_followRadius)).asFloat();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

} // namespace ma::game
