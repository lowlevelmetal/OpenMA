// Unit E08's pending stubs (engine/scene/E08Pending.h). Calls through a
// vtable cite the implementation the game uses and say which slot.
#include "engine/scene/E08Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E06 and G01 ------------------------------------------------------------------------------

RenderHelper* renderHelperGet() {
    MA_PENDING(0x00011900, "RenderHelper::Get");
    return nullptr;
}

} // namespace ma::engine::pending
