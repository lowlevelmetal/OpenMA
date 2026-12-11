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

// --- G20/G21 -------------------------------------------------------------------------------------

std::uint32_t MAEffect_splashDamage(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x190 (splash damage)");
    return 0;
}

std::uint32_t MAEffect_damage(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x220 (damage)");
    return 0;
}

std::int32_t MAEffect_playerIndex(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x22c (player index)");
    return -1;
}

void MAEffectShield_setRadius(MoeEntity* /*shield*/, float /*radius*/) {
    MA_PENDING(0x00130180, "MAEffectShield +0x230 (radius)");
}

std::uint32_t MARubble_damage(const MoeEntity* /*rubble*/) {
    MA_PENDING(0x0012faa0, "MARubble +0x230 (contact damage)");
    return 0;
}

float MABuildingDestroyed_damageRate(const MoeEntity* /*e*/) {
    MA_PENDING(0x00126fd0, "MABuildingDestroyed +0x194 (damage rate)");
    return 0.0f;
}

float MACorporalDestroyed_damageRate(const MoeEntity* /*e*/) {
    MA_PENDING(0x0017aca0, "MACorporalDestroyed +0x190 (damage rate)");
    return 0.0f;
}


// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

} // namespace ma::game::g07_pending
