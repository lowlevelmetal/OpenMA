#include "game/world/sky/G19Pending.h"

#include "core/Pending.h"

namespace ma::game::g19_pending {

using engine::MoeEntity;

// --- G18 ------------------------------------------------------------------------------

void MAEnvironment_GetWind(MoeEntity* /*environment*/, Vec3* /*direction*/, float* /*speed*/) {
    MA_PENDING(0x000d4eb0, "MAEnvironment::GetWind");
}

// --- G15 ------------------------------------------------------------------------------

Vec3 MACamera_Position(const MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xa0 (position)");
    return {};
}

} // namespace ma::game::g19_pending
