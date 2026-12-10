// Unit E07's pending stubs (engine/scene/E07Pending.h). Calls through a
// vtable cite the implementation the game uses (mgD3DRenderer,
// mgD3DDirectionalLight) and say which slot.
#include "engine/scene/E07Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E06/G01 -----------------------------------------------------------------------

Sprite2DMgr* spriteBatchGet() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get");
    return nullptr;
}

// --- core -----------------------------------------------------------------------------

void obbVolumeCorners(const OBBVolume& obb, Vec3 (&corners)[8]) {
    (void)obb;
    (void)corners;
    MA_PENDING(0x001f71e0, "OBB corner points (box vtable slot 0)");
}

} // namespace ma::engine::pending
