#include "game/app/DebugOpt.h"

#include "engine/bootstrap/Registry.h"

namespace ma::game {

// MA 0x000110f0 DebugOptMenu::Create
std::unique_ptr<engine::RuntimeObj> DebugOptMenu::create() {
    return std::make_unique<DebugOptMenu>();
}

std::uint32_t DebugOptMenu::staticClassId() {
    static const std::uint32_t id = engine::classId("DebugOptMenu");
    return id;
}

// MA 0x000110b0 DebugOptMenu::GetRuntimeClass
const moe::ClassInfo& DebugOptMenu::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("DebugOptMenu");
    return info;
}

// MA 0x00011130 DebugOptOption::Create
std::unique_ptr<engine::RuntimeObj> DebugOptOption::create() {
    return std::make_unique<DebugOptOption>();
}

std::uint32_t DebugOptOption::staticClassId() {
    static const std::uint32_t id = engine::classId("DebugOptOption");
    return id;
}

// MA 0x000110c0 DebugOptOption::GetRuntimeClass
const moe::ClassInfo& DebugOptOption::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("DebugOptOption");
    return info;
}

} // namespace ma::game
