#include "game/entity/MADummyObj.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0017c240 MADummyObj::MADummyObj
MADummyObj::MADummyObj() {
    m_flags = (m_flags & ~ma_flag::NoDamage) | ma_flag::Flag400;
    m_byte80 = 1;
}

// MA 0x0017c130 (the destructor)
MADummyObj::~MADummyObj() = default;

// MA 0x0017c3f0 MADummyObj::Create
std::unique_ptr<MoeEntity> MADummyObj::create() {
    return std::make_unique<MADummyObj>();
}

// MA 0x0017c1e0
const char* MADummyObj::typeName() const {
    return "Dummy Object";
}

// MA 0x0017c120 MADummyObj::GetClassInfo
const moe::ClassInfo* MADummyObj::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MADummyObj");
    return info;
}

// MA 0x0017c1f0 MADummyObj::CopyFrom
void MADummyObj::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks IsKindOf(MADummyObj) of the source and ignores the
    // answer. OpenMA: the position is copied only from an MADummyObj.
    if (!keepIdentity && src.isKindOf(engine::classId("MADummyObj")))
        m_position = static_cast<const MADummyObj&>(src).m_position;
    MAEntity::copyFrom(src, keepIdentity);
}

// MA 0x0017c4a0 MADummyObj::SaveProperties
bool MADummyObj::saveProperties(moe::PropertyBag& bag) {
    bag.set("ObjPosition", Variant::makeVec3(m_position));
    return MAEntity::saveProperties(bag);
}

// MA 0x0017c580 MADummyObj::LoadProperties
bool MADummyObj::loadProperties(const moe::PropertyBag& bag) {
    setPosition(bag.get("ObjPosition", Variant::makeVec3(m_position)).asVec3());
    return MAEntity::loadProperties(bag);
}

} // namespace ma::game
