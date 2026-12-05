#include "game/entity/Nation.h"

#include "game/entity/G04Pending.h"
#include "game/world/World.h"

namespace ma::game::nation {

// MA 0x001032e0
std::int32_t fromTeamIndex(std::int32_t team) {
    if (team < 0 || team >= static_cast<std::int32_t>(kTeamNations.size()))
        return 0; // OpenMA: the original reads outside its table
    return kTeamNations[static_cast<std::size_t>(team)];
}

// MA 0x001032f0 Nation::ToTeamIndex
std::int32_t toTeamIndex(std::int32_t nation) {
    for (std::int32_t i = 0; i < 8; ++i) {
        if (kTeamNations[static_cast<std::size_t>(i)] == nation)
            return i;
    }
    return -1;
}

// MA 0x001032a0
std::u16string teamName(std::int32_t team) {
    if (team >= 0 && team < 8)
        return World::get().getText(static_cast<std::uint32_t>(0x7d1f + team));
    if (team >= 8)
        return World::get().getText(static_cast<std::uint32_t>(0x7db4 + team));
    return u""; // MA 0x0052ab14, the empty string
}

// MA 0x00103490
std::u16string name(std::int32_t nation) {
    for (std::int32_t i = 0; i < 8; ++i) {
        if (kTeamNations[static_cast<std::size_t>(i)] == nation)
            return World::get().getText(static_cast<std::uint32_t>(0x7d1f + i));
    }
    switch (nation) {
    case 0:
        return World::get().getText(0x7d8c);
    case 5:
        return World::get().getText(0x7d8d);
    case 6:
        return World::get().getText(0x7d8e);
    default:
        return u""; // MA 0x0052ab14
    }
}

} // namespace ma::game::nation
