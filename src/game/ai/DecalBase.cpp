#include "game/ai/DecalBase.h"

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

namespace ma::game {

namespace {

void* g_decalManager = nullptr; // 0x00389440

} // namespace

// MA 0x0018d8b0
DecalBase::DecalBase() = default;

DecalBase::~DecalBase() = default;

// MA 0x0018d840 (unnamed; OpenMA: Notify)
bool DecalBase::notify(engine::Subject* /*subject*/, std::int32_t event) {
    if (event == static_cast<std::int32_t>(engine::SceneEvent::Destroyed))
        m_node = nullptr;
    return true;
}

// MA 0x0018d870 (unnamed; OpenMA: SetVisible)
void DecalBase::setVisible(bool visible) {
    if (m_node != nullptr)
        m_node->setVisible(visible, 1); // MA 0x0004c180
}

// MA 0x0018d890 (unnamed; OpenMA: Draw)
void DecalBase::draw() {
    if (m_node == nullptr)
        return;
    void* item = nullptr;
    if (m_node->getInterface(1, &item) && item != nullptr) // the node's +0x160
        static_cast<engine::RenderItem*>(item)->render();  // slot 1
}

// MA 0x0018d860 (unnamed; OpenMA: SetManager)
void DecalBase::setManager(void* manager) {
    g_decalManager = manager;
}

void* DecalBase::manager() {
    return g_decalManager;
}

} // namespace ma::game
