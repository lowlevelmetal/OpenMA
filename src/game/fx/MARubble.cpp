#include "game/fx/MARubble.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x0012faa0 MARubble::MARubble
MARubble::MARubble() = default;

// MA 0x0012fd20 (scalar deleting), MA 0x0012fae0
MARubble::~MARubble() = default;

// MA 0x0012fc30 MARubble::Create
std::unique_ptr<MoeEntity> MARubble::create() {
    return std::make_unique<MARubble>();
}

// MA 0x0012fbc0
const char* MARubble::typeName() const {
    return "Rubble";
}

// MA 0x0012fa90 MARubble::GetClassInfo
const moe::ClassInfo* MARubble::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MARubble");
    return info;
}

// MA 0x0012fe10 MARubble::Update
void MARubble::update(std::uint32_t dtMs) {
    MAEffect::update(dtMs);                                     // MA 0x001312f0
    const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x364608
    if (m_startTime == 0)
        m_startTime = now;
    if (m_accumulationTime + m_startTime < now)
        m_damage = 0;
}

// MA 0x0012fbd0 MARubble::CopyFrom. The original asks IsKindOf(MARubble) of
// the source and ignores the answer. OpenMA: copied only from an MARubble.
void MARubble::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MARubble"))) {
        const auto& s = static_cast<const MARubble&>(src);
        m_damage = s.m_damage;
        m_accumulationTime = s.m_accumulationTime;
    }
    MAEffect::copyFrom(src, keepIdentity); // MA 0x00130970
}

// MA 0x0012fe50 MARubble::SaveProperties
bool MARubble::saveProperties(moe::PropertyBag& bag) {
    bag.set("Damage", Variant::makeUInt32(m_damage));
    bag.set("AccumulationTime", Variant::makeUInt32(m_accumulationTime));
    return MAEffect::saveProperties(bag); // MA 0x00131490
}

// MA 0x0012ffd0 MARubble::LoadProperties
bool MARubble::loadProperties(const moe::PropertyBag& bag) {
    m_damage = bag.get("Damage", Variant::makeUInt32(m_damage)).asUInt32();
    m_accumulationTime = bag.get("AccumulationTime", Variant::makeUInt32(m_accumulationTime)).asUInt32();
    return MAEffect::loadProperties(bag); // MA 0x00131740
}

} // namespace ma::game
