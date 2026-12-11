// Unit G18's pending stubs (game/world/environment/G18Pending.h).
#include "game/world/environment/G18Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG18 {

// --- G19 ---------------------------------------------------------------------------

void MASky_GetFog(engine::MoeEntity* /*sky*/, bool* /*on*/, EnvColour* /*colour*/, float* /*start*/,
                  float* /*end*/) {
    MA_PENDING(0x0012dda0, "MASky::GetFog");
}

void MASky_SetFog(engine::MoeEntity* /*sky*/, bool /*on*/, const EnvColour& /*colour*/, float /*start*/,
                  float /*end*/) {
    MA_PENDING(0x0012e2f0, "MASky::SetFog");
}

std::uint32_t MASky_GetFogColorPacked(engine::MoeEntity* /*sky*/) {
    MA_PENDING(0x0012e200, "MASky::GetFogColorPacked");
    return 0;
}

void MASky_SetFogColorPacked(engine::MoeEntity* /*sky*/, std::uint32_t /*colour*/) {
    MA_PENDING(0x0012e290, "MASky::SetFogColorPacked");
}

} // namespace ma::game::pendingG18
