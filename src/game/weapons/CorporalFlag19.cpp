// MA 0x000c6c90, a member of unit G04's MACorporal the compiler emitted among
// the weapon loadout's code (unit G08's address range).
#include "game/entity/MACorporal.h"

namespace ma::game {

// MA 0x000c6c90 MACorporal::SetFlag19: only the argument's low bit reaches
// bit 19.
void MACorporal::setFlag19(bool on) {
    constexpr std::uint32_t kFlag19 = 0x80000u;
    m_corporalFlags = on ? (m_corporalFlags | kFlag19) : (m_corporalFlags & ~kFlag19);
}

} // namespace ma::game
