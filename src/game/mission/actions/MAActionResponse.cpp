#include "game/mission/actions/MAActionResponse.h"

#include "engine/moe/MoeEntitySet.h"
#include "game/entity/MACorporal.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/MAAction.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016b800 (unnamed; the constructor)
MAActionResponse::MAActionResponse() {
    markAsSubclass();
}

// MA 0x0016ba30 MAActionResponse::Create
std::unique_ptr<MoeEntity> MAActionResponse::create() {
    return std::make_unique<MAActionResponse>();
}

// MA 0x0016b830 (scalar deleting), MA 0x0016b6c0 (the destructor)
MAActionResponse::~MAActionResponse() = default;

// MA 0x0016bd20 (named maybe_MAActionResponse::PostLoad)
bool MAActionResponse::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_entityUid != 0 && findInLibrary(m_entityUid) == nullptr) {
        error = "AI Entity is not found in current database";
        return false;
    }
    if (m_setUid == 0 || findInLibrary(m_setUid) != nullptr)
        return true;
    error = "Response set does not exist";
    return false;
}

// MA 0x0016b730
const char* MAActionResponse::typeName() const {
    return "Action - Object Response";
}

// MA 0x0016b6e0 MAActionResponse::CopyFrom. OpenMA: from an MAActionResponse
// only (the original reads src's fields unchecked).
void MAActionResponse::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionResponse"))) {
        const auto& s = static_cast<const MAActionResponse&>(src);
        m_setUid = s.m_setUid;
        m_entityUid = s.m_entityUid;
        m_activate = s.m_activate;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016b6b0 MAActionResponse::GetClassInfo
const moe::ClassInfo* MAActionResponse::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionResponse");
    return info;
}

// Inlined twice in MA 0x0016b950 MAActionResponse::Execute. OpenMA: a
// stand-in of a corporal subclass not ported yet is no MACorporal.
void MAActionResponse::request(MoeEntity* target) const {
    if (target == nullptr || !target->isKindOf(action_ids::MACorporal()))
        return;
    MACorporal* corporal = asCorporal(target);
    if (corporal == nullptr || (corporal->corporalFlags() & corporal_flag::HasRespondStates) == 0)
        return;
    corporal->requestRespondState(m_activate ? 1 : 2); // MA 0x000e7d30
}

// MA 0x0016b950 MAActionResponse::Execute
void MAActionResponse::perform(MoeEntity* /*source*/) {
    if (m_setUid != 0) {
        if (engine::MoeEntitySet* set = asSet(findInLibrary(m_setUid))) {
            const std::vector<std::uint32_t>& members = set->members();
            for (std::size_t i = 0; i < members.size(); ++i)
                request(findInLibrary(members[i]));
        }
    }
    if (m_entityUid != 0)
        request(findInLibrary(m_entityUid));
}

// MA 0x0016bb10 MAActionResponse::SaveProperties
bool MAActionResponse::saveProperties(moe::PropertyBag& bag) {
    bag.set("ResponseSet", Variant::makeUInt32(m_setUid));
    bag.set("ResponseActivate", Variant::makeInt32(m_activate ? 1 : 0));
    bag.set("ActionEntity", Variant::makeUInt32(m_entityUid));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016bdc0 MAActionResponse::LoadProperties
bool MAActionResponse::loadProperties(const moe::PropertyBag& bag) {
    m_setUid = bag.get("ResponseSet", Variant::makeUInt32(m_setUid)).asUInt32();
    m_entityUid = bag.get("ActionEntity", Variant::makeUInt32(m_entityUid)).asUInt32();
    m_activate = bag.get("ResponseActivate", Variant::makeInt32(m_activate ? 1 : 0)).asInt32() != 0;
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
