#include "game/entity/G04Pending.h"

#include "core/Pending.h"
#include "engine/sprite/RenderHelper.h"

namespace ma::game::g04_pending {

using engine::MoeEntity;
using engine::MoePhysicsBody;

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

} // namespace ma::game::g04_pending
