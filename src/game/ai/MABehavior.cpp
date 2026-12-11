#include "game/ai/MABehavior.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

// MA 0x00126620 (the constructor)
MABehavior::MABehavior() = default;

// MA 0x001266e0 MABehavior::Create
std::unique_ptr<MoeEntity> MABehavior::create() {
    return std::make_unique<MABehavior>();
}

// MA 0x001267b0 MABehavior::ScalarDeletingDtor, MA 0x00126640
MABehavior::~MABehavior() = default;

// MA 0x00126660 (named MAEntityShared_IsValidParent_126660)
bool MABehavior::isValidParent(MoeEntity* parent) {
    if (parent == nullptr || !parent->isKindOf(classId("MAEvent")))
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x001266a0
const char* MABehavior::typeName() const {
    return "AI Behavior";
}

// MA 0x001266b0 MABehavior::CopyFrom
void MABehavior::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00126610 MABehavior::GetClassInfo
const moe::ClassInfo* MABehavior::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MABehavior");
    return info;
}

// MA 0x00124620 (named MAEntityShared_Activate_124620). OpenMA: an entity
// outside a library finds no target (the original reads its library
// without a test).
bool MABehavior::activateWithTarget(std::uint32_t& targetUid) {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    MoeEntity* target =
        m_library != nullptr ? m_library->findByUid(targetUid, true) : nullptr; // MA 0x0006bf50
    if (target == nullptr || !target->isKindOf(classId("MACorporal")))
        targetUid = 0;
    return true;
}

} // namespace ma::game
