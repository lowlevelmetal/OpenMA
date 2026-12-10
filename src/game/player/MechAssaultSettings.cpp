#include "game/player/MechAssaultSettings.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x0016f570 (the constructor)
MechAssaultSettings::MechAssaultSettings() {
    m_flags = (m_flags & 0xffffff57u) | engine::moe_flag::Flag100;
}

// MA 0x0016f470 (the destructor)
MechAssaultSettings::~MechAssaultSettings() = default;

// MA 0x0016f6e0 MechAssaultSettings::Create
std::unique_ptr<MoeEntity> MechAssaultSettings::create() {
    return std::make_unique<MechAssaultSettings>();
}

// MA 0x0016f460 MechAssaultSettings::GetClassInfo
const moe::ClassInfo* MechAssaultSettings::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MechAssaultSettings");
    return info;
}

// MA 0x0016f4d0
const char* MechAssaultSettings::typeName() const {
    return "Mech Assault Settings";
}

// MA 0x0016f490 MechAssaultSettings::CopyFrom
void MechAssaultSettings::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // OpenMA: only from another MechAssaultSettings (the original copies the
    // fields of whatever it is given).
    if (const MechAssaultSettings* s = asMechAssaultSettings(&src)) {
        m_mechLives = s->m_mechLives;
        m_respawnSpot = s->m_respawnSpot;
        m_reloadMission = s->m_reloadMission;
    }
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x0016f7d0 MechAssaultSettings::SaveProperties
bool MechAssaultSettings::saveProperties(moe::PropertyBag& bag) {
    bag.set("MechLives", Variant::makeInt32(m_mechLives));
    bag.set("RespawnSpot", Variant::makeInt32(m_respawnSpot ? 1 : 0));
    bag.set("ReloadMsn", Variant::makeInt32(m_reloadMission ? 1 : 0));
    return MoeEntity::saveProperties(bag);
}

// MA 0x0016f9e0 MechAssaultSettings::LoadProperties
bool MechAssaultSettings::loadProperties(const moe::PropertyBag& bag) {
    m_mechLives = bag.get("MechLives", Variant::makeInt32(m_mechLives)).asInt32();
    m_respawnSpot = bag.get("RespawnSpot", Variant::makeInt32(m_respawnSpot ? 1 : 0)).asInt32() != 0;
    m_reloadMission = bag.get("ReloadMsn", Variant::makeInt32(m_reloadMission ? 1 : 0)).asInt32() != 0;
    return MoeEntity::loadProperties(bag);
}

MechAssaultSettings* asMechAssaultSettings(MoeEntity* entity) {
    if (entity == nullptr || !entity->isKindOf(classId("MechAssaultSettings")))
        return nullptr;
    return static_cast<MechAssaultSettings*>(entity);
}

const MechAssaultSettings* asMechAssaultSettings(const MoeEntity* entity) {
    return asMechAssaultSettings(const_cast<MoeEntity*>(entity));
}

} // namespace ma::game
