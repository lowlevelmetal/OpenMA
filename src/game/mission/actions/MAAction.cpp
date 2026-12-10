#include "game/mission/actions/MAAction.h"

#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntitySet.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/triggers/MATrigger.h"

namespace ma::game {

using engine::MoeEntity;

// MA 0x0016f220 (unnamed; the constructor)
MAAction::MAAction() = default;

// MA 0x0016f2a0 MAAction::Create
std::unique_ptr<MoeEntity> MAAction::create() {
    return std::make_unique<MAAction>();
}

// MA 0x0016f370 MAAction::ScalarDeletingDtor, MA 0x0016f240 (the destructor)
MAAction::~MAAction() = default;

// MA 0x0016f390 MAAction::IsValidParent, its copy MA 0x00104520
bool MAAction::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(action_ids::MAGroup()) || parent->isKindOf(action_ids::MATrigger());
}

// MA 0x0016f290
const char* MAAction::typeName() const {
    return "Action (Generic)";
}

// MA 0x0016f260 MAAction::CopyFrom
void MAAction::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MoeEntity::copyFrom(src, keepIdentity); // MA 0x0006e430
}

// MA 0x0016f210 MAAction::GetClassInfo
const moe::ClassInfo* MAAction::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAAction");
    return info;
}

// MA 0x00011b30 (no-op)
void MAAction::perform(MoeEntity* /*source*/) {}

MoeEntity* MAAction::findInLibrary(std::uint32_t uid) const {
    if (m_library == nullptr)
        return nullptr;
    return m_library->findByUid(uid, true); // MA 0x0006bf50
}

engine::MoeEntitySet* MAAction::asSet(MoeEntity* entity) {
    return engine::MoeEntitySet::fromEntity(entity);
}

// MA 0x00169a00
void MAAction::replaceTargetUids(std::uint32_t& setUid, std::uint32_t& entityUid, std::uint32_t oldUid,
                                 std::uint32_t newUid) {
    if (setUid == oldUid)
        setUid = newUid;
    if (entityUid == oldUid)
        entityUid = newUid;
    MoeEntity::replaceSetMember(oldUid, newUid); // MA 0x0006dac0
}

void MAAction::markAsSubclass() {
    m_flags |= engine::moe_flag::Group;
}

} // namespace ma::game
