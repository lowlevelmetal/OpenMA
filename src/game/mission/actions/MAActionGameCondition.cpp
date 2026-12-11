#include "game/mission/actions/MAActionGameCondition.h"

#include "game/mission/actions/MAAction.h"
#include "game/player/GameOptions.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016c1a0 MAActionGameCondition::MAActionGameCondition
MAActionGameCondition::MAActionGameCondition() {
    markAsSubclass();
}

// MA 0x0016c270 MAActionGameCondition::Create
std::unique_ptr<MoeEntity> MAActionGameCondition::create() {
    return std::make_unique<MAActionGameCondition>();
}

// MA 0x0016c320 (scalar deleting), MA 0x0016c210 (the destructor)
MAActionGameCondition::~MAActionGameCondition() = default;

// MA 0x0016c040
const char* MAActionGameCondition::typeName() const {
    return "Action - Game Conditions";
}

// MA 0x0016c000 MAActionGameCondition::CopyFrom. OpenMA: from an
// MAActionGameCondition only (the original reads src's +0x74 unchecked).
void MAActionGameCondition::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(engine::classId("MAActionGameCondition")))
        m_condition = static_cast<const MAActionGameCondition&>(src).m_condition;
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016bff0 MAActionGameCondition::GetClassInfo
const moe::ClassInfo* MAActionGameCondition::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionGameCondition");
    return info;
}

// MA 0x0016c0f0 MAActionGameCondition::Execute
void MAActionGameCondition::perform(MoeEntity* /*source*/) {
    // MA 0x000e5620 GameOptions::Get; +0x11c through MA 0x00216f80 (an
    // /OPT:ICF "+0x11c" setter).
    GameOptions::get().setMissionEndRequest(m_condition);
}

// MA 0x0016c340 MAActionGameCondition::SaveProperties
bool MAActionGameCondition::saveProperties(moe::PropertyBag& bag) {
    bag.set("GameCondition", Variant::makeInt32(m_condition));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016c420 MAActionGameCondition::LoadProperties
bool MAActionGameCondition::loadProperties(const moe::PropertyBag& bag) {
    m_condition = bag.get("GameCondition", Variant::makeInt32(m_condition)).asInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
