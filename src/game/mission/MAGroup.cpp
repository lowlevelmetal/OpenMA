#include "game/mission/MAGroup.h"

#include "engine/bootstrap/Registry.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

// MA 0x001222a0 (the constructor)
MAGroup::MAGroup() {
    m_flags = (m_flags & ~engine::moe_flag::Templated) | engine::moe_flag::Group;
}

// MA 0x00122350 MAGroup::Create
std::unique_ptr<MoeEntity> MAGroup::create() {
    return std::make_unique<MAGroup>();
}

// MA 0x001222d0 MAGroup::ScalarDeletingDtor, MA 0x00122260
MAGroup::~MAGroup() = default;

// MA 0x001222f0 MAGroup::IsValidParent
bool MAGroup::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (child() != nullptr)
        return true;
    return parent->isKindOf(classId("MARoot")) || parent->isKindOf(classId("MAGroup")) ||
           parent->isKindOf(classId("MATerrain"));
}

// MA 0x00122290
const char* MAGroup::typeName() const {
    return "Entity Group";
}

// MA 0x00122250 MAGroup::GetClassInfo
const moe::ClassInfo* MAGroup::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAGroup");
    return info;
}

} // namespace ma::game
