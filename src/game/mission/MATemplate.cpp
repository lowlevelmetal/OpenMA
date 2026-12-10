#include "game/mission/MATemplate.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "moe/ClassTables.h"

namespace ma::game {

using engine::MoeEntity;

// MA 0x0017be80 (the constructor)
MATemplate::MATemplate() {
    m_flags &= ~(engine::moe_flag::Templated | engine::moe_flag::SetLike);
}

// MA 0x0017bed0 MATemplate::Create
std::unique_ptr<MoeEntity> MATemplate::create() {
    return std::make_unique<MATemplate>();
}

// MA 0x0017beb0 MATemplate::ScalarDeletingDtor, MA 0x0017be60
MATemplate::~MATemplate() = default;

// MA 0x0017c050 (named maybe_MATemplate::PostLoad)
bool MATemplate::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    // OpenMA: an entity outside a library passes (the original's always has one).
    if (library() == nullptr || library()->countOfClassName(classInfo()->name) < 2)
        return true;
    error = "Only one MATemplate can exist in the database";
    return false;
}

// MA 0x0017bfa0 MATemplate::IsValidParent. OpenMA: a parent outside a
// library is refused.
bool MATemplate::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    engine::MoeEntityLibrary* lib = parent->library();
    if (lib == nullptr || parent != lib->root()) // MA 0x00071640
        return false;
    if (lib->countOfClassName(classInfo()->name) >= 1)
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30
}

// MA 0x0017be50 MATemplate::GetClassInfo
const moe::ClassInfo* MATemplate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATemplate");
    return info;
}

} // namespace ma::game
