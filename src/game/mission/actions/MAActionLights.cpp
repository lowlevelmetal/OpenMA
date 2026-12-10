#include "game/mission/actions/MAActionLights.h"

#include "engine/moe/MoeEntitySet.h"
#include "game/entity/MACorporal.h"
#include "game/mission/actions/ActionClassIds.h"
#include "moe/PropertyBag.h"
#include "game/mission/actions/MAAction.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016c6c0 (unnamed; the constructor)
MAActionLights::MAActionLights() {
    markAsSubclass();
}

// MA 0x0016c840 MAActionLights::Create
std::unique_ptr<MoeEntity> MAActionLights::create() {
    return std::make_unique<MAActionLights>();
}

// MA 0x0016c700 (scalar deleting), MA 0x0016c510 (the destructor)
MAActionLights::~MAActionLights() = default;

// MA 0x0016caa0 (named maybe_MAActionLights::PostLoad)
bool MAActionLights::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_setUid == 0 || findInLibrary(m_setUid) != nullptr)
        return true;
    error = "Light set does not exist";
    return false;
}

// MA 0x0016c570
const char* MAActionLights::typeName() const {
    return "Lights";
}

// MA 0x0016c530 MAActionLights::CopyFrom. OpenMA: from an MAActionLights only
// (the original reads src's fields unchecked).
void MAActionLights::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionLights"))) {
        const auto& s = static_cast<const MAActionLights&>(src);
        m_setUid = s.m_setUid;
        m_action = s.m_action;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016c500 MAActionLights::GetClassInfo
const moe::ClassInfo* MAActionLights::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionLights");
    return info;
}

// MA 0x0016c650 (unnamed; OpenMA: ApplyLightAction). OpenMA: a stand-in of a
// corporal subclass not ported yet is no MACorporal.
void MAActionLights::applyLightAction(MoeEntity* entity, std::int32_t action) {
    if (entity == nullptr || !entity->isKindOf(action_ids::MACorporal()))
        return;
    MACorporal* corporal = asCorporal(entity);
    if (corporal == nullptr)
        return;
    switch (action) {
    case 0:
        corporal->setLightsDisabled(false); // MA 0x000e7de0
        return;
    case 1:
        corporal->setLightsDisabled(true);
        return;
    case 2:
        corporal->setLightsOn(false); // MA 0x000e6300
        return;
    case 3:
        corporal->setLightsOn(true);
        return;
    default:
        return;
    }
}

// MA 0x0016c7e0 MAActionLights::Execute
void MAActionLights::perform(MoeEntity* /*source*/) {
    if (m_setUid == 0)
        return;
    engine::MoeEntitySet* set = asSet(findInLibrary(m_setUid));
    if (set == nullptr)
        return;
    const std::vector<std::uint32_t>& members = set->members();
    for (std::size_t i = 0; i < members.size(); ++i) {
        if (MoeEntity* member = findInLibrary(members[i]))
            applyLightAction(member, m_action);
    }
}

// MA 0x0016c920 MAActionLights::SaveProperties
bool MAActionLights::saveProperties(moe::PropertyBag& bag) {
    bag.set("LightSet", Variant::makeUInt32(m_setUid));
    bag.set("LightAction", Variant::makeInt32(m_action));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016cb00 MAActionLights::LoadProperties
bool MAActionLights::loadProperties(const moe::PropertyBag& bag) {
    m_setUid = bag.get("LightSet", Variant::makeUInt32(m_setUid)).asUInt32();
    m_action = bag.get("LightAction", Variant::makeInt32(m_action)).asInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
