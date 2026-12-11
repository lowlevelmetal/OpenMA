#include "game/world/roads/MARoadGroup.h"

#include "engine/bootstrap/Registry.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

// MA 0x00120530 (the constructor)
MARoadGroup::MARoadGroup() {
    m_flags &= ~engine::moe_flag::Templated;
}

// MA 0x00120580 MARoadGroup::Create
std::unique_ptr<MoeEntity> MARoadGroup::create() {
    return std::make_unique<MARoadGroup>();
}

// MA 0x00120560 MARoadGroup::ScalarDeletingDtor, MA 0x00120460
MARoadGroup::~MARoadGroup() = default;

// MA 0x00120480 MARoadGroup::IsValidParent
bool MARoadGroup::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (!parent->isKindOf(classId("MATerrain")) && !parent->isKindOf(classId("MARoadGroup")) &&
        !parent->isKindOf(classId("MAGroup")))
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x00120520
const char* MARoadGroup::typeName() const {
    return "Road Group";
}

// MA 0x00120450 MARoadGroup::GetClassInfo
const moe::ClassInfo* MARoadGroup::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MARoadGroup");
    return info;
}

} // namespace ma::game
