// MA 0x000cec00, a member of unit G04's MACorporal the compiler emitted among
// the Game's code (unit G02's address range).
#include "game/entity/MACorporal.h"

namespace ma::game {

// MA 0x000cec00: only the argument's low bit reaches bit 12.
void MACorporal::setFlag12(bool on) {
    const std::uint32_t bit = static_cast<std::uint32_t>(on) << 12;
    m_corporalFlags ^= (bit ^ m_corporalFlags) & 0x1000u;
}

} // namespace ma::game
