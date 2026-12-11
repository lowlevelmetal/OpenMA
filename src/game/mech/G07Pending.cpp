#include "game/mech/G07Pending.h"

#include "core/Pending.h"
#include "engine/moe/MoeMsg.h"

namespace ma::game::g07_pending {

using engine::MoeEntity;

// --- G03 -----------------------------------------------------------------------------------------

bool Profile_vibrationP1() {
    MA_PENDING(0x0038637d, "profile Vibration byte (player 1)");
    return false;
}

bool Profile_vibrationP2() {
    MA_PENDING(0x00384b0d, "profile Vibration byte (player 2)");
    return false;
}

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

} // namespace ma::game::g07_pending
