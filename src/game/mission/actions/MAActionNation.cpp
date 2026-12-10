#include "game/mission/actions/MAActionNation.h"

#include "engine/moe/MoeEntitySet.h"
#include "game/entity/MAEntity.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "game/world/MAGameState.h"
#include "moe/PropertyBag.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/mech/MAMover.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00168050 (unnamed; the constructor)
MAActionNation::MAActionNation() {
    markAsSubclass();
}

// MA 0x001681f0 MAActionNation::Create
std::unique_ptr<MoeEntity> MAActionNation::create() {
    return std::make_unique<MAActionNation>();
}

// MA 0x00168090 (scalar deleting), MA 0x00167e40 (the destructor)
MAActionNation::~MAActionNation() = default;

// MA 0x00168710 (named maybe_MAActionNation::PostLoad)
bool MAActionNation::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_entityUid != 0 && findInLibrary(m_entityUid) == nullptr) {
        error = "Nation entity is not found in current database";
        return false;
    }
    if (m_setUid == 0 || findInLibrary(m_setUid) != nullptr)
        return true;
    error = "Nation set does not exist";
    return false;
}

// MA 0x00167eb0
const char* MAActionNation::typeName() const {
    return "Action - Nation Set";
}

// MA 0x00167e60 MAActionNation::CopyFrom. OpenMA: from an MAActionNation
// only (the original reads src's fields unchecked).
void MAActionNation::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionNation"))) {
        const auto& s = static_cast<const MAActionNation&>(src);
        m_setUid = s.m_setUid;
        m_entityUid = s.m_entityUid;
        m_nation = s.m_nation;
        m_useTriggerNation = s.m_useTriggerNation;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00167e30 MAActionNation::GetClassInfo
const moe::ClassInfo* MAActionNation::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionNation");
    return info;
}

// MA 0x001682d0 (unnamed; OpenMA: SetEntityNation)
void MAActionNation::setEntityNation(MoeEntity* entity, std::int32_t nation) {
    MAGameState& state = MAGameState::get(); // MA 0x000cbff0
    if (entity->isKindOf(action_ids::MAPlayer()) && player_access::vehicle(entity) != nullptr)
        entity = player_access::vehicle(entity); // MA 0x000d2880, asked twice
    // OpenMA: a stand-in of an MAEntity subclass (a vehicle not ported yet) has
    // no nation to change.
    MAEntity* target = asMAEntity(entity);
    if (target == nullptr)
        return;
    if (nation != 5 && nation != 0)
        trackEntityUid(state, (target->uid())); // MA 0x00107430 // MA 0x00107430
    if (target->nation() != 5 && target->nation() != 0)
        state.forgetEntity(target->uid()); // MA 0x00181fe0
    target->setNation(nation);
}

// MA 0x00168600 MAActionNation::Execute
void MAActionNation::perform(MoeEntity* source) {
    std::int32_t nation = m_nation;
    if (m_useTriggerNation && source != nullptr && source->isKindOf(action_ids::MATrigger())) {
        MoeEntity* triggering = static_cast<MATrigger*>(source)->triggeringEntity(); // MA 0x00175980
        if (triggering != nullptr && triggering->isKindOf(action_ids::MAEntity())) {
            if (const MAEntity* entity = asMAEntity(triggering))
                nation = entity->nation();
        }
    }
    if (m_setUid != 0) {
        if (engine::MoeEntitySet* set = asSet(findInLibrary(m_setUid))) {
            const std::vector<std::uint32_t>& members = set->members();
            for (std::size_t i = 0; i < members.size(); ++i) {
                MoeEntity* member = findInLibrary(members[i]);
                if (member != nullptr && member->isKindOf(action_ids::MAEntity()))
                    setEntityNation(member, nation);
            }
        }
    }
    if (m_entityUid == 0)
        return;
    MoeEntity* entity = findInLibrary(m_entityUid);
    if (entity != nullptr && entity->isKindOf(action_ids::MAEntity()))
        setEntityNation(entity, nation);
}

// MA 0x00168360 MAActionNation::SaveProperties
bool MAActionNation::saveProperties(moe::PropertyBag& bag) {
    bag.set("AISet", Variant::makeUInt32(m_setUid));
    bag.set("ActionEntity", Variant::makeUInt32(m_entityUid));
    bag.set("Nation", Variant::makeInt32(m_nation));
    bag.set("m_bUseTriggerNation", Variant::makeInt32(m_useTriggerNation ? 1 : 0));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x001687b0 MAActionNation::LoadProperties
bool MAActionNation::loadProperties(const moe::PropertyBag& bag) {
    m_setUid = bag.get("AISet", Variant::makeUInt32(m_setUid)).asUInt32();
    m_entityUid = bag.get("ActionEntity", Variant::makeUInt32(m_entityUid)).asUInt32();
    m_nation = bag.get("Nation", Variant::makeInt32(m_nation)).asInt32();
    m_useTriggerNation =
        bag.get("m_bUseTriggerNation", Variant::makeInt32(m_useTriggerNation ? 1 : 0)).asInt32() != 0;
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
