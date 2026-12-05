#include "engine/physics/MoeDamageRange.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::engine {

using moe::Variant;

// MA 0x002169c0 MoeDamageRange::MoeDamageRange
MoeDamageRange::MoeDamageRange() = default;

// MA 0x00216a60 MoeDamageRange::Create
std::unique_ptr<MoeEntity> MoeDamageRange::create() {
    return std::make_unique<MoeDamageRange>();
}

// MA 0x002169f0 (unnamed; OpenMA: MoeDamageRange::~MoeDamageRange)
MoeDamageRange::~MoeDamageRange() = default;

// MA 0x00216a10 (unnamed)
const char* MoeDamageRange::typeName() const {
    return "Damage Range";
}

// MA 0x00216a20 MoeDamageRange::CopyFrom. OpenMA: the range is taken from a
// damage range only (the original asks IsKindOf, ignores the answer and
// reads src's +0x74 and +0x78 whatever src is).
void MoeDamageRange::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MoeDamageRange"))) {
        const auto& range = static_cast<const MoeDamageRange&>(src);
        m_minRange = range.m_minRange;
        m_maxRange = range.m_maxRange;
    }
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x002169b0 MoeDamageRange::GetClassInfo
const moe::ClassInfo* MoeDamageRange::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeDamageRange");
    return info;
}

// MA 0x00216b60 MoeDamageRange::SaveProperties
bool MoeDamageRange::saveProperties(moe::PropertyBag& bag) {
    bag.set("DamageMinRange", Variant::makeInt32(m_minRange));
    bag.set("DamageMaxRange", Variant::makeInt32(m_maxRange));
    return MoeEntity::saveProperties(bag);
}

// MA 0x00216ce0 MoeDamageRange::LoadProperties
bool MoeDamageRange::loadProperties(const moe::PropertyBag& bag) {
    m_minRange = bag.get("DamageMinRange", Variant::makeInt32(m_minRange)).asInt32();
    m_maxRange = bag.get("DamageMaxRange", Variant::makeInt32(m_maxRange)).asInt32();
    return MoeEntity::loadProperties(bag);
}

} // namespace ma::engine
