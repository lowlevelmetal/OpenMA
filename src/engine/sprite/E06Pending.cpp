// Unit E06's pending stubs (engine/sprite/E06Pending.h).
#include "engine/sprite/E06Pending.h"

#include "core/Pending.h"

namespace ma::engine::e06pending {

// --- core -----------------------------------------------------------------------------------------

void obbCorners(const Obb& box, Vec3 (&corners)[8]) {
    MA_PENDING(0x001f71e0, "OBB corner points (core)");
    for (Vec3& c : corners)
        c = box.center;
}

} // namespace ma::engine::e06pending
