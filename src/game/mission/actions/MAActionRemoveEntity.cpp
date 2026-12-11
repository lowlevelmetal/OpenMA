#include "game/mission/actions/MAActionRemoveEntity.h"

#include "engine/moe/MoeEntitySet.h"
#include "game/mech/MAMessages.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/MAAction.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00169a30 (unnamed; the constructor)
MAActionRemoveEntity::MAActionRemoveEntity() {
    markAsSubclass();
}

// MA 0x00169c00 MAActionRemoveEntity::Create
std::unique_ptr<MoeEntity> MAActionRemoveEntity::create() {
    return std::make_unique<MAActionRemoveEntity>();
}

// MA 0x00169a60 (scalar deleting), MA 0x00169800 (the destructor)
MAActionRemoveEntity::~MAActionRemoveEntity() = default;

// MA 0x00169ef0 (named maybe_MAActionRemoveEntity::PostLoad)
bool MAActionRemoveEntity::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_entityUid != 0 && findInLibrary(m_entityUid) == nullptr) {
        error = "Remove entity is not found in current database";
        return false;
    }
    if (m_setUid == 0 || findInLibrary(m_setUid) != nullptr)
        return true;
    error = "Remove entity set is not found in current database";
    return false;
}

// MA 0x00169870
const char* MAActionRemoveEntity::typeName() const {
    return "Action Remove Entity";
}

// MA 0x00169a00
void MAActionRemoveEntity::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    replaceTargetUids(m_setUid, m_entityUid, oldUid, newUid);
}

// MA 0x00169820 MAActionRemoveEntity::CopyFrom. OpenMA: from an
// MAActionRemoveEntity only (the original reads src's fields unchecked).
void MAActionRemoveEntity::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionRemoveEntity"))) {
        const auto& s = static_cast<const MAActionRemoveEntity&>(src);
        m_setUid = s.m_setUid;
        m_entityUid = s.m_entityUid;
        m_showKillEffect = s.m_entityUid != 0; // the original's: src +0x78, not +0x7c
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x001697f0 MAActionRemoveEntity::GetClassInfo
const moe::ClassInfo* MAActionRemoveEntity::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionRemoveEntity");
    return info;
}

// MA 0x00169950 (unnamed; OpenMA: RemoveOne)
void MAActionRemoveEntity::removeOne(MoeEntity* entity) {
    if (entity == nullptr)
        return;
    if (m_showKillEffect && entity->isKindOf(action_ids::MACorporal())) {
        MADestroyedMsg msg(entity, this); // MA 0x00186ed0 (and MA 0x00186f40 at the end)
        msg.flag18 = m_showKillEffect;    // +0x18
        msg.post();                       // MA 0x00186fc0
        return;
    }
    entity->setPendingDelete(true); // MA 0x0006d6a0
}

// MA 0x00169b80 MAActionRemoveEntity::Execute
void MAActionRemoveEntity::perform(MoeEntity* /*source*/) {
    MoeEntity* entity = m_entityUid != 0 ? findInLibrary(m_entityUid) : nullptr;
    MoeEntity* setEntity = m_setUid != 0 ? findInLibrary(m_setUid) : nullptr;
    if (entity != nullptr)
        removeOne(entity);
    if (engine::MoeEntitySet* set = asSet(setEntity)) {
        const std::vector<std::uint32_t>& members = set->members();
        for (std::size_t i = 0; i < members.size(); ++i) {
            if (MoeEntity* member = findInLibrary(members[i]))
                removeOne(member);
        }
    }
}

// MA 0x00169ce0 MAActionRemoveEntity::SaveProperties
bool MAActionRemoveEntity::saveProperties(moe::PropertyBag& bag) {
    bag.set("ActionSet", Variant::makeUInt32(m_setUid));
    bag.set("ActionEntity", Variant::makeUInt32(m_entityUid));
    bag.set("ShowKillEffect", Variant::makeInt32(m_showKillEffect ? 1 : 0));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00169f90 MAActionRemoveEntity::LoadProperties
bool MAActionRemoveEntity::loadProperties(const moe::PropertyBag& bag) {
    m_setUid = bag.get("ActionSet", Variant::makeUInt32(m_setUid)).asUInt32();
    m_entityUid = bag.get("ActionEntity", Variant::makeUInt32(m_entityUid)).asUInt32();
    m_showKillEffect = bag.get("ShowKillEffect", Variant::makeInt32(m_showKillEffect ? 1 : 0)).asInt32() != 0;
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
