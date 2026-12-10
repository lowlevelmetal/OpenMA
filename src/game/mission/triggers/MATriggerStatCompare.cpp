#include "game/mission/triggers/MATriggerStatCompare.h"

#include "engine/bootstrap/Registry.h"
#include "game/mission/MissionStats.h"
#include "game/mission/triggers/G28Pending.h"
#include "game/mission/triggers/MATrigger.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016fee0 MATriggerStatCompare::MATriggerStatCompare
MATriggerStatCompare::MATriggerStatCompare() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00170170 MATriggerStatCompare::Create
std::unique_ptr<MoeEntity> MATriggerStatCompare::create() {
    return std::make_unique<MATriggerStatCompare>();
}

// MA 0x0016ff30 (scalar deleting), MA 0x0016fc20 (the destructor)
MATriggerStatCompare::~MATriggerStatCompare() = default;

// MA 0x0016fcb0 (unnamed)
const char* MATriggerStatCompare::typeName() const {
    return "Trigger Stat Comparison";
}

// MA 0x001700e0 MATriggerStatCompare::Update
void MATriggerStatCompare::update(std::uint32_t dtMs) {
    MATrigger::update(dtMs); // MA 0x00127c00 (nothing)
    if (isIdle())            // MA 0x00175950
        return;
    if (m_stat >= 0 && compare(MANationStats::get(m_stat, m_nation), m_value, m_compare)) {
        fire(false); // MA 0x00175c10
        return;
    }
    if (m_globalStat < 0)
        return;
    if (compare(MAGlobalStats::get(m_globalStat), m_value, m_compare))
        fire(false);
}

// MA 0x0016fc40 MATriggerStatCompare::CopyFrom. OpenMA: from this class only
// (the original ignores the answer of its IsKindOf).
void MATriggerStatCompare::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerStatCompare"))) {
        const auto& t = static_cast<const MATriggerStatCompare&>(src);
        m_stat = t.m_stat;
        m_globalStat = t.m_globalStat;
        m_value = t.m_value;
        m_compare = t.m_compare;
        m_nation = t.m_nation;
    }
    MATrigger::copyFrom(src, keepIdentity); // MA 0x001758e0
}

// MA 0x0016fc10 MATriggerStatCompare::GetClassInfo
const moe::ClassInfo* MATriggerStatCompare::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerStatCompare");
    return info;
}

// MA 0x00170220 MATriggerStatCompare::SaveProperties
bool MATriggerStatCompare::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_nStat", Variant::makeInt32(m_stat));
    bag.set("m_nGlobalStat", Variant::makeInt32(m_globalStat));
    bag.set("m_nValue", Variant::makeInt32(m_value));
    bag.set("m_nCompare", Variant::makeInt32(m_compare));
    bag.set("m_nNation", Variant::makeInt32(m_nation));
    return MATrigger::saveProperties(bag); // MA 0x00175ff0
}

// MA 0x00170550 MATriggerStatCompare::LoadProperties
bool MATriggerStatCompare::loadProperties(const moe::PropertyBag& bag) {
    m_stat = bag.get("m_nStat", Variant::makeInt32(m_stat)).asInt32();
    m_globalStat = bag.get("m_nGlobalStat", Variant::makeInt32(m_globalStat)).asInt32();
    m_value = bag.get("m_nValue", Variant::makeInt32(m_value)).asInt32();
    m_compare = bag.get("m_nCompare", Variant::makeInt32(m_compare)).asInt32();
    m_nation = bag.get("m_nNation", Variant::makeInt32(m_nation)).asInt32();
    return MATrigger::loadProperties(bag); // MA 0x00176340
}

// MA 0x0016fe70 MATriggerStatCompare::Compare
bool MATriggerStatCompare::compare(std::int32_t stat, std::int32_t value, std::int32_t how) {
    switch (how) {
    case kLess:
        return stat < value;
    case kEqual:
        return stat == value;
    case kGreater:
        return value < stat;
    case kNotEqual:
        return stat != value;
    default:
        return false;
    }
}

} // namespace ma::game
