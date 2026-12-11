#include "game/mission/actions/MAActionAI.h"

#include "engine/moe/MoeEntitySet.h"
#include "game/ai/MAAIBrain.h"
#include "game/mech/MAMover.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/structures/MASpawner.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016ae30 (unnamed; the constructor)
MAActionAI::MAActionAI() {
    markAsSubclass();
}

// MA 0x0016b0f0 MAActionAI::Create
std::unique_ptr<MoeEntity> MAActionAI::create() {
    return std::make_unique<MAActionAI>();
}

// MA 0x0016ae60 (scalar deleting), MA 0x0016acd0 (the destructor)
MAActionAI::~MAActionAI() = default;

// MA 0x0016b3e0 (named maybe_MAActionAI::PostLoad)
bool MAActionAI::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_entityUid != 0 && findInLibrary(m_entityUid) == nullptr) {
        error = "AI Entity is not found in current database";
        return false;
    }
    if (m_setUid == 0 || findInLibrary(m_setUid) != nullptr)
        return true;
    error = "AI enable/disable set does not exist";
    return false;
}

// MA 0x0016ad40
const char* MAActionAI::typeName() const {
    return "Action - Entity Enable/Disable";
}

// MA 0x0016acf0 MAActionAI::CopyFrom. OpenMA: from an MAActionAI only (the
// original reads src's fields unchecked).
void MAActionAI::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionAI"))) {
        const auto& s = static_cast<const MAActionAI&>(src);
        m_setUid = s.m_setUid;
        m_enable = s.m_enable;
        m_entityUid = s.m_entityUid;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016acc0 MAActionAI::GetClassInfo
const moe::ClassInfo* MAActionAI::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionAI");
    return info;
}

// Inlined twice in MA 0x0016af80 MAActionAI::Execute.
void MAActionAI::apply(MoeEntity* target) {
    if (target->isKindOf(action_ids::MASpawner())) {
        static_cast<MASpawner*>(target)->setEnabled(m_enable); // MA 0x00119280
        return;
    }
    if (target->isKindOf(action_ids::MAMover())) {
        MAAIBrain* brain = static_cast<MAMover*>(target)->brain(); // slot 42 (+0xa8)
        if (brain != nullptr && brain->m_awake != m_enable)        // MAAIBrain +0x84
            brain->m_awake = m_enable;
        return;
    }
    if (target->isKindOf(action_ids::MATrigger()))
        static_cast<MATrigger*>(target)->setEnabled(m_enable); // MA 0x001759a0 // MA 0x001759a0
}

// MA 0x0016af80 MAActionAI::Execute
void MAActionAI::perform(MoeEntity* /*source*/) {
    if (m_setUid != 0) {
        if (engine::MoeEntitySet* set = asSet(findInLibrary(m_setUid))) {
            const std::vector<std::uint32_t>& members = set->members();
            for (std::size_t i = 0; i < members.size(); ++i) {
                if (MoeEntity* member = findInLibrary(members[i]))
                    apply(member);
            }
        }
    }
    if (m_entityUid == 0)
        return;
    if (MoeEntity* entity = findInLibrary(m_entityUid))
        apply(entity);
}

// MA 0x0016b1d0 MAActionAI::SaveProperties
bool MAActionAI::saveProperties(moe::PropertyBag& bag) {
    bag.set("AISet", Variant::makeUInt32(m_setUid));
    bag.set("EnableAI", Variant::makeInt32(m_enable ? 1 : 0));
    bag.set("ActionEntity", Variant::makeUInt32(m_entityUid));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016b480 MAActionAI::LoadProperties
bool MAActionAI::loadProperties(const moe::PropertyBag& bag) {
    m_setUid = bag.get("AISet", Variant::makeUInt32(m_setUid)).asUInt32();
    m_enable = bag.get("EnableAI", Variant::makeInt32(m_enable ? 1 : 0)).asInt32() != 0;
    m_entityUid = bag.get("ActionEntity", Variant::makeUInt32(m_entityUid)).asUInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
