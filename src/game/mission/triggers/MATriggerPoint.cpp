#include "game/mission/triggers/MATriggerPoint.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"
#include "game/mission/triggers/MATrigger.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00175150 (unnamed; the constructor)
MATriggerPoint::MATriggerPoint() = default;

// MA 0x00175370 MATriggerPoint::Create
std::unique_ptr<MoeEntity> MATriggerPoint::create() {
    return std::make_unique<MATriggerPoint>();
}

// MA 0x00175180 (scalar deleting), MA 0x00175020 (the destructor)
MATriggerPoint::~MATriggerPoint() = default;

// MA 0x00175040 (unnamed)
const char* MATriggerPoint::typeName() const {
    return "Trigger Point (Generic)";
}

// MA 0x001750f0 MATriggerPoint::CopyFrom. OpenMA: from a point trigger only
// (the original ignores the answer of its IsKindOf).
void MATriggerPoint::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerPoint"))) {
        const auto& t = static_cast<const MATriggerPoint&>(src);
        m_point = t.m_point;
        m_forceUpToLandHeight = t.m_forceUpToLandHeight;
    }
    MATrigger::copyFrom(src, keepIdentity); // MA 0x001758e0
}

// MA 0x00175010 MATriggerPoint::GetClassInfo
const moe::ClassInfo* MATriggerPoint::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerPoint");
    return info;
}

// MA 0x00175440 MATriggerPoint::SaveProperties
bool MATriggerPoint::saveProperties(moe::PropertyBag& bag) {
    bag.set("TriggerPoint", Variant::makeVec3(m_point));
    bag.set("TriggerForceUpToLandHeight", Variant::makeInt32(m_forceUpToLandHeight ? 1 : 0));
    return MATrigger::saveProperties(bag); // MA 0x00175ff0
}

// MA 0x001755d0 MATriggerPoint::LoadProperties
bool MATriggerPoint::loadProperties(const moe::PropertyBag& bag) {
    m_point = bag.get("TriggerPoint", Variant::makeVec3(m_point)).asVec3(); // MA 0x0006a3b0
    const Variant force = Variant::makeInt32(m_forceUpToLandHeight ? 1 : 0);
    m_forceUpToLandHeight = bag.get("TriggerForceUpToLandHeight", force).asInt32() != 0;
    return MATrigger::loadProperties(bag); // MA 0x00176340
}

} // namespace ma::game
