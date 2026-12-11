#include "game/structures/MAWindow.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"
#include "game/mission/PropertyHelpers.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00123390 MAWindow::MAWindow
MAWindow::MAWindow() = default;

// MA 0x00123480 MAWindow::Create
std::unique_ptr<MoeEntity> MAWindow::create() {
    return std::make_unique<MAWindow>();
}

// MA 0x00123530 (scalar deleting), MA 0x00123410 (the destructor)
MAWindow::~MAWindow() = default;

// MA 0x00123260
const char* MAWindow::typeName() const {
    return "Window Definition";
}

// MA 0x001232f0 (unnamed; OpenMA: MAWindow::Activate)
bool MAWindow::activate() {
    if (!MoeEntity::activate()) // MA 0x0006daf0 MoeEntity::ResolveSetMembers
        return false;
    if (!m_meshName.empty()) {
        engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000c6eb0
        if (renderer == nullptr || !renderer->findMesh(m_meshName.c_str(), &m_mesh)) {
            m_mesh = nullptr;
            return false;
        }
    }
    return true;
}

// MA 0x00123230 (unnamed; OpenMA: MAWindow::OnRemove)
void MAWindow::onRemove() {
    if (m_mesh != nullptr) {
        m_mesh->release();
        m_mesh = nullptr;
    }
    MoeEntity::onRemove(); // MA 0x000117e0 (no-op)
}

// MA 0x001235f0 (unnamed; OpenMA: MAWindow::CopyFrom)
void MAWindow::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAWindow"))) {
        const auto& window = static_cast<const MAWindow&>(src);
        if (&window != this) {
            m_windowDefine = window.m_windowDefine;
            m_meshName = window.m_meshName;
        }
    }
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x00123220 MAWindow::GetClassInfo
const moe::ClassInfo* MAWindow::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAWindow");
    return info;
}

// MA 0x00123660 MAWindow::SaveProperties
bool MAWindow::saveProperties(moe::PropertyBag& bag) {
    bag.set("WindowDefine", Variant::makeString(m_windowDefine));
    bag.set("MeshName", Variant::makeString(m_meshName));
    return MoeEntity::saveProperties(bag); // MA 0x00071750 (true)
}

// MA 0x00123790 MAWindow::LoadProperties
bool MAWindow::loadProperties(const moe::PropertyBag& bag) {
    m_windowDefine = mission_detail::cString(bag.get("WindowDefine", Variant::makeString("")));
    m_meshName = mission_detail::cString(bag.get("MeshName", Variant::makeString("")));
    return MoeEntity::loadProperties(bag); // MA 0x00071750 (true)
}

} // namespace ma::game
