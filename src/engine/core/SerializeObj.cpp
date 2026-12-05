#include "engine/core/SerializeObj.h"

#include "engine/bootstrap/Registry.h"

namespace ma::engine {

// MA 0x0002d740 SerializeObj::Create
std::unique_ptr<RuntimeObj> SerializeObj::create() {
    return std::make_unique<SerializeObj>();
}

std::uint32_t SerializeObj::staticClassId() {
    static const std::uint32_t id = engine::classId("SerializeObj");
    return id;
}

// MA 0x0002d6e0 SerializeObj::GetRuntimeClass
const moe::ClassInfo& SerializeObj::runtimeClass() const {
    static const moe::ClassInfo& info = runtimeClassNamed("SerializeObj");
    return info;
}

} // namespace ma::engine
