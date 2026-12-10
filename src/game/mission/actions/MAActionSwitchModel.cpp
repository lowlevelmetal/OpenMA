#include "game/mission/actions/MAActionSwitchModel.h"

#include "engine/scene/SceneNode.h"
#include "engine/scene/SwitchNode.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/entity/Nation.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00165df0 (unnamed; the constructor)
MAActionSwitchModel::MAActionSwitchModel() {
    markAsSubclass();
}

// MA 0x00165fc0 MAActionSwitchModel::Create
std::unique_ptr<MoeEntity> MAActionSwitchModel::create() {
    return std::make_unique<MAActionSwitchModel>();
}

// MA 0x00165e20 (scalar deleting), MA 0x00165cd0 (the destructor)
MAActionSwitchModel::~MAActionSwitchModel() = default;

// MA 0x00165d40
const char* MAActionSwitchModel::typeName() const {
    return "Action - Switch Model";
}

// MA 0x00165cf0 MAActionSwitchModel::CopyFrom. OpenMA: from an
// MAActionSwitchModel only (the original reads src's fields unchecked).
void MAActionSwitchModel::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionSwitchModel"))) {
        const auto& s = static_cast<const MAActionSwitchModel&>(src);
        m_entityUid = s.m_entityUid;
        m_switchIndex = s.m_switchIndex;
        m_useNation = s.m_useNation;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00165cc0 MAActionSwitchModel::GetClassInfo
const moe::ClassInfo* MAActionSwitchModel::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionSwitchModel");
    return info;
}

// MA 0x00165f40 MAActionSwitchModel::Execute
void MAActionSwitchModel::perform(MoeEntity* source) {
    std::int32_t index = m_switchIndex;
    if (m_useNation != 0 && source != nullptr && source->isKindOf(action_ids::MAEntity())) {
        // OpenMA: a stand-in of an MAEntity subclass is no MAEntity here.
        if (const MAEntity* entity = asMAEntity(source))
            index = nation::toTeamIndex(entity->nation()); // MA 0x001032f0
    }
    MoeEntity* target = findInLibrary(m_entityUid);
    if (target == nullptr || !target->isKindOf(action_ids::MACorporal()))
        return;
    const MACorporal* corporal = asCorporal(target);
    engine::SceneNode* node = corporal != nullptr ? corporal->sceneNode() : nullptr;
    if (node != nullptr && node->type() == engine::SceneNodeType::SwitchBasic)
        static_cast<engine::SwitchNode*>(node)->select(index); // MA 0x00058150 // MA 0x00058150
}

// MA 0x001660a0 MAActionSwitchModel::SaveProperties
bool MAActionSwitchModel::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_nEntityID", Variant::makeUInt32(m_entityUid));
    bag.set("m_nSwitchIndex", Variant::makeInt32(m_switchIndex));
    bag.set("m_bUseNation", Variant::makeInt32(m_useNation));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x001662b0 MAActionSwitchModel::LoadProperties
bool MAActionSwitchModel::loadProperties(const moe::PropertyBag& bag) {
    m_entityUid = bag.get("m_nEntityID", Variant::makeUInt32(m_entityUid)).asUInt32();
    m_switchIndex = bag.get("m_nSwitchIndex", Variant::makeInt32(m_switchIndex)).asInt32();
    m_useNation = bag.get("m_bUseNation", Variant::makeInt32(m_useNation)).asInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
