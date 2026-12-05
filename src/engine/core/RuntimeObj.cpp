#include "engine/core/RuntimeObj.h"

#include "core/Log.h"
#include "moe/ClassRegistry.h"

namespace ma::engine {

// MA 0x0001d060 RuntimeObj::IsKindOf
bool RuntimeObj::isKindOf(std::uint32_t baseId) const {
    return moe::isKindOf(moe::ClassFamily::Runtime, classId(), baseId);
}

const moe::ClassInfo& runtimeClassNamed(std::string_view name) {
    if (const moe::ClassInfo* info = moe::findClassByName(moe::ClassFamily::Runtime, name))
        return *info;
    log::error("engine: {} is not a registered RuntimeClass", name);
    static const moe::ClassInfo unknown{moe::ClassFamily::Runtime, "", "", 0, 0, 0, 0};
    return unknown;
}

} // namespace ma::engine
