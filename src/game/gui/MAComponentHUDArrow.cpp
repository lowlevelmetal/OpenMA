#include "game/gui/MAComponentHUDArrow.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "game/mission/ResourceCache.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x000c25f0 MAComponentHUDArrow::ctor
MAComponentHUDArrow::MAComponentHUDArrow() {
    m_flags |= kNodeFlag10;
}

// MA 0x000c2690 MAComponentHUDArrow::dtor, MA 0x000c2760 MAComponentHUDArrow::ScalarDeletingDtor
MAComponentHUDArrow::~MAComponentHUDArrow() = default;

// MA 0x000c2700 MAComponentHUDArrow::Create
std::unique_ptr<engine::RuntimeObj> MAComponentHUDArrow::create() {
    return std::make_unique<MAComponentHUDArrow>();
}

std::uint32_t MAComponentHUDArrow::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentHUDArrow");
    return id;
}

// MA 0x000c2480 MAComponentHUDArrow::GetRuntimeClass
const moe::ClassInfo& MAComponentHUDArrow::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentHUDArrow");
    return info;
}

// MA 0x000c2940 MAComponentHUDArrow::LoadProperties
bool MAComponentHUDArrow::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_arrowModel = bag.get("ArrowModel", Variant::makeString(m_arrowModel)).asString();
    return MAComponent::loadProperties(bag);
}

// MA 0x000c2a70 MAComponentHUDArrow::WriteAttributes
bool MAComponentHUDArrow::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("ArrowModel", Variant::makeString(m_arrowModel));
    return MAComponent::saveProperties(bag);
}

// MA 0x000c2560 MAComponentHUDArrow::Initialize (assembly)
bool MAComponentHUDArrow::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (GameOptions::get().game() != nullptr) { // MA 0x000e5620, +0x124
        if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) { // MA 0x000d2e70
            engine::MoeEntity* vehicle = player->vehicle();                                // MA 0x000d2880
            // OpenMA: a player without a vehicle keeps none (the original
            // tests the class through the null pointer).
            if (vehicle != nullptr && vehicle->isKindOf(class_ids::MAMech()))
                m_mech = vehicle;
        }
    }
    if (m_arrowModel.empty())
        return true;
    // MA 0x000cb000 World::Get, +0x58 the resource cache, MA 0x000fc7e0.
    // OpenMA: no node without a resource cache.
    ResourceCache* cache = World::get().resourceCache();
    m_node = cache != nullptr ? cache->instantiateNode(m_arrowModel) : nullptr;
    return m_node != nullptr;
}

// MA 0x000c2490 MAComponentHUDArrow::Release
void MAComponentHUDArrow::release() {
    if (m_node != nullptr) {
        m_node->destroyTree(); // slot 4
        m_node = nullptr;
    }
    m_mech = nullptr;
    GoGuiComponent::release();
}

} // namespace ma::game
