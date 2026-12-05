#include "game/world/MAEntityLibrary.h"

#include "engine/physics/MoeSubObject.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

// MA 0x001818d0 MAEntityLibrary::MAEntityLibrary (MA 0x0006f450
// MoeHash::HashName, the engine CRC-32 of the name's bytes).
MAEntityLibrary::MAEntityLibrary() : m_subObjectNodeId(moe::PropertyBag::hashKey("CSubObjectNode")) {}

// MA 0x00181940 MAEntityLibrary::~MAEntityLibrary
MAEntityLibrary::~MAEntityLibrary() = default;

// MA 0x00181960 MAEntityLibrary::OnEntityRemoved (the same code as MA
// 0x0006c170).
void MAEntityLibrary::onEntityRemoved(engine::MoeEntity* entity) {
    MoeEntityLibrary::onEntityRemoved(entity);
}

// MA 0x001819b0 MAEntityLibrary::OnEntityLoaded
void MAEntityLibrary::onEntityLoaded(engine::MoeEntity& entity, const moe::PropertyBag& bag) {
    if (!entity.isExactly(class_ids::MoeSubObject()))
        return;
    const moe::Variant fallback = moe::Variant::makeString("");
    const std::string name = bag.get("SceneNode", fallback).asString();
    if (!name.empty())
        static_cast<engine::MoeSubObject&>(entity).setName(name); // +0x74
}

// MA 0x00181970 MAEntityLibrary::RemapClassId
std::uint32_t MAEntityLibrary::remapClassId(std::uint32_t classId) {
    if (classId == m_subObjectNodeId)
        return class_ids::MoeSubObject();
    return classId;
}

} // namespace ma::game
