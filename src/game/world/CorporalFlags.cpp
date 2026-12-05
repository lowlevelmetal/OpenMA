#include "game/world/CorporalFlags.h"

#include "game/world/G02Pending.h"

namespace ma::game {

// MA 0x000cec00: only the argument's low bit reaches bit 12.
void setCorporalFlag12(engine::MoeEntity* corporal, bool on) {
    const std::uint32_t flags = g02_pending::MACorporal_Flags(corporal);
    const std::uint32_t bit = static_cast<std::uint32_t>(on) << 12;
    g02_pending::MACorporal_SetFlags(corporal, flags ^ ((bit ^ flags) & 0x1000u));
}

} // namespace ma::game
