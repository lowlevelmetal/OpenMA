#include "game/mission/actions/MAActionStatInc.h"

#include "game/mission/MissionStats.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00166d30 (unnamed; the constructor)
MAActionStatInc::MAActionStatInc() {
    markAsSubclass();
}

// MA 0x00166f10 MAActionStatInc::Create
std::unique_ptr<MoeEntity> MAActionStatInc::create() {
    return std::make_unique<MAActionStatInc>();
}

// MA 0x00166d60 (scalar deleting), MA 0x00166b20 (the destructor)
MAActionStatInc::~MAActionStatInc() = default;

// MA 0x00166b90
const char* MAActionStatInc::typeName() const {
    return "Action - Stat Increment";
}

// MA 0x00166b40 MAActionStatInc::CopyFrom. OpenMA: from an MAActionStatInc
// only (the original reads src's fields unchecked).
void MAActionStatInc::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionStatInc"))) {
        const auto& s = static_cast<const MAActionStatInc&>(src);
        m_stat = s.m_stat;
        m_globalStat = s.m_globalStat;
        m_amount = s.m_amount;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00166b10 MAActionStatInc::GetClassInfo
const moe::ClassInfo* MAActionStatInc::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionStatInc");
    return info;
}

// MA 0x00166e80 MAActionStatInc::Execute
void MAActionStatInc::perform(MoeEntity* source) {
    if (m_stat != -1 && source != nullptr && source->isKindOf(action_ids::MATrigger())) {
        for (MoeEntity* e = static_cast<MATrigger*>(source)->triggeringEntity(); e != nullptr;
             e = e->parent()) {
            if (e->isExactly(action_ids::MAPlayer())) {
                player_access::addStat(e, m_stat, m_amount); // MA 0x000e5850 // MA 0x000e5850
                break;
            }
        }
    }
    if (m_globalStat == -1)
        return;
    const std::int32_t amount = m_amount;
    const std::int32_t current = MAGlobalStats::get(m_globalStat); // MA 0x00103100
    // A 32-bit add that wraps, as the original's.
    const auto sum =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(current) + static_cast<std::uint32_t>(amount));
    MAGlobalStats::set(m_globalStat, sum); // MA 0x00103150 // MA 0x00103150
    (void)MAGlobalStats::get(m_globalStat);
}

// MA 0x00166ff0 MAActionStatInc::SaveProperties
bool MAActionStatInc::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_nStat", Variant::makeInt32(m_stat));
    bag.set("m_nGlobalStat", Variant::makeInt32(m_globalStat));
    bag.set("m_nAmount", Variant::makeInt32(m_amount));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00167200 MAActionStatInc::LoadProperties
bool MAActionStatInc::loadProperties(const moe::PropertyBag& bag) {
    m_stat = bag.get("m_nStat", Variant::makeInt32(m_stat)).asInt32();
    m_globalStat = bag.get("m_nGlobalStat", Variant::makeInt32(m_globalStat)).asInt32();
    m_amount = bag.get("m_nAmount", Variant::makeInt32(m_amount)).asInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
