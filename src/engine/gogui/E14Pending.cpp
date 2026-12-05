// Unit E14's pending stubs (engine/gogui/E14Pending.h).
#include "engine/gogui/E14Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E03 ---------------------------------------------------------------------------------

X87 vector3Length(const Vec3& v) {
    (void)v;
    MA_PENDING(0x00037c20, "Vector3::Length");
    return 0.0;
}

} // namespace ma::engine::pending
