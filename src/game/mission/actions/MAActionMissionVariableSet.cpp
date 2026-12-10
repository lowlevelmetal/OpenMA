#include "game/mission/actions/MAActionMissionVariableSet.h"

#include "game/mission/MissionState.h"
#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x001692f0 (unnamed; the constructor)
MAActionMissionVariableSet::MAActionMissionVariableSet() {
    markAsSubclass();
}

// MA 0x00169410 MAActionMissionVariableSet::Create
std::unique_ptr<MoeEntity> MAActionMissionVariableSet::create() {
    return std::make_unique<MAActionMissionVariableSet>();
}

// MA 0x00169320 (scalar deleting), MA 0x00169170 (the destructor)
MAActionMissionVariableSet::~MAActionMissionVariableSet() = default;

// MA 0x001691d0
const char* MAActionMissionVariableSet::typeName() const {
    return "Action - Set Mission Variable";
}

// MA 0x00169190 MAActionMissionVariableSet::CopyFrom. OpenMA: from an
// MAActionMissionVariableSet only (the original reads src's fields
// unchecked).
void MAActionMissionVariableSet::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(engine::classId("MAActionMissionVariableSet"))) {
        const auto& s = static_cast<const MAActionMissionVariableSet&>(src);
        m_variable = s.m_variable;
        m_state = s.m_state;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00169160 MAActionMissionVariableSet::GetClassInfo
const moe::ClassInfo* MAActionMissionVariableSet::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionMissionVariableSet");
    return info;
}

// MA 0x001692d0 MAActionMissionVariableSet::Execute
void MAActionMissionVariableSet::perform(MoeEntity* /*source*/) {
    if (m_variable >= 0 && m_variable < 30)
        MissionState::get().setVariable(
            m_variable, static_cast<std::uint8_t>(m_state)); // 0x388670 // the byte array 0x388670
}

// MA 0x001694e0 MAActionMissionVariableSet::SaveProperties
bool MAActionMissionVariableSet::saveProperties(moe::PropertyBag& bag) {
    bag.set("MissionVariableSet", Variant::makeInt32(m_variable));
    bag.set("VariableState", Variant::makeInt32(m_state ? 1 : 0));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00169660 MAActionMissionVariableSet::LoadProperties
bool MAActionMissionVariableSet::loadProperties(const moe::PropertyBag& bag) {
    m_variable = bag.get("MissionVariableSet", Variant::makeInt32(m_variable)).asInt32();
    m_state = bag.get("VariableState", Variant::makeInt32(m_state ? 1 : 0)).asInt32() != 0;
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
